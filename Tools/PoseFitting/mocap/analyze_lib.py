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
    leg=(np.linalg.norm(J[:,1]-J[:,4],axis=1)+np.linalg.norm(J[:,4]-J[:,7],axis=1)).mean()
    s=0.491*175.0/(leg*100)                   # thigh+shank = 0.491 of height; scale to a 175 cm batter
    def g(p): return np.stack([p@X, p@Y, p@up-ground],-1)*100*s
    return g
def ang(a,b,c):
    u,v=a-b,c-b; return np.degrees(np.arccos(np.clip((u*v).sum(-1)/np.linalg.norm(u,axis=-1)/np.linalg.norm(v,axis=-1),-1,1)))
