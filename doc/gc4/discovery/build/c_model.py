from paths import *
import json,re,html,collections as C
from lib import *
from model_data import OB,RE,VB,load,cases
M='Use cases'
from uc_data import FIX,DEC
RAW,F=load()
for _i,_f in enumerate(sorted(F,key=lambda f:(f['object'],f['verb']))):
    _d={**FIX,**DEC}.get(_i)
    if _d: _f['call'],_f['why']=_d[0],re.sub('<[^>]+>','',_d[1])
F=[f for f in F if f['n'] not in('See your other appointments in GC\'s calendar','Send a planned workout to a watch or head unit','Share or copy an activity to another athlete in GC')]; K,GR,OPP=cases()
NM={o[0]:o[1] for o in OB}; NM['app']='The app itself'; NM['settings']='Settings'
fixw=lambda s:s.replace('The maintainer has to choose.','To be decided.').replace("'","’").replace(' - ',', ')
KN={'y':'Yours','r':'Used again','c':'In and out','w':'Worked out'}
# the five new things: what the design has today
def nw(o,d,df): 
    for v,_ in VB: GR[(o,v)]=dict(object=o,verb=v,design=d.get(v,df)[0],say=d.get(v,df)[1])
X=('missing','Not in the design as a thing of its own.'); NA=('n/a','Not needed.')
nw('timeoff',{'add':('partly','Load has Away this week. Nothing takes Thursday to Sunday, or an illness.'),'see':('partly','Charts can have a grey band for illness. Nothing says where the dates come from.'),'share':NA,'batch':NA,'analyse':NA,'relate':('missing','Home, Load and charts all need it, and nothing joins them to it.'),'automate':('partly','Home stops judging when you say you are unwell.')},X)
nw('kit',{'automate':('missing','Strava names the bike or shoes. GC writes the name into a detail, and nothing adds up.'),'share':NA},X)
nw('ride',{'find':NA,'add':('in','Ride it, in Train.'),'see':('in','On a riding dashboard, with or without a film.'),'change':('partly','Harder, easier, skip and pause are drawn. Some of it is only in the pictures.'),'remove':('partly','You can throw a ride away at the end. If the trainer drops out, GC throws it away for you.'),'relate':('missing','It should tell the activity which workout or course it was.'),'analyse':('in','The after page, step by step.'),'share':NA,'batch':NA,'automate':('partly','Connecting and countdown. Staying awake is not said, and nor is coming back after a crash.')},X)
nw('dashboard',{'find':('partly','In the Library with charts. Yours have no list.'),'add':('in','From + in the tabs, blank or ready made.'),'see':('in','A page of tiles that fills the window.'),'change':('in','Tiles drag, resize and change on the page.'),'remove':('in','Take the tab off, with Undo.'),'relate':('in','It sits in a perspective, and shows what the sidebar has picked.'),'analyse':('in','Press a tile to go to its chart.'),'share':('missing','GC saves one as a file. The design has no way to.'),'batch':NA,'automate':NA},X)
nw('fix',{'find':('in','A box in the Activity editor.'),'add':('partly','Your own in Python, in Settings. No page is drawn.'),'see':('in','What it would do, before you do it.'),'change':('partly','Its settings are in the panel. It is not said if yours are kept for next time.'),'remove':('partly','Your own, in Settings. Not drawn.'),'relate':NA,'analyse':NA,'share':('missing','No way to give one to somebody else.'),'batch':('in','On others too.'),'automate':('in','When imported, or when saved.')},X)
from now_data import REQ,FN as FN8,GAP as GAP8
_st={'d':'designed','p':'partly'}; _k={f"{q['id']}#{i}":r for q in K for i,r in enumerate(q['reqs'])}
for k8,(s8,c8,w8) in REQ.items(): _k[k8].update(status=_st[s8],chapter=c8,gap=w8)
for r in _k.values():
    if r.get('chapter')=='train2': r['chapter']='train'
for s8,l8 in FN8.items():
    for n8 in l8:
        m8=[f for f in F if f['n'].startswith(n8)]; assert m8,n8
        for f in m8: f['design']=s8
cnt=C.Counter(c['design'] for c in GR.values()); rq=[q for c in K for q in c['reqs']]; rc=C.Counter(q['status'] for q in rq); fc=C.Counter(f['call'] for f in F); fd=C.Counter(f['design'] for f in F)
cs=C.defaultdict(list); [cs[c['object']].append(c['id']) for c in K]; fo=C.Counter(f['object'] for f in F)
json.dump
AR=dict(athlete='you',timeoff='time off',ride='the ride',kit='kit',threshold='thresholds',plantemplate='a plan from the Library',load='load and fitness',readiness='readiness',best='a best')
data=dict(ob=[dict(id=o[0],n=o[1],k=o[2],w=o[3],h=o[4],o=o[5],new=o[6],f=fo[o[0]],a=AR.get(o[0],('an ' if o[1][0] in 'AEIO' else 'a ')+o[1].lower())) for o in OB],re=[list(r) for r in RE],vb=[list(v) for v in VB],
 g={o[0]:[[GR[(o[0],v)]['design'][0],fixw(GR[(o[0],v)]['say'])] if (o[0],v) in GR else ['n','Not needed.'] for v,_ in VB] for o in OB},
 f=[[fixw(f['n']),f['object'],f['verb'],f['call'],f['design'],fixw(f['why']),fixw(f['where']),f['ev'],f['chapter'],f['reach']] for f in sorted(F,key=lambda f:([o[0] for o in OB]+['settings','app']).index(f['object']))])
