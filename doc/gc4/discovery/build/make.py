import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from paths import *
from lib import *; import lib
S='Start here'
ch('why',S,'What GC4 is for','The conversation you’d have with a coach, if you had one.')
p('<b>This is a draft.</b> It’s here to be argued with. Things will change, some will go, and some may never be built. The best time to say that something’s wrong is now.')
h('What it stands on','GoldenCheetah was built on these, and so is GC4. They come before anything it believes about training.')
rules([
('Honest.','It says what it knows, how sure it is, and when nobody knows. It counts how often it’s been wrong, and shows you. This book is held to the same: <a href="#references">every study it leans on is listed</a>, with how much of it we read.'),
('Nothing hidden.','Press a number, and see what went into it, how it was worked out, and what was left out. What GC4 thinks about you is there for you to read, and to put right.'),
('Open.','It’s free, and so is the code, under the GPL. Anybody can check the sums, change them, and pass them on. You can take everything with you, in files that other programs read.'),
('Yours.','It’s an app you have, and not a service you’re allowed to use. Your training is on your computer and your phone, and goes nowhere unless you send it. There’s no account. <a href="#files--what-leaves-your-computer">What leaves your computer</a> is a short list.')])
p('The last one matters more than it ever did. A lot of training now lives on somebody else’s computer, where it can be sold, stolen or switched off. There’s no GC4 server with your resting heart rate on it, so nobody can break in and take it. That leaves looking after it to you, so GC4 <a href="#settings">keeps a copy</a> every week.')
h('How it’s different','GC has grown for twenty years, mostly by adding. GC4 isn’t the same thing with a new coat of paint.')
tab(['','GC','GC4'],[
['<b>Opinions</b>','Shows you everything, and leaves you to it','Has its own. It says what it would do, and why. Yours still go first'],
['<b>Who it’s for</b>','Cyclists, triathletes and coaches','You, coaching yourself, and no apology for it. Somebody with thirty athletes to look after needs a different tool'],
['<b>What comes first</b>','What it can do','What it’s like to use. If something can’t be made simple, it waits or it goes']])
p('<b>So we’re taking things away, and some of them are things people enjoy.</b> GC does 1,090 separate things. 112 go, and about half of the rest change. Each was somebody’s good idea. All together they’re why it takes so long to learn.')
rules([
('Riding screens you write yourself','as web pages. There are dashboards in their place.'),
('Your own charts in Plan.','They go in Trends, where planned training is drawn with done.'),
('A percentage for keeping to the plan.','It’s a sentence about the sessions that matter.'),
('Colours and icons for each kind of activity.','There’s one set, and it’s the same for everybody.'),
('Eight of the 39 settings for Critical Power,','and the toolbar, and the agenda, and the sidebar sections you show and hide.'),
('Old formats and services','that few people seem to use, or that have had their day.')])
p('We’ve been fairly ruthless, and we’ll have got some of it wrong. <a href="#uc-sum">What goes, and why</a>, is all written down. The old interface <a href="#order">stays for one more release</a>, so there’s time to say so. And it’s open, so nobody can stop you putting something back.')
h('What GC4 believes','You coach yourself, and GC4 advises you. An adviser with no opinions is only a calendar, so these are its own.')
rules([
('Discipline beats motivation, and talent is luck.','You can’t choose your luck, so work on the part you can. Turning up is good. Doing it right is better. Some days that means going when you’d rather not. Some days it means stopping when you’d rather go on.'),
('Being ready is more than a set of numbers.','You need the fitness, and then you need the details: eating for seven hours, climbing in 40 degrees, getting down the other side. Which details depends on <a href="#an-event">the day</a>.'),
('How long matters as much as how hard.','An hour at low intensity is easy. A day of it is hard, and that is what endurance sport is about. There’s <a href="#load-is">no exchange rate</a> between the two: 2 × 20 minutes isn’t four hours, whatever the chart says.'),
('Easy isn’t lazy.','A hard ride leaves you buzzing, and that feels like progress. It’s only a feeling. Ride your easy days too hard, and you can’t do the hard ones, or the long ones, properly.'),
('Rest is where the training pays off.','We break ourselves to get stronger again. Don’t skip the good part. It’s true of a week, and it’s true of a year: nobody is at their best all the time, and some fitness is worth losing on purpose.'),
('Without tests, you’re guessing.','So they aren’t optional. They aren’t a torture session once a month, either. They’re part of the training, in the plan from the first day, and each is there to answer a question.'),
('The best test is a race.','Even if it’s only a friend and a hill. You’ll go harder than you ever would alone, you’ll enjoy it, and you won’t notice that it was a test.'),
('There are three levers, and no one number for them.','How often, how hard and how long. The blue line squeezes all three into one, so it can’t tell a better athlete from a busier one. It’s <a href="#load-is">a signpost</a>, and not the destination.'),
('Your life comes first.','Work, family and sleep aren’t in the way of the training. They decide how much of it you can use. If Sunday is theirs, then nothing was missed on Sunday.'),
('You should be enjoying this.','Nobody is paying you. If it hasn’t been fun for a while, something in the plan is wrong, and it isn’t you.')])
p('<a href="#ways-to-coach">Your beliefs go first.</a> Where you have none, GC4 leans on these, and says so. <a href="#rests">What each one rests on</a> says which come from studies, and which are only ours.')
h('Who it is for')
p('You train yourself. You’ve bought a power meter and a good bike, so nobody needs to tell you to try. This probably isn’t your first go at it. You know what you like and what you can’t stand, you may know what it is to start again, and you have a life as well.')
h('What is missing')
p('A coach knows about training, but you can look that up. What you don’t have is the conversation. What will this race take? Have I got the time? Is it working? Is it time to stop?','With a coach, that is a negotiation. Without one, you might never have it. GC4 is there to start it, and to put the facts in front of you.')
h('How we see it')
raw('<div class="x-mis"><div class="t"><p><b>An event</b><span>makes demands</span></p><p class="me"><b>An athlete</b><span>is a body and a person</span></p><p><b>A life</b><span>sets limits</span></p></div><p class="pl"><b>The plan</b><span>is the deal between the three. When one of them changes, you make it again.</span></p><ol><li><b>Train and rest</b><span>First to get better, then to get race ready</span></li><li><b>Race</b><span>With what you have on the day</span></li><li><b>Learn</b><span>And start again, better informed</span></li></ol></div>')
p('The body has capabilities, which can be measured and trained. The person has feelings, preferences and a past. The person decides if the body gets trained at all.')
h('What we hold to','How GC4 behaves, whatever it believes about training.')
rules([
('The plan is always wrong.','It is a best guess, and it changes as you do. A missed session is news, and not a failure. The question is what to do from here.'),
('Be opinionated, and never stubborn.','There are many ways to train. GC4 says what it would do, and why. Do it your way, and it helps you do that well.'),
('The best session is one you will do.','Some love hills, some hate tests, and some would rather ride in the dark than on a turbo. That is something to work with.'),
('How you feel is evidence.','Health, motivation, enjoyment and belief count as much as anything a sensor says. If the numbers say you are fine and you say you aren’t, GC4 believes you.'),
('Know when to stop building.','As the day gets near, accept where you are and make the most of it. The plan changes to suit you, and not the other way round.'),
('Compare yourself with yourself.','You respond in your own way, and your past shows how. That is worth more than what works for somebody else.'),
('Earn belief.','Show the evidence, admit the doubt, and say so when a goal has gone out of reach. Belief goes when the promises don’t come true.')])
h('What it isn’t')
p('<b>You coach yourself, and GC4 <a href="#the-coach">advises you</a>.</b> It does much of a coach’s work, on your terms. It isn’t one, and doesn’t pretend to be. It can’t care about you, and it can’t know how you feel unless you say. It won’t boil you down to one score. What it can do is notice when a conversation is due, bring the facts, and be straight with you. What you decide is up to you.')
note('<b>Read this first, and hold the rest to it.</b> The model follows from it. Every chapter about the app was checked against it in January 2027. <a href="#sci-defaults">Where each default comes from</a> says what is behind the numbers GC4 starts with, and which of them are only habit.')
ch('start',S,'What is in here','What GC4 is, who it’s for, what it believes, and how each view and app looks and works.')
h('Three things, and what each is for')
tab(['','What it decides'],[['<b>GC4 design</b> (this)','What the app is, who it’s for, what it believes, what people do in it, and how each view and app looks and works'],['<b><a href="#values">GC4 design system</a></b>','How everything looks, moves and answers: values, words, parts, charts, tiles, and the behaviour every view shares'],['<b><a href="#prototype">GC4 prototype</a></b>','Both of them, working. If it and a document disagree, the prototype is right, and the document is out of date']])
h('The parts of this one')
raw('<div id="start-parts"></div>')
pic('home','Home, on an ordinary day. Every athlete and number in this document is made up')
h('The questions it answers','GC has had the science for years, and shows what you did in more ways than anything else. GC4 starts with these, and keeps that depth behind each answer.')
tab(['The question','Where it is answered'],[['What should I do today, and why?','<a href="#home">Home</a>'],['Is it working?','<a href="#home">Home</a>, <a href="#trends">Trends</a>, <a href="#critical-power">Critical Power</a>'],['Will I be ready in time?','<a href="#ready">Am I ready?</a>, <a href="#load">Load</a>'],['Am I ready for everything the day asks?','<a href="#ready">Am I ready?</a>, <a href="#event">Event</a>, <a href="#aerolab">Aerolab</a>, <a href="#pacing">Pacing</a>'],['How did that go?','<a href="#activities">Activities</a>, <a href="#how">How it went</a>']])
h('Six rules')
rules([('Say the finding, then show it.','One sentence, then the number, then the chart.'),('A real performance outranks a model.','Models explain and predict. They don’t get to say you improved.'),('Show the doubt.','“Can’t tell yet” is a normal answer.'),('Open every verdict.','One press shows what it used, the rule, and what was left out.'),('Suggest one thing.','The plan is always wrong, so it adapts. It never changes without you.'),('Use the proper word.','CP, W′, P-max, LT1, W′bal, as in the Science section of goldencheetah.org, with a plain name beside each.')])
h('Reading this','It goes from the outside in: the whole app, then each view, then the apps in its tabs.')
rules([('Start with <a href="#prototype">the prototype</a>.','It’s the quickest way to see what all this is. The book says why it’s like that.'),('Each chapter says how far along it is:','built, next to build, designed, needs research, or an idea.'),('Charts, tiles and controls aren’t here.','They’re in the <a href="#values">design system</a>, where you can try them. A link with an arrow goes there.'),('Pictures get larger when you press them,','and follow the dark and light switch.'),('GC','is the app as it is today, and <b>GC4</b> is the new one.')])
ch('status',S,'Where everything stands','Every view and app, and what is behind them, with how far along each is. Press one to go there.')
raw('<div id="status-here"></div>')
import c_two,c_talk,c_things,c_map,c_sci,c_model,c_app,c_you,c_rest,c_uc,c_fit
import c_refs
from c_data import SECT
USECT={'What changes':['uc-sum','cases','asis','stories','gaps'],'Conversations':['rhythm','meet','take','aims','road','daily','after-session','weekly','the-day','learn','up','goal','noticed']}
PO=[('Start here',['why','start','prototype','status']),('What GC4 believes',['rests','the-coach','ways-to-coach','load-is']),('What is known',['sci','sci-mix','sci-order','sci-long','sci-respond','sci-compete','sci-rest','sci-coach','sci-defaults']),('The information model',sum(SECT.values(),[])),('Use cases',sum(USECT.values(),[])),('The whole app',['fit','shapes','coach-talk','hello','two','phone','frame','sidebar','sets','settings']),('The views',['v-you','v-home','v-plan','v-train','activities','trends','v-aero','v-library']),('Apps',['apps','home','ready','you-week','abilities','coached','kit','calendar','the-deal','load','how','event','happened','train','riding','workout-editor','dash','critical-power','aerolab','pacing','activity-editor','library','sharing','data']),('Future directions',None),('Getting there',['order','files','sweep','open']),('References',['references'])]
for c in CH:
    for s_,l_ in USECT.items():
        if c['id'] in l_: c['sect']=s_
