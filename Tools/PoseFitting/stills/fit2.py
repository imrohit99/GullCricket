"""Fits the Rocketbox skeleton's hips, back and legs to joints tracked in a side-on and a front-on view, all moments at once."""
import subprocess, re, json
import numpy as np
from scipy.optimize import least_squares
S = '/private/tmp/claude-503/s/958790747095/scratchpad/'
rows = {}
for l in subprocess.run(['python3', '-I', S + 'kstills.py'], capture_output=True, text=True).stdout.splitlines():
    if re.match(r'[suv]\d{4} ', l) and ':' in l:
        n, rest = l.split(' ', 1)
        rows[n] = {}
        for p in rest.split():
            k, v = p.split(':')
            w = 0.25 if v.endswith('?') else 1.0
            x, y = v.rstrip('?').split(',')
            rows[n][k] = (float(x), float(y), w)
side = [k for k in sorted(rows) if k[0] in 'su' and k != 's0800']
# Which front-on still goes with which side-on one.
front = {'s1660': ['v2820'], 'u1680': ['v2860'], 'u1720': ['v2900'], 'u1800': ['v2650'], 'u1860': ['v2650']}
BONES = dict(Spine=(0, -.2, 101.5), Spine1=(0, -.9, 116.8), Spine2=(0, -2, 132.1), N=(0, -1.2, 150), LS=(19, -2.5, 142), RS=(-19, -2.5, 142), Head=(0, 4, 168))
BONES = {k: np.array(v, float) for k, v in BONES.items()}


def rot(axis, deg):
    a = np.radians(deg); x, y, z = axis; c, s = np.cos(a), np.sin(a); C = 1 - c
    return np.array([[c + x * x * C, x * y * C - z * s, x * z * C + y * s], [y * x * C + z * s, c + y * y * C, y * z * C - x * s], [z * x * C - y * s, z * y * C + x * s, c + z * z * C]])


UP = np.array([0, 0, 1.])


def body(p):
    hx, hy, hz, ht, lean, twist, tilt, ffx, bfx, bfz = p[:10]
    F = rot(UP, -ht)
    side_ax, ahead = F @ np.array([-1., 0, 0]), F @ np.array([0, 1., 0])
    B = rot(UP, -twist / 3) @ rot(ahead, tilt / 3) @ rot(side_ax, lean / 3)
    pel = np.array([0, 0, 89.5]) + np.array([hx, hy, hz])
    pts = {k: pel + F @ (v - np.array([0, 0, 89.5])) for k, v in BONES.items()}
    for j in ('Spine', 'Spine1', 'Spine2'):
        o = pts[j].copy()
        hit = False
        for k in BONES:
            if hit:
                pts[k] = o + B @ (pts[k] - o)
            if k == j:
                hit = True
    out = {k: pts[k] for k in ('N', 'LS', 'RS', 'Head')}
    out['LHip'], out['RHip'] = pel + F @ np.array([12., 0, 0]), pel + F @ np.array([-12., 0, 0])
    out['LA'], out['RA'] = np.array([ffx, 9., 10.2]), np.array([bfx, 0., 10.2 + bfz])
    for s, sg in (('L', 1), ('R', -1)):
        hip = pel + F @ np.array([8.8 * sg, 0, 0]); ank = out[s + 'A']
        d = ank - hip; D = np.linalg.norm(d); u = d / D
        knee_dir = rot(UP, -ht * .5) @ np.array([8. * sg, 60, 0]); knee_dir -= u * (knee_dir @ u); knee_dir /= np.linalg.norm(knee_dir)
        a, b = 39.9, 39.7
        x = (a * a - b * b + D * D) / (2 * D); h = np.sqrt(max(a * a - x * x, 0.01))
        out[s + 'K'] = hip + u * x + knee_dir * h
        out[s + 'over'] = max(D - 79.0, 0)
    for i, k in enumerate(('LE', 'RE', 'LH', 'RH')):
        out[k] = p[10 + 3 * i:13 + 3 * i]
    return out


NP = 22
# A white mark on the field, which shows how the side-on camera panned.
MARK = dict(s1000=(240, 33), s1100=(236, 32), s1200=(232, 30), s1300=(227, 29), s1400=(224, 28), s1500=(218, 26), s1560=(216, 25), s1600=(213, 24), s1630=(211, 23), s1660=(197, 21),
            u1680=(165, 19), u1700=(143, 18), u1720=(138, 17), u1740=(134, 17), u1770=(128, 16), u1800=(124, 15), u1860=(116, 14), u1940=(108, 12), u2040=(102, 10))
G0 = np.array([0.49, 17., 0.5, 13.])      # side scale and pitch, front scale and pitch


def project(pt, view, g):
    if view == 's':
        ph = np.radians(g[1]); return np.array([pt[0], -(pt[2] * np.cos(ph) - pt[1] * np.sin(ph))]) / g[0]
    ph = np.radians(g[3]); return np.array([-pt[1], -(pt[2] * np.cos(ph) - pt[0] * np.sin(ph))]) / g[2]