open(OUT+'model.js','w').write('window.GCM='+json.dumps(data,ensure_ascii=False,separators=(',',':'))+';')

ch('stories',M,'In people’s words','Seventy people with something to do, and what GC4 must do for each. A requirement says what has to happen, and not how it looks.')
note('<b>These came before the model.</b> Each now belongs to one of <a href="#cases">the use cases</a>, which link back here. They use some older words, such as <i>race plan</i> for a plan for the day.')
raw(f'<div class="x-bar" id="cb"><button type="button" data-c="" aria-pressed="true">All {len(rq)} requirements</button><button type="button" data-c="missing" aria-pressed="false">Missing, {rc["missing"]}</button><button type="button" data-c="partly" aria-pressed="false">Partly there, {rc["partly"]}</button><button type="button" data-c="designed" aria-pressed="false">Designed, {rc["designed"]}</button></div>')
SL={'designed':('Designed','next'),'partly':('Partly','research'),'missing':('Missing','built')}
order=[o[0] for o in OB]
def case(c):
    n=C.Counter(q['status'] for q in c['reqs'])
    rr=''.join(f'<tr data-s="{q["status"]}"><td><span class="x-dot {q["status"]}"></span>{html.escape(fixw(q["t"]))}{("<small>"+html.escape(fixw(q["gap"]))+"</small>") if q["gap"] else ""}</td><td>{SL[q["status"]][0]}</td></tr>' for q in c['reqs'])
    return f'<details class="x-case" id="case-{c["id"]}"><summary><span><b>{html.escape(fixw(c["title"]))}</b><small>{html.escape(fixw(c["who"]))}</small></span><span class="x-pips" aria-label="{n["designed"]} designed, {n["partly"]} partly, {n["missing"]} missing">'+''.join(f'<i class="{q["status"]}"></i>' for q in sorted(c['reqs'],key=lambda q:['designed','partly','missing'].index(q['status'])))+f'</span></summary><div class="x-cb"><p><b>What sets it off.</b> {html.escape(fixw(c["when"]))}</p><ol>'+''.join(f'<li>{html.escape(fixw(s))}</li>' for s in c['steps'])+f'</ol><table><thead><tr><th>GC4 must</th><th>In the design</th></tr></thead><tbody>{rr}</tbody></table></div></details>'
for o in order:
    l=[c for c in K if c['object']==o]
    if l: raw(f'<section class="x-cg"><div class="x-t"><h2 id="stories--{o}">{NM[o]}</h2></div>'+''.join(case(c) for c in l)+'</section>')

ch('gaps',M,'What is missing','What the model, the use cases and the sweep of the code turned up, with where each would go and how soon it matters.')
W={'a':'Before release','b':'Soon after','c':'Later'}
DONE8=[]
def gt(r):
    DONE8.extend((x[0],x[1],GAP8[x[0]]) for x in r if x[0] in GAP8); r=[x for x in r if x[0] not in GAP8]
    tab(['What','Why it matters','Where it goes','When'],[[f'<b>{a}</b>',b,c,W[d]] for a,b,c,d in r],'x-gap')
