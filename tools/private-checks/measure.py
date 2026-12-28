import csv,statistics as st,sys
from pathlib import Path
from collections import defaultdict
vv=[]
for v in ('hp-next','hp-tag','hp341'):
 z=defaultdict(list)
 for f in Path(sys.argv[1]).glob(v+'-*.csv'):
  for row in csv.reader(f.read_text().replace(chr(92)+'n',chr(10)).splitlines()):
   if len(row)!=6: continue
   t,name,k,ms,*_=row
   z[name].append(float(ms))
   if name in ('horizontal','vertical'): z['navigation'].append(float(ms))
 vv.append(z)
for name in vv[0]:
 assert len({len(z[name]) for z in vv})==1
 a,b,c=[st.median(z[name]) for z in vv]
 print(name,len(vv[0][name]),round(a,4),round(b,4),round(c,4),round(100*(c-a)/a,1),round(100*(c-b)/b,1))