by={c['id']:c for c in CH}; new=[]
for q,ids in PO:
    l=[by[i] for i in ids] if ids else [c for c in CH if c['part']==q]
    for c in l: c['part']=q; new.append(c)
assert len(new)==len(CH),set(by)-{c['id'] for c in new}
CH[:]=new
from c_app import VIEWS,shape,KN
IN={'dash':('activities',0),'home':('v-home',0),'ready':('v-home',1),'event':('v-plan',4),'calendar':('v-plan',0),'the-deal':('v-plan',1),'load':('v-plan',2),'how':('v-plan',3),'happened':('activities',1),'train':('v-train',0),'riding':('v-train',0),'workout-editor':('v-train',1),'activity-editor':('activities',6),'critical-power':('trends',2),'aerolab':('v-aero',0),'pacing':('v-aero',1),'library':('v-library',0),'sharing':('v-library',0)}
EX={'dash':' It is the first tab in <a href="#trends">Trends</a> too, and you can add more.','critical-power':' It is in <a href="#activities">Activities</a> too, for one ride.','aerolab':' It is in <a href="#activities">Activities</a> too, for the ride you picked.','event':' The line at the top right of Home comes here too.'}
VN={v[0]:v for v in VIEWS}
IN.update({'you-week':('v-you',0),'abilities':('v-you',1),'coached':('v-you',2),'kit':('v-you',3)})
DST=dict(zip('chart-ride chart-point chart-layouts chart-motion chart-marks chart-settings chart-empty chart-rules chart-engine chart-parts tiles tile-settings questions words values today'.split(),['How a chart behaves','Pointing and picking on a chart','Chart layouts','How charts move','Gridlines and marks','Chart settings','When there’s little to show','Charts','What charts need underneath','Chart parts','Tiles on a dashboard','Settings of a tile','Apps that work something out','Words','Values','Where everything goes']))
_f=lambda t:re.sub(r'@@([a-z0-9-]+)@@',lambda x:DST.get(x[1]) or by[x[1]]['title'],t)
by['fit']['b']=[_f(x) for x in by['fit']['b']]
from done_data import DONE
from fit_data import D as FD
import c_fit as CF
US={}
for u in CF.ids: US.setdefault(DONE[u][0] if u in DONE else FD[u]['sc'],[]).append(u)
for c in CH:
    if c['part']=='Apps' and US.get(c['id']): c['b'].append('<div class="x-t"><h3>The use cases it answers</h3><p class="x-ucs">'+' · '.join(CF.LK(u) for u in US[c['id']])+'</p></div>')
