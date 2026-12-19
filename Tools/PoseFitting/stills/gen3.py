"""Writes the Drive table from the fit to many clips. The recovery after the hold is set from the stills by eye."""
import json,math
S='/private/tmp/claude-503/s/958790747095/scratchpad/'
G='/Users/svedere/UnrealEngine/GullCricket/Source/GullCricket/Game/'
d=json.load(open(S+'fit3.json')); P=d['P']; B=d['B']; AT=d['at']
def v(a,p=0): return 'FVector('+', '.join((f'{q:.{p}f}'.replace('-0.00','0.00') if p else f'{round(q)}.')+'f' for q in a)+')'
X=[ # front heel, front lift, front turn, back heel, back turn, face, look
(0,0,10,0,0,(.55,.75,-.3),'AtBowler'),(-6,3,14,0,0,(.4,.88,-.2),'AtBowler'),(-18,8,24,2,0,(.3,.95,-.25),'AtPitch'),(-16,3,36,6,0,(.3,.93,0),'AtPitch'),
(0,0,40,14,10,(.1,.9,-.3),'AtBat'),(0,0,40,24,20,(.79,.6,-.2),'AtBat'),(0,0,40,30,26,(.93,.36,.1),'AtBat'),(0,0,40,36,30,(.94,.2,.3),'AtBat'),(0,0,40,40,32,(.92,.15,.4),'AtBat')]
N={0:'Waiting: knees soft, hips back, hands by the back pocket, and the bat held up behind.',1:'The front toe comes up, as the bat rises.',2:'The stride, with the bat at its highest and the toe still up.',4:'The front foot is flat, and the hands lead the bat down.',5:'Meeting the ball under the eyes, over the front knee.',7:'The front elbow leads the hands up to the face, with the bat hanging down.',8:'A checked finish, held, with both feet still where they landed.'}
L=[]
def row(at,hips,hl,turn,lean,twist,tilt,ff,fh,ft,bf,bh,bt,hands,blade,face,fe,be,look):
    return f'		{{ {at:.3f}f, {v(hips)}, {round(hl)}.f, {round(turn)}.f, {round(lean)}.f, {round(twist)}.f, {round(tilt)}.f, {v(ff)}, {fh}.f, {ft}.f, {v(bf)}, {bh}.f, {bt}.f, {v(hands)}, {v(blade,2)}, {v(face,2)}, {v(fe)}, {v(be)}, {look} }},'
FWD=[0,0,0,0,3,5,7,9,11]
for i in range(9):
    p,b=P[i],B[i]; p[0]+=FWD[i]; p[2]-=FWD[i]/5; fh,fl,ft,bh,bt,face,look=X[i]
    h={}
    for s in 'LR':
        a=[b[s+'E'][k]-(b[s+'S'][k]+b[s+'H'][k])/2 for k in range(3)]; n=math.sqrt(sum(q*q for q in a)); h[s]=[q/n*40 for q in a]
    n=math.sqrt(sum(q*q for q in p[22:25]))
    if i in N: L.append('		// '+N[i])
    bf=sum(P[k][8] for k in range(0,10))/10
    L.append(row(AT[i],p[:3],p[26],p[3],p[4],p[5],p[6],((p[7] if i!=3 else P[4][7])-11.7,p[25],fl),fh,ft,(bf+11.7,0,0),bh,bt,b['mid'],[q/n for q in p[22:25]],face,h['L'],h['R'],look))
    if i==8: last=(p,b,h,bf+11.7)
p,b,h,bx=last; fx=(p[7]-11.7,p[25],0); m=b['mid']
C='FVector(900.f, 700.f, 60.f)'
L.append(row(.65,(p[0]+2,p[1],p[2]+2),p[26]-3,p[3],p[4],p[5]+2,p[6],fx,0,40,(bx,0,0),42,32,(m[0],m[1],m[2]+6),(.34,-.04,-.94),(.92,.15,.4),h['L'],h['R'],C))
L.append('		// Then up out of it: the bat drops down across the front pad, the back foot comes through, and the batter stands and watches.')
L.append(row(.95,(p[0]+7,p[1]+3,-9),18,52,14,0,-10,fx,0,40,(bx+6,0,3),40,32,(m[0]-8,28,m[2]+6),(.15,.5,-.85),(.95,-.1,.15),(34,-16,14),(8,-24,-28),C))
L.append(row(1.25,(p[0]+14,-3,-6),11,46,10,-2,-4,fx,0,38,(bx+22,0,5),30,26,(32,23,113),(.15,.9,-.4),(.95,-.1,.15),(34,-16,-8),(-6,-26,-26),C))
L.append(row(1.6,(p[0]+18,-2,-5),8,40,8,-2,0,fx,0,36,(bx+36,0,1),12,18,(20,22,101),(.2,.85,-.5),(.95,-.15,.1),(34,-14,-14),(-18,-24,-24),C))
L.append(row(2.1,(p[0]+20,-1,-4),7,36,8,0,0,fx,0,34,(bx+40,0,0),0,14,(16,21,94),(.25,.6,-.76),(.95,-.15,.2),(34,-14,-16),(-22,-22,-24),C))
t='\n'.join(L); print(t)
f=open(G+'CricketPoses.cpp').read()
a=f.index('	const FDriveKey Drive[] = {\n')+len('	const FDriveKey Drive[] = {\n'); z=f.index('	};\n	/** The aim of the drive')
f=f[:a]+t+'\n'+f[z:]; open(G+'CricketPoses.cpp','w').write(f)
