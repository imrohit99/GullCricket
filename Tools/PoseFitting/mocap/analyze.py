import numpy as np, sys, json
def load(p):
    z=np.load(p); J=z['joints'].astype(float); return J, float(z['fps'])
def frame(J):
    # up axis: head - ankles
    d=(J[:,15]-(J[:,7]+J[:,8])/2).mean(0); up=np.zeros(3); ax=np.argmax(abs(d)); up[ax]=np.sign(d[ax])
    h=lambda v: v-np.outer(v@up,up) if v.ndim>1 else v-(v@up)*up
    L,R=J[:5,1].mean(0),J[:5,2].mean(0)
    X=h(L-R); X/=np.linalg.norm(X)            # toward bowler (left hip leads for a right-hander)
    Y=np.cross(up,X)                          # candidate
    toe=h((J[:5,10]+J[:5,11]-J[:5,7]-J[:5,8]).mean(0))
    if toe@Y<0: Y=-Y                          # off side = where the toes point at stance
    ground=min(J[:,7]@up)-0.08                # ankle sits ~8 cm above the ground
    H=(J[:5,15]@up).mean()-ground+0.12        # head joint to crown
    s=175.0/ (H*100)                          # scale to a 175 cm batter, in cm
    def g(p): return np.stack([p@X, p@Y, p@up-ground],-1)*100*s
    return g
def ang(a,b,c):
    u,v=a-b,c-b; return np.degrees(np.arccos(np.clip((u*v).sum(-1)/np.linalg.norm(u,axis=-1)/np.linalg.norm(v,axis=-1),-1,1)))
J,fps=load(sys.argv[1]); g=frame(J); G=g(J)
back=G[:,8]; front=G[:,7]; hands=(G[:,20]+G[:,21])/2
hz=hands[:,2]; top=int(np.argmax(hz[:len(hz)*2//3])); con=top+int(np.argmin(hz[top:top+int(fps*0.6)]))
fin=con+int(np.argmax(hz[con:con+int(fps*1.2)]))
out={}
for name,i in [('stance',2),('top',top),('contact',con),('finish',fin)]:
    tr=G[i,12]-G[i,0]; lean=np.degrees(np.arctan2(tr[0],tr[2]))
    out[name]=dict(frame=i,t=round((i-con)/fps,3),stride=round(front[i,0]-back[i,0]),width=round(front[i,1]-back[i,1]),
      pelvis_z=round(G[i,0,2]),pelvis_x=round(G[i,0,0]-back[i,0]),front_knee=round(ang(G[i,1],G[i,4],G[i,7])),back_knee=round(ang(G[i,2],G[i,5],G[i,8])),
      trunk_lean=round(lean),hands=[round(q) for q in hands[i]-[back[i,0],back[i,1],0]],head_z=round(G[i,15,2]),
      front_elbow=round(ang(G[i,16],G[i,18],G[i,20])),back_elbow=round(ang(G[i,17],G[i,19],G[i,21])))
print(json.dumps(out,indent=0).replace('\n',' '))
