"""One body, fitted to the same moments of eight of the drives, seen from four directions."""
import json, sys
import numpy as np
from scipy.optimize import least_squares
S='/private/tmp/claude-503/s/958790747095/scratchpad/'
src=open(S+'fit2.py').read(); a=src.index("BONES = dict"); b=src.index("\nNP = 22")
code=src[a:b].replace("np.array([ffx, 9., 10.2])","np.array([ffx, p[25], 10.2])")
code=code.replace("pts = {k: pel + F @ (v - np.array([0, 0, 89.5])) for k, v in BONES.items()}","H = rot(side_ax, p[26]); pts = {k: pel + H @ F @ (v - np.array([0, 0, 89.5])) for k, v in BONES.items()}")
code=code.replace("hip = pel + F @ np.array([8.8 * sg, 0, 0])","hip = pel + F @ np.array([8.8 * sg, 0, 0])")
exec(code)
O=json.load(open(S+'obs.json'))
AT=[-.883,-.55,-.36,-.19,-.07,0,.06,.15,.35,.65,.95,1.2,1.5,1.8]
F=[ # clip, phase: times
('A1',{2:[151.40,151.55],3:[151.85],4:[152.0],5:[152.15],6:[152.30],7:[152.45],8:[152.6,152.85,153.1],9:[153.35,153.6],10:[154.10,154.35]}),
('A2',{0:[170.2,170.4,170.6],1:[171.0,171.2],2:[171.6,171.8],3:[172.2,172.4],4:[172.6,172.8],5:[173.0],6:[173.2,173.4],7:[173.6,173.8],8:[174.0,174.2],9:[174.4,174.8]}),
('A3',{0:[181.0,181.2],1:[181.4],2:[181.6],3:[182.0,182.2],4:[182.4,182.5],5:[182.7],6:[182.9],7:[183.1],8:[183.3,183.5]}),
('A4',{2:[216.0,216.2],3:[216.6],4:[216.8,217.0],5:[217.2],13:[220.7]}),
('B5',{0:[139.55],1:[139.8],2:[140.05,140.3],3:[140.55,140.6],4:[140.8,140.9],5:[141.05],6:[141.2],7:[141.35,141.5],8:[142.05,142.55]}),
('S6',{0:[204.35,204.6],1:[205.1,205.35],2:[205.6,205.9],3:[205.95,206.05],4:[206.15],5:[206.25],6:[206.35],7:[206.45,206.55],8:[206.65,206.8]}),
('N1',{0:[60.2],1:[60.6],2:[60.8],6:[61.0],8:[61.2]}),
('N2',{0:[66.8],1:[67.1],2:[67.4],4:[67.7],6:[68.0],8:[68.3],11:[70.1,70.4],12:[70.7,71.0],13:[71.3]}),
]
# gloves and bat toe by eye, in tile pixels
HT={'A1_151.40':(70,115,30,15),'A1_151.70':(80,135,55,25),'A1_151.85':(85,155,64,43),'A1_152.00':(88,163),'A1_152.30':(82,155,77,253),'A1_152.45':(75,140,80,243),'A1_152.60':(90,118,95,222),'A1_152.85':(92,113,103,215),'A1_153.10':(93,112,107,217),'A1_153.35':(92,100,110,210),'A1_153.60':(90,98,105,197),'A1_154.10':(87,60,87,163),'A1_154.35':(100,63,60,157),'N2_70.10':(125,93,58,45),'N2_70.40':(118,108,72,48),'N2_70.70':(118,110,68,70),'N2_71.00':(120,110,60,115),'N2_71.30':(118,122,72,170),'A4_220.70':(147,153,80,222),'A4_216.00':(65,135,28,25),'A4_216.60':(62,150,75,40),'A4_216.80':(52,165),'A4_217.00':(48,170),'A4_217.20':(58,160,50,212),'A2_170.20':(80,135,8,68),'A2_170.60':(80,135,10,47),'A2_171.00':(76,128,22,27),'A2_171.20':(75,128,33,18),'A2_171.60':(78,133,55,22),'A2_171.80':(80,138,62,28),'A2_172.20':(82,161,76,53),'A2_172.40':(90,173),'A2_172.60':(85,188),'A2_172.80':(90,183),
'A2_173.00':(85,178,75,283),'A2_173.20':(87,173,82,281),'A2_173.40':(88,149,93,263),'A2_173.60':(90,139,97,239),'A2_173.80':(88,121,102,226),'A2_174.20':(90,108,105,214),'A2_174.80':(90,101,105,214),
'A3_181.00':(78,135,8,40),'A3_181.60':(75,143,36,33),'A3_182.00':(80,165,57,53),'A3_182.20':(72,178),'A3_182.40':(68,181),'A3_182.50':(65,180),'A3_182.70':(62,170,50,278),'A3_182.90':(55,158,48,277),'A3_183.10':(52,140,48,252),'A3_183.30':(50,121,52,226),'A3_183.50':(53,111,62,215),
'B5_139.55':(72,145,10,48),'B5_139.80':(70,143,33,38),'B5_140.05':(68,158,43,48),'B5_140.30':(78,170,45,63),'B5_140.55':(92,183,46,93),'B5_140.60':(92,183,46,100),'B5_140.80':(105,176,52,156),'B5_140.90':(112,172),'B5_141.05':(115,158,90,250),'B5_141.20':(120,150,112,272),'B5_141.35':(118,140,128,255),'B5_141.50':(120,122,145,245),'B5_142.05':(118,103,155,198),
'S6_204.35':(97,138,35,85),'S6_204.60':(97,139,28,90),'S6_205.35':(72,140,3,95),'S6_205.60':(70,133,12,78),'S6_205.90':(55,135,45,55),'S6_205.95':(58,143,42,62),'S6_206.05':(82,155,32,80),'S6_206.15':(122,155,36,152),'S6_206.25':(148,135,112,218),'S6_206.35':(160,125,160,218),'S6_206.45':(163,118,183,208),'S6_206.55':(163,112,188,203),'S6_206.80':(160,115,162,210)}
VIEW=dict(A1=1,A2=1,A3=0,A4=0,B5=28,S6=75,N1=0,N2=0)
PIT=dict(A1=6,A2=6,A3=6,A4=6,B5=0,S6=14,N1=9,N2=9)
SC=dict(A1=1.6,A2=1.63,A3=1.63,A4=1.6,B5=1.45,S6=1.3,N1=1.25,N2=1.25)
clips=[c for c,_ in F]; frames=[(ci,ph,f'{c}_{t:.2f}') for ci,(c,d) in enumerate(F) for ph,ts in d.items() for t in ts]
frames=[f for f in frames if f[2] in O]; nf=len(frames); NP=27; K=len(AT)
print(nf,'stills')
def cam(az,ph):
    a,p=np.radians(az),np.radians(ph)
    f=np.array([-np.cos(a)*np.cos(p),-np.sin(a)*np.cos(p),-np.sin(p)]); r=-np.cross(f,UP); r/=np.linalg.norm(r); u=UP-f*(f@UP); u/=np.linalg.norm(u); return r,-u
