"""Turns the fitted skeleton into the Drive table in CricketPoses.cpp."""
import json
import math
import re
S = '/private/tmp/claude-503/s/958790747095/scratchpad/'
P = '/Users/svedere/UnrealEngine/GullCricket/Source/GullCricket/Game/CricketPoses.cpp'
d = json.load(open(S + 'fit.json'))
pitch = math.radians(d['g'][1])
SHIFT = -32.0
# still: gloves and toe in pixels, the blade's lean towards the off side, front toe lift, front foot height, back heel, face, look
B = {
    's1000': ((168, 185), (40, 136), .22, 0, 0, 0, (.2, .95, .2), 'bowler'),
    's1100': ((165, 178), (42, 127), .18, 0, 2, 0, (.2, .95, .2), 'bowler'),
    's1200': ((165, 172), (50, 104), .1, -8, 5, 2, (.2, .95, .2), 'bowler'),
    's1300': ((165, 168), (67, 79), .0, -22, 8, 5, (.2, .95, .2), 'pitch'),
    's1400': ((165, 175), (95, 63), -.05, -20, 5, 8, (.2, .95, .2), 'pitch'),
    's1500': ((175, 197), (126, 68), -.05, 0, 0, 12, (.25, .95, .2), 'pitch'),
    's1560': ((205, 217), (138, 89), .0, 0, 0, 16, (.3, .9, .2), 'bat'),
    's1600': ((230, 228), (143, 113), .05, 0, 0, 20, (.4, .85, .3), 'bat'),
    's1630': ((250, 235), (147, 142), .1, 0, 0, 24, (.5, .75, .5), 'bat'),
    's1660': ((325, 222), (265, 340), .05, 0, 0, 34, (.8, .6, -.2), 'bat'),
    'u1680': ((340, 178), (383, 310), -.02, 0, 0, 42, (.9, .4, .25), 'bat'),
    'u1700': ((328, 148), (411, 258), -.06, 0, 0, 50, (.8, .3, .6), 'bat'),
    'u1740': ((318, 130), (415, 223), -.08, 0, 0, 54, (.7, .25, .7), 'bat'),
    'u1800': ((308, 106), (411, 187), -.1, 0, 0, 58, (.65, .2, .75), 'bat'),
    'u1860': ((300, 82), (402, 166), -.1, 0, 0, 64, (.65, .2, .75), 'after'),
    'u1940': ((292, 64), (392, 156), -.1, 0, 0, 70, (.65, .2, .7), 'cover'),
    'u2040': ((290, 55), (379, 160), -.08, 0, 0, 72, (.7, .2, .6), 'cover'),
}
LOOK = dict(bowler='AtBowler', pitch='AtPitch', bat='AtBat', after='FVector(170.f, 130.f, 20.f)', cover='FVector(900.f, 700.f, 60.f)')
NOTE = {'s1000': 'Waiting: feet apart, knees soft, and the bat held up behind.', 's1200': 'The front foot goes, as the bat starts up.', 's1400': 'The bat at its highest, with the back elbow up.',
        's1500': 'The long stride lands. The head is over the front knee and the back is low.', 's1630': 'Hands lead the bat down.', 's1660': 'Meeting the ball under the eyes, with the front elbow high and the back foot dragging up.',
        'u1800': 'A checked finish: hands high, and the face of the bat shown to the bowler.', 'u2040': 'Holding it, with the back foot up on its toe.'}


def ramp(t, a, b, most):
    q = min(1, max(0, (t - a) / (b - a)))
    return most * q * q * (3 - 2 * q)


def vec(v, places=0):
    return 'FVector(' + ', '.join(('%.*f' % (places, q + 0.0)).replace('-0.', '-0.') + ('.f' if places == 0 else 'f') for q in v) + ')'


lines = []
for k, (glove, toe, y, toeup, high, heel, face, look) in B.items():
    r = d['res'][k]
    hx, hy, hz, turn, lean, twist, tilt, ffx, bfx, bfz = r['P']
    at = (int(k[1:]) / 100 - 16.62) / 7.5
    # One camera cannot tell bending forwards from looking down on someone, so ease both towards the eye-level clip.
    lean *= 0.8 if at < -.02 else 1.0
    hz += 4 if at < -.02 else 6
    grips = []
    for s in 'LR':
        e, h = r[s + 'E'], r[s + 'H']
        n = math.dist(e, h)
        grips.append([h[i] + (h[i] - e[i]) / n * 7.5 for i in range(3)])
    hands = [(a + b) / 2 for a, b in zip(*grips)]
    dx, up = toe[0] - glove[0], glove[1] - toe[1]
    # Image height mixes up and towards the camera, because the camera looks down.
    n = math.hypot(dx, up)
    best = None
    for i in range(-900, 901):
        a = i / 10.0
        flat = math.sqrt(1 - y * y)
        x, z = flat * math.cos(math.radians(a)) * (1 if dx > 0 else -1), flat * math.sin(math.radians(a))
        img = (x, z * math.cos(pitch) - y * math.sin(pitch))
        m = math.hypot(*img)
        miss = abs(img[0] / m - dx / n) + abs(img[1] / m - up / n)
        if best is None or miss < best[0]:
            best = (miss, (x, y, z))
    blade = best[1]
    hint = {}
    for s in 'LR':
        sh, e, h = r[s + 'S'], r[s + 'E'], r[s + 'H']
        v = [e[i] - (sh[i] + h[i]) / 2 for i in range(3)]
        n = math.sqrt(sum(q * q for q in v)) or 1
        hint[s] = [q / n * 40 for q in v]
    if k in NOTE:
        lines.append('		// ' + NOTE[k])
    front = (ffx + SHIFT - 11.7, 5 if at < -.5 else 9, high)
    back = (bfx + SHIFT + 11.7, 0, 0)
    lines.append('		{ %.3ff, %s, %.0f.f, %.0f.f, %.0f.f, %.0f.f, %s, %.0f.f, %.0f.f, %s, %.0f.f, %.0f.f, %s, %s, %s, %s, %s, %s },' % (
        at, vec((hx + SHIFT, hy, hz)), turn, lean, twist, tilt, vec(front), toeup, ramp(at, -.75, -.22, 46), vec(back), heel, ramp(at, -.2, .05, 34), vec([hands[0] + SHIFT, hands[1], hands[2]]), vec(blade, 2), vec(face, 2), vec(hint['L']), vec(hint['R']), LOOK[look]))
table = '\n'.join(lines)
s = open(P).read()
a = s.index('	const FDriveKey Drive[] = {\n') + len('	const FDriveKey Drive[] = {\n')
b = s.index('	};\n	/** The aim of the drive')
s = s[:a] + table + '\n' + s[b:]
open(P, 'w').write(s)
print(table)