print('uc targets',{k:len(v) for k,v in US.items()}, [k for k in US if k not in by])
for i,(w,k) in IN.items():
    v=VN[w]; nth=['first','second','third','fourth','fifth','sixth','last'][k]
    by[i]['b'].insert(0,f'<div class="x-where">{shape(v[1],v[2],[] if w=="v-library" else [x[0] for x in v[3]],k,v[4]).replace("@@","")}<p><b>An app</b> in <a href="#{w}">{v[1]}</a>{", where there are no tabs" if w=="v-library" else ", in the "+nth+" tab"}. {"The sidebar has: "+v[2][0].lower()+v[2][1:]+"." if v[2] else "There is no sidebar."}{EX.get(i,"")}</p></div>')
for i in('activities','trends'):
    v=VN[i]; by[i]['b'].insert(0,f'<div class="x-view">{shape(v[1],v[2],[x[0] for x in v[3]],0,1).replace("@@","App")}<dl><dt>Sidebar</dt><dd>{v[2]}</dd><dt>Perspectives</dt><dd>{__import__("c_app").PS[i]}</dd><dt>Tabs</dt><dd class="t">'+__import__("c_app").tabsof(v)+'</dd><dt>Can you add tabs?</dt><dd>Yes, charts and apps, kept as <a href="#sets">perspectives</a></dd></dl></div>')