W=dict(N=1,LS=.8,RS=.8,LHip=1,RHip=1,LK=.8,RK=.8,LA=1,RA=1,LE=.7,RE=.7)
X0=np.array([-28,-10,-8,5,25,0,0,15,-40,2, 30,5,115,-25,5,110,0,20,95,-5,20,95, -.6,0,.6, 4.,20],float)
SD=np.array([40,15,20,45,25,40,25,40,40,15]+[50]*12+[1,1,1,12,20])
def unpack(x):
    P=x[:K*NP].reshape(K,NP); V=x[K*NP:K*NP+3*len(clips)].reshape(-1,3); T=x[K*NP+3*len(clips):].reshape(nf,2); return P,V,T
def bodyp(p):
    q=p[:22]; b=body(p)
    d=b['RA'][:]; 
    b['mid']=(b['LH']+b['RH'])/2; 
    n=p[22:25]/np.linalg.norm(p[22:25]); b['toe']=b['mid']+n*72
    return b
def resid(x,full=True):
    P,V,T=unpack(x); B=[bodyp(p) for p in P]; out=[]
    for i,(c,ph,n) in enumerate(frames):
        r,d=cam(VIEW[clips[c]]+V[c,0],PIT[clips[c]]+V[c,1]); s=SC[clips[c]]*(1+V[c,2]); b=B[ph]
        wt=1.0 if clips[c][0]!='N' else .6
        for k,w in W.items():
            if k in O[n]:
                ox,oy,cf=O[n][k]
                if cf<.1: continue
                if k in('LE','RE') and cf<.3: continue
                q=b[k]; out+=[(s*(q@r)+T[i,0]-ox)*w*wt*min(1,cf+.3)/5,(s*(q@d)+T[i,1]-oy)*w*wt*min(1,cf+.3)/5]
        if 'nose' in O[n] and O[n]['nose'][2]>.2:
            q=b['Head']+np.array([4,4,-3]); ox,oy,_=O[n]['nose']; out+=[(s*(q@r)+T[i,0]-ox)*.5*wt/5,(s*(q@d)+T[i,1]-oy)*.5*wt/5]
        if n in HT:
            h=HT[n]; q=b['mid']; out+=[(s*(q@r)+T[i,0]-h[0])/4,(s*(q@d)+T[i,1]-h[1])/4]
            if len(h)>2: q=b['toe']; out+=[(s*(q@r)+T[i,0]-h[2])/8,(s*(q@d)+T[i,1]-h[3])/8]
        else:
            for k in('LH','RH'):
                if k in O[n] and O[n][k][2]>.3: 
                    q=b[k]; out+=[(s*(q@r)+T[i,0]-O[n][k][0])*.5/5,(s*(q@d)+T[i,1]-O[n][k][1])*.5/5]
    for b,p in zip(B,P):
        out+=[b['Lover'],b['Rover'],(np.linalg.norm(b['LH']-b['RH'])-12)/3,(np.linalg.norm(p[22:25])-1)*5]
        for q in'LR': out+=[(np.linalg.norm(b[q+'E']-b[q+'S'])-28.6)/1,(np.linalg.norm(b[q+'H']-b[q+'E'])-27.1)/1]
    out+=list((V/np.array([2.,1.,.07])).ravel())
    out+=list(((P-X0)/SD*.5).ravel())
    g=np.maximum(np.diff(AT),.12)[:,None]/.15
    out+=list(((P[1:]-P[:-1])/g/np.array([12,8,12,22,18,25,20,25,25,15]+[26]*12+[.9]*3+[10,14])*.5).ravel())
    # feet: the back one stays until the finish; the front one once it lands
    for i in range(1,10): out.append((P[i,8]-P[0,8])/4)
    for i in range(4,K): out.append((P[i,25]-P[3,25])/1.)
    out+=[(p[4]-.7*p[26]-4)/6 for p in P]
    for i in range(5,K): out.append((P[i,7]-P[4,7])/1.)
    for i in range(0,6): out.append(P[i,9]/2)
    return np.array(out)
