#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Create ChartTest, a throwaway athlete with synthetic rides for testing charts.

    python3 util/make_charttest_athlete.py <folder>
    GoldenCheetah <folder> ChartTest

Creates 79 rides: a season of 77, a typical ride (2 hours) and a stress ride
(5 hours, more series). The same rides are produced every time. Refuses to
touch an athlete that already exists.
"""
import random,math,sys,os
from datetime import datetime,timedelta,timezone
from zoneinfo import ZoneInfo
if len(sys.argv) != 2: sys.exit(__doc__)
root=os.path.join(sys.argv[1],'ChartTest')
if os.path.exists(root): sys.exit(root+' already exists')
for d in 'activities tempActivities imports records downloads bak config cache calendar workouts logs temp quarantine planned snippets media'.split():
    os.makedirs(os.path.join(root,d))
def config(name,text): open(os.path.join(root,'config',name),'w').write(text)
config('athlete-general.ini','[General]\nversionused=5021\n\n[upgradesuccess]\nfolder=true\n')
config('athlete-preferences.ini','[General]\nnickname=ChartTest\nweight=75\nsex=0\n')
config('power.zones',"2000/01/01: CP=250\nFTP=245\nW'=20000\nPmax=1000\n")
config('hr.zones','2000/01/01: LT=165, RestHr=50, MaxHr=188\n')
out=os.path.join(root,'activities'); L=ZoneInfo('Europe/London'); random.seed(42)
def ride(start,secs,name,base,extra=False,intervals=5):
    loc=start.replace(tzinfo=L); utc=loc.astimezone(timezone.utc)
    s=[];km=0;hr=95;w=base;smo2=68;alt=60;temp=9;ivs=[]
    blk=secs//(intervals+1)
    for i in range(intervals):
        a=blk*(i+1)-blk//3; ivs.append((f'Effort {i+1} ',a,a+300))
    for t in range(secs+1):
        on=any(a<=t<b for _,a,b in ivs)
        grade=3*math.sin(t/410)+1.5*math.sin(t/97)
        tgt=base*(1.45 if on else .85)+12*grade
        w+= .15*(tgt-w)+random.gauss(0,18); p=0 if (t%613)<9 else max(0,w)
        cad=0 if p==0 else max(50,88+5*math.sin(t/60)+random.gauss(0,3)-grade)
        hr+=.012*((92+.33*w)-hr)+random.gauss(0,.25)
        v=max(8,30-2.6*grade+.03*(p-200)+random.gauss(0,.4)); km+=v/3600
        alt+=v/3.6*grade/100
        smo2+=.02*((74-.065*w)-smo2)+random.gauss(0,.3); temp=9+3*math.sin(t/3000)
        d={'SECS':t,'KM':round(km,5),'WATTS':round(p),'CAD':round(cad),'KPH':round(v,2),'HR':round(hr),'ALT':round(alt,1),'SLOPE':round(grade,2)}
        d['NM']=round(p/(cad*2*math.pi/60),1) if cad else 0
        if extra: d.update(TEMP=round(temp,1),LRBALANCE=round(50+2*math.sin(t/700)+random.gauss(0,1),1),THB=round(12+.3*math.sin(t/500),2),SMO2=round(smo2,1))
        s.append('\t\t\t{ '+', '.join(f'"{k}":{x}' for k,x in d.items())+' }')
    txt='{\n\t"RIDE":{\n\t\t"STARTTIME":"%s UTC ",\n\t\t"RECINTSECS":1,\n\t\t"DEVICETYPE":"Synthetic ",\n\t\t"IDENTIFIER":" ",\n\t\t"TAGS":{\n\t\t\t"Sport":"Bike ",\n\t\t\t"Workout Code":"%s "\n\t\t},\n\t\t"INTERVALS":[\n%s\n\t\t],\n\t\t"SAMPLES":[\n%s\n\t\t]\n\t}\n}\n'%(utc.strftime('%Y/%m/%d %H:%M:%S'),name,
      ',\n'.join(f'\t\t\t{{ "NAME":"{n}", "START": {a}, "STOP": {b}, "COLOR":"#ff8800", "PTEST":"false" }}' for n,a,b in ivs),',\n'.join(s))
    open(os.path.join(out,loc.strftime('%Y_%m_%d_%H_%M_%S')+'.json'),'w').write(txt)
d0=datetime(2026,6,22,9,0,0);n=0
for w in range(26):
    for off,mins in ((1,60),(3,75),(5,120)):
        d=d0+timedelta(weeks=w,days=off)
        if d<datetime(2026,12,18): ride(d,mins*60,'Season',165+w*1.5+random.uniform(-15,15)); n+=1
ride(datetime(2026,12,20,9,0,0),7200,'Typical 2h',205)
ride(datetime(2026,12,21,9,0,0),18000,'Stress 5h',180,True,8)
print(n+2,'rides')
