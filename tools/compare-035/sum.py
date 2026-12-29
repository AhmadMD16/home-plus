from pathlib import Path
import math,csv,statistics as st,sys,collections as c
def load(d,v):
 src=sorted(Path(d).glob(v+'-[0-9]*.csv'))+sorted(Path(d).glob(v+'-start-*.csv'))
 out=c.defaultdict(list);other=c.defaultdict(list)
 for f in src:
    for typ,tag,k,ms,p,q in csv.reader(f.open()):
        out[tag].append(float(ms))
        if tag in ('horizontal','vertical'):out['navigation'].append(float(ms))
        if tag in ('fold','closing_tail','opening_tail','forecast'):out['weather'].append(float(ms))
        if typ=='frame' and tag!='home':out['all'].append(float(ms))
 return out
a,b=[load(sys.argv[1],v) for v in sys.argv[2:4]]
for k in a:
 if k not in b:continue
 m,n=[st.median(r[k]) for r in [a,b]]
 print('%-20s %5d %5d  %9.5f %9.5f %7.1f%%  %6.2f %6.2f'%(k,len(a[k]),len(b[k]),m,n,(n/m-1)*100,*[sorted(x[k])[math.ceil(len(x[k])*.95)-1] for x in [a,b]]))