# ankle of the front foot is free sideways, through the last value
_b=body
def body(q): return _b(q)
x0=np.concatenate([np.tile(X0,K),np.zeros(3*len(clips)),np.array([[100,290]]*nf,float).ravel()])
r=least_squares(resid,x0,loss='soft_l1',max_nfev=150,x_scale=np.concatenate([np.tile(SD,K),np.tile([8,4,.07],len(clips)),np.full(nf*2,30.)]))
P,V,T=unpack(r.x); B=[bodyp(p) for p in P]
print('cost',r.cost,r.nfev)
for c,v in zip(clips,V): print(c,'azimuth %.0f pitch %.0f scale %.2f'%(VIEW[c]+v[0],PIT[c]+v[1],SC[c]*(1+v[2])))
print(' ffy',[round(float(p[25])) for p in P],' hiplean',[round(float(p[26])) for p in P])
print(' at    |  hx  hy  hz turn lean twst tilt | ff   bf  bfz | hands          blade')
for a,p,b in zip(AT,P,B): print('%6.2f |'%a+' '.join('%4.0f'%v for v in p[:7])+' | '+' '.join('%4.0f'%v for v in p[7:10])+' | '+' '.join('%4.0f'%v for v in b['mid'])+' | '+' '.join('%5.2f'%v for v in p[22:25]/np.linalg.norm(p[22:25]))+' | head '+' '.join('%4.0f'%v for v in b['Head']))
miss={}
for i,(c,ph,n) in enumerate(frames):
    rr,d=cam(VIEW[clips[c]]+V[c,0],PIT[clips[c]]+V[c,1]); s=SC[clips[c]]*(1+V[c,2])
    for k in W:
        if k in O[n] and O[n][k][2]>.3: miss.setdefault((clips[c],ph),[]).append(np.hypot(s*(B[ph][k]@rr)+T[i,0]-O[n][k][0],s*(B[ph][k]@d)+T[i,1]-O[n][k][1])/s)
for c in clips: print(c,'typical miss cm by phase',{ph:round(float(np.median(v)),1) for (q,ph),v in miss.items() if q==c})
json.dump(dict(at=AT,P=P.tolist(),B=[{k:list(map(float,v)) for k,v in b.items() if np.ndim(v)} for b in B]),open(S+'fit3.json','w'))
