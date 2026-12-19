import subprocess,os,shutil,json,sys
from PIL import Image
S='/private/tmp/claude-503/s/958790747095/scratchpad/'
T='/Users/svedere/.claude/projects/-Users-svedere-UnrealEngine/43296a68-f217-41d3-9395-ef6cb2473753/tool-results/mcp-Claude_Browser-blob-'
def r(a,b): return [a+(b-a)*i/7 for i in range(8)]
L=[('A1','1797531564139-aq7zwd',r(151.4,152.45)),('A1','1797531564140-pudz4a',r(152.6,154.35)),
('A2','1797531477956-u1kk3f',r(170.2,171.6)),('A2','1797531477957-knt6z4',r(171.8,173.2)),('A2','1797531477957-5mkq8m',r(173.4,174.8)),
('A3','1797531477957-6zc8lj',r(181,182.4)),('A3','1797531477957-dubjxp',r(182.5,183.9)),
('A4','1797531482290-lwxyk5',r(216,217.4)),('A4','1797531482290-7190pi',r(217.6,219)),('A4','1797531482290-eypd6x',r(219.2,221.3)),
('B5','1797531482290-uf7na7',r(139.3,141.05)),('B5','1797531482290-5vekxq',r(141.3,143.05)),
('S6','1797531564140-4g4zls',r(203.6,205.35)),('S6','1797531564140-6plxkv',r(205.6,207.7)),
('S6','1797531660338-s97n5f',r(205.95,206.65)),('B5','1797531660338-x4s9fj',r(140.6,141.65)),('N1','1797531550410-ittgh1',r(60.2,61.6)),('N2','1797531550410-fas2u5',r(66.8,68.9)),('N2','1797531550410-l6e7cg',r(69.2,71.3))]
for d in('kt','kto'): shutil.rmtree(S+d,ignore_errors=True); os.makedirs(S+d)
im0=Image.open(T+L[0][1]+'.jpg'); print(im0.size)
names=[]
for c,f,ts in L:
    im=Image.open(T+f+'.jpg'); W,H=im.size
    for i,t in enumerate(ts):
        x=(i%4)*W/4; y=(i//4)*H/2
        n=f'{c}_{t:.2f}'; 
        if n in names: continue
        names.append(n)
        k=im.crop((int(x),int(y),int(x+W/4)-1,int(y+H/2)-1)); k=k.resize((k.width*2,k.height*2),Image.LANCZOS); k.save(S+'kt/'+n+'.png')
out=subprocess.run([S+'fj',S+'kto']+[S+'kt/'+n+'.png' for n in names],capture_output=True,text=True).stdout
row={};n=None
short={'left_shoulder_1':'LS','right_shoulder_1':'RS','left_forearm':'LE','right_forearm':'RE','left_hand':'LH','right_hand':'RH','left_upLeg':'LHip','right_upLeg':'RHip','left_leg':'LK','right_leg':'RK','left_foot':'LA','right_foot':'RA','neck_1':'N','head':'nose','left_ear':'Lear','right_ear':'Rear'}
for l in out.splitlines():
    if l[0]!=' ': n=l.split()[0]; row[n]={}
    elif l.startswith('  2D'):
        p=l.split(); k=p[1].replace('_joint','')
        if k in short: row[n][short[k]]=(int(p[2])/2,int(p[3])/2,float(p[4]))
json.dump(row,open(S+'obs.json','w'))
print(len(row))
# sheets
for c in sorted({a[0] for a in L}):
    ns=[q for q in names if q.startswith(c)]
    w,h=200,327
    sh=Image.new('RGB',(8*w,((len(ns)+7)//8)*h))
    for i,q in enumerate(ns): 
        p=S+'kto/'+q+'.jpg'
        if os.path.exists(p): sh.paste(Image.open(p).resize((w,h)),((i%8)*w,(i//8)*h))
    sh.save(S+'kt_'+c+'.png')
