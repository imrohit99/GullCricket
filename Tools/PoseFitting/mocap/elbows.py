import numpy as np, sys
sys.path.insert(0,"/Users/svedere/RGBMoCap-work/scripts")
from analyze_lib import *
J,fps=load(sys.argv[1]); G=frame(J)(J)
for f in map(int,sys.argv[2:]):
    out=[]
    for S,E,W in ((16,18,20),(17,19,21)):
        a=G[f,E]-(G[f,S]+G[f,W])/2; out.append(np.round(a/np.linalg.norm(a)*40))
    sh=(G[f,16]+G[f,17])/2; h=(G[f,20]+G[f,21])/2
    print(f, 'front',out[0],'back',out[1],'hands-shoulders',np.round(h-sh),'head z',round(G[f,15,2]))