for i in [c for c in CH if c['part'] in('Charts','Dashboards')][:0]: pass
# single live parts used in two places
def lift(c,slot):
    global CH
    s=open(G+f'components/{c}/preview.html').read(); body=re.search(r'<body[^>]*>(.*)</body>',s,re.S)[1]
    for j in re.findall(r'<script>(.*?)</script>',body,re.S):
        if j not in lib.JSx: lib.JSx.append(j)
    return '<div class="x-live">'+re.sub(r'<script>.*?</script>','',body,flags=re.S)+'</div>'
GO='chart-ride chart-point chart-layouts chart-motion chart-marks chart-settings chart-empty chart-rules chart-engine chart-parts values words parts-do parts-enter parts-find parts-show parts-tell parts-plantrain today tiles tile-settings questions'.split()
class _G:
    __contains__=lambda _,i:i in GO or i.startswith('part-') or i.split('--')[0] in GO
GOID=_G(); lib.JSx.clear()
def todS(t): return re.sub(r'href="#([^"]+)"',lambda m:f'data-ds title="Opens the design system" href="{ds(m[1])}"' if m[1] in GOID else m[0],t)
parts=[]; [parts.append(c['part']) for c in CH if c['part'] not in parts]
BL={'What GC4 believes':'Its opinions about training and coaching, and what each of them rests on. Yours go first.','What is known':'The studies behind it all, what they found, and how far to trust them.','The information model':'Eleven objects, such as athlete, plan and activity. What is in each, and how they join up.','Use cases':'What people come to do, as it is in GC and as it will be, with the conversations that join it up.','The whole app':'A desktop app and a companion on your phone, the first ten minutes, and how it fits together: the rail, the sidebar, perspectives and tabs, and settings.','The views':'What is on the rail. Each has a sidebar and tabs.','Apps':'Calendar, Load, dashboards, Aerolab and the rest: screens made for one job.','Future directions':'What comes later, and what has to be proved first.','References':'Every paper, book and article this rests on, where each is used, and how much of it was read.','Getting there':'The order of work, your data, and what isn’t settled.'}
startparts='<nav class="x-parts" aria-label="Parts">'+''.join(f'<a href="#{next(c["id"] for c in CH if c["part"]==q)}"><b>{q}</b><span>{BL[q]}</span></a>' for q in parts[1:])+'</nav>'
note_={'data':'Import, calculators, athletes'}
SH={'riding':'Live tiles, what always stays, and tiles over a film.','stories':'70 of them, with 250 requirements.','gaps':'What should be joined, what was left out, and what is new.','sweep':'Every action in GC today, and what becomes of it.','frame':'Views, sidebars, perspectives, tabs, and what goes in them.','sidebar':'What each view’s sidebar holds, and your training.','sets':'A stack of ways of looking, each with its own tabs.','chart-ride':'One to try, the legend, and the four states of a chart.','chart-point':'Point, click, drag and Esc on every kind of chart, and what you can keep.','chart-layouts':'AllPlot’s stacks, as layouts of one chart.','chart-motion':'Every transition, playing, with its time.','chart-marks':'Zones, usual ranges, dated bests, scatters and donuts.','dash':'A page of tiles: arranging, comparing, filling the page.','tiles':'Thirteen kinds, three sizes, and controls that step back.','tile-settings':'The chart’s panel, beside the page.','chart-settings':'One panel beside the chart, in place of tabs.','chart-rules':'Lines, text, strengths of grey, and which chart to use.','chart-parts':'Legend, bars, scatter, settings and the rest.','load':'The load that meets a target by its date, and a plan that adapts to it.','aerolab':'Which position is faster, by virtual elevation.','questions':'One frame for anything that works out an answer.','home-thinks':'Verdicts, and one change at a time.','trends':'What a week, a phase or a season added up to.','own-apps':'Questions that users write and share.','chart-ideas':'Finding similar efforts, asking a chart, travelling through a season.'}
rows=''.join(f'<tr class="x-gr"><th colspan="3">{q}</th></tr>'+''.join(f'<tr><td><a href="#{c["id"]}">{c["title"]}</a></td><td>{SH.get(c["id"]) or re.split(r"(?<=[.?!]) ",c["lead"])[0]}</td><td><span class="x-st {c["st"]}">{ST[c["st"]]}</span></td></tr>' for c in CH if c['part']==q and c['id'] not in('order','open','chart-engine')) for q in parts[1:])
status=f'<div class="x-t"><div class="x-scroll"><table class="x-status"><tbody>{rows}</tbody></table></div></div>'
out=[]
for c in CH:
    b=''.join(c['b']).replace('<div id="start-parts"></div>',startparts).replace('<div id="status-here"></div>',status)
    if c['id']=='chart-parts': # the working chart lives in one place only
        b=re.sub(r'(<section class="x-comp" id="part-ridechart">.*?)<div class="x-live">.*?</div>(?=<div class="x-t x-c2">)',r'\1<div class="x-t"><p class="x-note">The working one is in <a href="#chart-ride">How a chart behaves</a>.</p></div>',b,flags=re.S)
    st=f'<span class="x-st {c["st"]}">{ST[c["st"]]}</span>' if ST[c['st']] else ''
    out.append(f'<section class="x-ch" id="{c["id"]}" data-part="{c["part"]}" hidden><header class="x-t"><p class="x-kick">{c["part"]}{" · "+c["sect"] if c.get("sect") and c["sect"]!=c["title"] else ""}{st}</p><h1>{c["title"]}</h1><p class="x-lead">{c["lead"]}</p></header>{b}<nav class="x-pn"></nav></section>')