WS = dict(N=1, LS=1, RS=1, LHip=1, RHip=1, LK=.6, RK=.6, LA=1.5, RA=1.5, Head=.8, LE=1, RE=1, LH=1, RH=1)
WF = dict(N=.8, LS=.8, RS=.8, LHip=.8, RHip=.8, Head=.8, LK=.5, LE=.8, RE=.8, LH=.8, RH=.8)
fl = [(s, f) for s in side for f in front.get(s, [])]


def obs(r, k):
    if k == 'Head':
        c = [r[q] for q in ('nose', 'Rear', 'Lear') if q in r]
        return (np.mean([a[0] for a in c]), np.mean([a[1] for a in c]) - 8, 1) if c else None
    return r.get(k)


def resid(x):
    n = len(side)
    P = x[:n * NP].reshape(n, NP); g = x[n * NP:n * NP + 4]; T = np.array([MARK[q] for q in side]) + x[n * NP + 4:n * NP + 6]; TF = x[n * NP + 6:].reshape(-1, 2)
    out = []
    bodies = [body(p) for p in P]
    for i, s in enumerate(side):
        for k, w in WS.items():
            o = obs(rows[s], k)
            if o:
                out += list((project(bodies[i][k], 's', g) + T[i] - np.array(o[:2])) * w * o[2] / 4)
        b = bodies[i]
        out += [b['Lover'], b['Rover']]
        for q in 'LR':
            out.append((np.linalg.norm(b[q + 'E'] - b[q + 'S']) - 28.6) / 1.2)
            out.append((np.linalg.norm(b[q + 'H'] - b[q + 'E']) - 27.1) / 1.2)
        out.append((np.linalg.norm(b['LH'] - b['RH']) - 13) / 4)
    for j, (s, f) in enumerate(fl):
        b = bodies[side.index(s)]
        for k, w in WF.items():
            o = obs(rows[f], k)
            if o:
                out += list((project(b[k], 'f', g) + TF[j] - np.array(o[:2])) * w * o[2] / 6)
    out += list((g - G0) / np.array([.03, 3, .05, 3]))
    out += list(((P[1:] - P[:-1]) / np.array([12, 8, 12, 20, 20, 20, 20, 30, 30, 20] + [22] * 12)).ravel())
    out += list(((P - np.array([8, -8, -10, 15, 28, 15, -5, 30, -25, 2, 30, 20, 120, -10, 20, 100, 30, 35, 105, 30, 40, 100])) / np.array([60, 10, 30, 40, 25, 40, 25, 80, 60, 30] + [60, 40, 60] * 4)).ravel())
    # The back foot starts 32 cm behind, and the front foot stays put once it lands.
    for i, s in enumerate(side):
        t = int(s[1:])
        if t <= 1200:
            out.append((P[i, 8] + 32) / 1.5)
        if t <= 1600:
            out.append(P[i, 9] / 1.0)
        if t >= 1500:
            out.append((P[i, 7] - P[-1, 7]) / 1.0)
    return np.array(out)


n = len(side)
x0 = np.concatenate([np.tile([8, -8, -10, 15, 28, 15, -5, 35, -30, 2, 30, 20, 120, -10, 20, 100, 30, 35, 105, 30, 40, 100], n).astype(float), G0, [-50., 330.], np.tile([350., 260.], len(fl))])
r = least_squares(resid, x0, method='trf', loss='soft_l1', max_nfev=400)
P = r.x[:n * NP].reshape(n, NP); g = r.x[n * NP:n * NP + 4]; T = np.array([MARK[q] for q in side]) + r.x[n * NP + 4:n * NP + 6]; TF = r.x[n * NP + 6:].reshape(-1, 2)
print('side scale %.3f pitch %.1f, front scale %.3f pitch %.1f' % tuple(g))
print('still     hx   hy   hz | turn lean twist tilt | front  back  lift | miss px')
res = {}
for i, s in enumerate(side):
    b = body(P[i]); e = [np.linalg.norm(project(b[k], 's', g) + T[i] - np.array(obs(rows[s], k)[:2])) for k in WS if obs(rows[s], k)]
    print(s, '%5.0f%5.0f%5.0f |%5.0f%5.0f%5.0f%5.0f |%6.0f%6.0f%6.0f | %.1f' % (*P[i][:10], np.mean(e)))

    res[s] = {k: [round(float(q), 1) for q in b[k]] for k in ('LS', 'RS', 'Head', 'LE', 'RE', 'LH', 'RH', 'LK', 'RK')}
    res[s]['P'] = [round(float(q), 1) for q in P[i][:10]]
    print('      ' + '  '.join(k + ' %.0f,%.0f,%.0f' % tuple(b[k]) for k in ('LS', 'RS', 'Head', 'LE', 'RE', 'LH', 'RH')))
for j, (s, f) in enumerate(fl):
    b = body(P[side.index(s)]); e = [np.linalg.norm(project(b[k], 'f', g) + TF[j] - np.array(obs(rows[f], k)[:2])) for k in WF if obs(rows[f], k)]
    print(f, 'with', s, 'miss %.1f px' % np.mean(e))
json.dump(dict(g=list(g), T=T.tolist(), TF=TF.tolist(), side=side, fl=fl, res=res), open(S + 'fit.json', 'w'))