h('Things that should be joined, and aren’t','The parts are drawn. Nothing carries you from one to the next.')
gt([('An event and its race plan','<i>Keep this plan</i> in Pacing has nowhere to go, and the event has watts of its own typed in. Two answers to one question will disagree','<a href="#event">Event</a> holds the course, the setup and the plan. <a href="#pacing">Pacing</a> opens from it','a'),
('An event and how it went','The event stops at the start line. No result, nothing learned, and no list of races you have done','<a href="#event">Event</a>, after the day','a'),
('One list of courses','The Library says routes and Aero says courses, with different names in each','<a href="#library">Library</a> keeps them. Train, Aero and events pick from it','a'),
('An activity and what it was','It doesn’t remember its workout, course or setup. Today, tomorrow’s session ridden early isn’t matched','Kept when a ride ends, and can be set by hand','a'),
('A recording and the plan it was for','GC matches them on import and says nothing. The design doesn’t mention it','<a href="#data">Import</a> says what it matched, with Undo','a'),
('Events without a season','A newcomer who says what they are training for has no season to put it in','The files, and <a href="#calendar">Calendar</a>','a')])
h('Things GC does today that the design left out','None was dropped on purpose, and all should stay.')
gt([('Getting activities out','One or many, to FIT, TCX, GPX, CSV and others, and all your metrics as a table. Nothing in the design exports an activity','⋯ on an activity, and on several you have picked','a'),
('Doing one thing to many','Set a detail, export or delete. The Editor does it for fixes only','Tick them, or take all that a filter leaves. One action, one Undo','a'),
('Segments','A piece of road that is found in every activity, with every time you rode it. They have no home, in GC or here','<a href="#library">Library</a>, beside courses. Made in Activities','a'),
('Marking a test','Critical Power and the fitness models use tests. There is no way to say <i>this was a test</i>','A press on any interval','a'),
('Your own zones','How many, what they are called, power for sports other than the bike, and edges set by hand for one date','<a href="#settings">Zones</a>','a'),
('Dates that move with today','The last six weeks, the year so far, everything. GC has 16 ready made, and you can make your own','The order by <i>Dates</i> in <a href="#sidebar">the sidebar</a>','a'),
('Details that help','A usual value, a list to choose from, one that fills in another, and notes for an interval','Settings, <i>Activity details</i>','a'),
('Measures from a file','Weights and HRV from a CSV, and where each reading came from','Your pages, <i>Weight and heart</i>','a'),
('Films that keep pace','A film speeds up and slows down with you, from a timing file','Kept with its course','a'),
('Charts and dashboards as files','To keep, or to give to a friend. A metric of your own should go with them','⋯ on a chart, and the Library','a'),
('A ride by distance','Every drawing is against time. A climb or a course needs distance','<a href="#chart-ride">The ride chart</a>','a'),
('Your fitness at the start','For somebody with no old files, a number to start Fitness from','<a href="#load">Load</a>','b'),
('A chart as a table of numbers','And the best way to read one with a screen reader','⋯ on a chart','b')])
h('Things neither has')
gt([('Putting a backup back','GC makes backups and can’t open them. Nor does a backup hold your own metrics, details or fixes','Your athletes, behind the initials','a'),
('What the Library starts with','A new athlete opens it and finds good charts, dashboards and perspectives. GC ships 63 tabs in 8 perspectives today, made by many hands. Five are web pages made by Python, and have to be made again','<a href="#library">Library</a>','a'),
('How you feel, in one tap','Home relies on it, and nowhere is drawn to give it','<a href="#home">Home</a>','a'),
('Workouts for runners and swimmers','The plan has runs and swims with steps. The editor has only watts','<a href="#workout-editor">Workout editor</a>, in pace, and by distance','a'),
('Plans in the Library','To look through, read about, and place so they end on your event','<a href="#library">Library</a>, a fourth tab','a'),
('Time off','Illness, injury, holidays. Home, Load and charts all need the same dates','<a href="#calendar">Calendar</a>','a'),
('A pace or heart rate to suggest','GC estimates from power only, so a runner is never offered a new number','<a href="#critical-power">Critical Power</a>, and Zones','b'),
('A session on your watch','Most people don’t ride every session on a trainer','An account, or a file. It needs a service that takes it','b'),
('Kit that adds itself up','Bikes, wheels, tyres and shoes, with a date and a distance. A setup is made of it','Your pages, <i>Bikes and shoes</i>','b'),
('What each day asks for, and what you have done','Every number should be able to show how it was worked out, for that day','Press a metric','b')])
h('Answered since','These were on the lists above, and have a place now.')
tab(['What','Where it is'],[[f'<b>{a_}</b>',c_] for a_,b_,c_ in DONE8],'x-gap')
assert len(DONE8)==len(GAP8),set(GAP8)-{x[0] for x in DONE8}
h('What becomes possible','Once they are joined.')
pick=['The event remembers','What is this kit worth on my course?','Weeks to go','The plan beside the race','Every time on this road','A season that worked, made into a plan','The hard bit of the race as a workout','Training days that know your life','Changes over time, on one line','Your usual hill as a quiet test']
od={fixw(o['n']):o for o in OPP}; SZ={'S':'Small','M':'Medium','L':'Large'}
tab(['Idea','What it does','What it needs first','Size'],[[f'<b>{x}</b>',fixw(od[x]['what']),fixw(od[x]['needs']) or 'Nothing','%s'%SZ[od[x]['size']]] for x in pick],'x-gap')
note('These came from asking what two joined things could do together. None has been tried with real training.')

ch('sweep','Getting there','Everything GC does','Every action, option and thing that happens by itself in GC today, read from the code, with what the model says should become of it.')
p(f'There are {len(F):,}. <b>{fc["stays"]}</b> stay as they are, <b>{fc["changes"]}</b> change, and <b>{fc["goes"]}</b> go. The design covers {fd["in"]} of them, {fd["partly"]} partly, and misses {fd["missing"]}.')
raw('<div id="gs"></div>')
note('It was read from the code on the charting branch, on 31 December 2026, and not from running GC. The same thing found twice has been counted once where it was noticed.')