nav=''.join(f'<div><h2>{q}</h2>'+''.join((f'<h3>{c["sect"]}</h3>' if c['id'] in('map','uc-sum','rhythm') else '')+f'<a href="#{c["id"]}"'+(f' class="{"vw" if c["id"]==SECT.get(c["sect"],[0])[0] and c["sect"]!="Overview" else "in"}"' if c.get('sect') else '')+f'>{c["title"]}</a>' for c in CH if c['part']==q)+'</div>' for q in parts)
# the season of power curves, the same picture as on the front of the design system
_cv=open(G+'components/Cover/preview.html').read(); _sv=re.search(r'<svg.*?</svg>',_cv,re.S)[0].replace('width="960" height="320"','viewBox="0 0 960 262"',1)
out[0]=out[0].replace('<header','<div class="x-cv x-wide">'+_sv+'</div><header',1); assert 'id="why"' in out[0]
tcss=open(TOK).read(); lt=re.search(r'\[data-theme=light\]\{(.*?)\}',tcss)[1]
open(OUT+'parts.css','w').write('/* the shared parts of GC4, with their values */\n'+tcss+'@media(prefers-color-scheme:light){:root:not([data-theme]){'+lt+'}}\n'+open(G+'components/bundle.css').read())
out=[re.sub(r'@@T:([\w-]+)@@',lambda m:DST.get(m[1]) or next(c['title'] for c in CH if c['id']==m[1]),o) for o in out]
out=[o.replace('#part-screensplit','#activity-editor').replace('#part-screendataeditor','#activity-editor') for o in out]
page=open(SRC+'page.html').read().replace('@@NAV',nav).replace('@@BODY','\n'.join(out)).replace('@@PARTJS','\n'.join('{'+j+'}' for j in lib.JSx))
for _a,_b in [('Critical Power and Aerolab are ordinary charts with controls in M10a. The full frame, with its four questions, is for later.','Critical Power is an ordinary chart with controls in M10a. The full frame, with its four questions, comes with the new Aerolab.'),
 ('Drawn, but only in version 2.','Drawn, and it needs its rules worked out.'),('Also version 2.','Drawn.'),('Runs from any day come with version 2.','Runs from any day too, with how sure each one is.'),
 ('builds Critical Power and Aerolab in','builds Critical Power in'),('They are the first to need controls on the screen','It’s the first to need controls on the screen')]:
    if _a not in page: print('not in page:',_a[:50])
    page=page.replace(_a,_b)
page=todS(c_refs.cite(page,{c['id']:c['title'] for c in CH}))
open(OUT+'index.html','w').write(page)
assert page.count('x-bd')
used=set(re.findall(r'data-n="([^"]+)"',page)); m=set(re.findall(r'img/(m-\d+)',page))
allf={f'{n}-{k}.webp' for n in used for k in 'dl'}|{x+'.webp' for x in m}
for f in os.listdir(IMG):
    if f not in allf: os.makedirs(OUT+'unused',exist_ok=True); os.rename(IMG+f,OUT+'unused/'+f); print('unused',f)
ids=set(re.findall(r' id="([^"]+)"',page)); print('broken links',{x for x in re.findall(r'href="#([^"]+)"',page)}-ids); print(len(CH),'chapters',len(page)//1024,'KB',len(allf),'pictures'); print([w for w in ['Mark ','Mark’s','canvas','2009','Marmotte','LEGEND.md','CHARTING.md'] if w in page])

exec(open(SRC+'fix_model.py').read())
exec(open(SRC+'lib_sweep.py').read())
