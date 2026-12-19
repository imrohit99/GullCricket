"""Applies what GVHMR measured on two Kohli drives to the Drive table:
a longer stride (+8 cm) and a high finish with the hands above the shoulders, front elbow out to leg side."""
import re,sys
p=sys.argv[1]; s=open(p).read()
a=s.index('const FDriveKey Drive[] = {'); z=s.index('};',a); body=s[a:z]
rows=body.split('\n')
def edit(line,f):
    m=re.match(r'(\s*\{ )(-?[0-9.]+)f, (.*) \},$',line)
    if not m: return line
    at=float(m.group(2)); return f(at,line)
V=r'FVector\((-?[0-9.]+)f, (-?[0-9.]+)f, (-?[0-9.]+)f\)'
def vecs(line): return list(re.finditer(V,line))
def setv(line,idx,new):
    v=vecs(line)[idx]; return line[:v.start()]+'FVector('+', '.join(f'{x}.f' if isinstance(x,int) else f'{x:.2f}f' for x in new)+')'+line[v.end():]
def getv(line,idx): return [float(q) for q in vecs(line)[idx].groups()]
# vector order: 0 Hips,1 FrontFoot,2 BackFoot,3 Hands,4 Blade,5 Face,6 FrontElbow,7 BackElbow,(8 LookAt if a vector)
FIN={0.15:((52,33,112),(6,-38,10),(4,4,-40)),0.35:((50,36,124),(6,-38,12),(6,-8,-39)),0.65:((50,36,126),(6,-38,12),(6,-8,-39))}
def f(at,line):
    if at>=-0.2:
        ff=getv(line,1); line=setv(line,1,[int(ff[0]+8),int(ff[1]),int(ff[2])])
    if at>=-0.08:
        h=getv(line,0); line=setv(line,0,[int(h[0]+4),int(h[1]),int(h[2])])
    for k,(hands,fe,be) in FIN.items():
        if abs(at-k)<1e-3:
            line=setv(line,3,list(hands)); line=setv(line,6,list(fe)); line=setv(line,7,list(be))
    return line
body='\n'.join(edit(r,f) for r in rows)
s=s[:a]+body+s[z:]; open(p,'w').write(s)
