import os, shutil, subprocess
S='/private/tmp/claude-503/s/958790747095/scratchpad/'
T='/Users/svedere/.claude/projects/-Users-svedere-UnrealEngine/43296a68-f217-41d3-9395-ef6cb2473753/tool-results/mcp-Claude_Browser-blob-'
A='1797526403371-';B='1797526403372-';C='1797526407075-';D='1797526491082-'
F={'s0800':A+'ljpd57','s1000':A+'kw9hxn','s1100':A+'dbxf9n','s1200':A+'vyibf8','s1300':A+'jr91c3','s1400':A+'43kkxk','s1500':B+'ycfzxg','s1560':B+'dvt4ix','s1600':B+'a9q2rs','s1630':B+'3hogmf','s1660':B+'cleyh4',
'u1680':C+'aqhiy7','u1700':C+'3gvpih','u1720':C+'ule4vx','u1740':C+'omh2qh','u1770':C+'l85v85','u1800':C+'3ko0bw','u1860':C+'6vwrvc','u1940':C+'c3tvke','u2040':'1797526407076-ji2m0w',
'v2650':D+'d49nky','v2820':D+'pgpzvf','v2860':D+'d9eehs','v2900':D+'jv631m','v3040':D+'e4cfkj','v3800':D+'i1covn'}
for d in ('ks','kso'):
    shutil.rmtree(S+d,ignore_errors=True); os.makedirs(S+d)
for k,v in F.items(): shutil.copy(T+v+'.png',S+'ks/'+k+'.png')
fs=[S+'ks/'+k+'.png' for k in sorted(F)]
out=subprocess.run([S+'fj',S+'kso']+fs,capture_output=True,text=True).stdout
row={};n=None
for l in out.splitlines():
    if l[0] in 'suv': n=l.split()[0]; row[n]={}
    elif l.startswith('  2D'):
        p=l.split(); row[n][p[1].replace('_joint','')]=(int(p[2]),int(p[3]),float(p[4]))
short={'left_shoulder_1':'LS','right_shoulder_1':'RS','left_forearm':'LE','right_forearm':'RE','left_hand':'LH','right_hand':'RH','left_upLeg':'LHip','right_upLeg':'RHip','left_leg':'LK','right_leg':'RK','left_foot':'LA','right_foot':'RA','neck_1':'N','root':'root','head':'nose','left_ear':'Lear','right_ear':'Rear'}
for n,r in row.items(): print(n,' '.join(f'{short[k]}:{x},{y}'+('?' if c<.3 else '') for k,(x,y,c) in r.items() if k in short))
subprocess.run([S+'fsheet',S+'kso',S+'kso.png'])
