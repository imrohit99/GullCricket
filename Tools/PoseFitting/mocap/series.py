import numpy as np, sys
sys.path.insert(0,"/Users/svedere/RGBMoCap-work/scripts")
from analyze_lib import *
J,fps=load(sys.argv[1]); G=frame(J)(J); st=int(sys.argv[2]) if len(sys.argv)>2 else 3
print('fps',fps,'frames',len(G))
print(' f  frontX backX frontZ | handsX handsY handsZ | pelvZ fKnee bKnee lean')
for i in range(0,len(G),st):
    h=(G[i,20]+G[i,21])/2; tr=G[i,12]-G[i,0]
    print(f'{i:3d} {G[i,7,0]:6.0f} {G[i,8,0]:6.0f} {G[i,7,2]:5.0f} | {h[0]-G[i,8,0]:6.0f} {h[1]-G[i,8,1]:6.0f} {h[2]:6.0f} | {G[i,0,2]:5.0f} {ang(G[i,1],G[i,4],G[i,7]):5.0f} {ang(G[i,2],G[i,5],G[i,8]):5.0f} {np.degrees(np.arctan2(tr[0],tr[2])):4.0f}')
