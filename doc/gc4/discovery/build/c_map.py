from lib import *
from c_data import OBJ,LINK,SECT,NAME,Y,P_,N
from lib import CH
T='The information model'
def dia(h_,label,boxes,edges,cards=()):
    """boxes: x,y,w,title,sub,link,cls; edges: path, (x,y,text,anchor)"""
    o=f'<div class="x-t"><div class="x-on"><svg viewBox="0 0 1060 {h_}" role="img" aria-label="{label}"><defs><marker id="m-{abs(hash(label))%9999}" viewBox="0 0 8 8" refX="7" refY="4" markerWidth="7" markerHeight="7" orient="auto"><path d="M0 0L8 4L0 8z"/></marker></defs>'
    m=f'm-{abs(hash(label))%9999}'
    for x,y,t,l1,l2,link in cards:
        o+=f'<a href="#{link}"><rect x="{x}" y="{y}" width="300" height="128" rx="16" class="b"/><text x="{x+22}" y="{y+38}" class="h">{t}</text><text x="{x+22}" y="{y+68}" class="l">{l1}</text><text x="{x+22}" y="{y+88}" class="l">{l2}</text></a>'
    for x,y,w,t,s,link,c in boxes:
        k=' dk' if c=='dk' else ''
        b=f'<rect x="{x}" y="{y}" width="{w}" height="54" rx="10" class="b{k}{" wk" if c=="wk" else ""}{" el" if c=="el" else ""}"/><text x="{x+w/2}" y="{y+24}" class="t{k}">{t}</text><text x="{x+w/2}" y="{y+42}" class="s{k}">{s}</text>'
        o+=f'<a href="#{link}">{b}</a>' if link else b
    for d,lb in edges:
        o+=f'<path d="{d}" class="r" marker-end="url(#{m})"/>'
        if lb: o+=f'<text x="{lb[0]}" y="{lb[1]}" class="v" style="text-anchor:{lb[3] if len(lb)>3 else "middle"}">{lb[2]}</text>'
    raw(o+'</svg></div></div>')
KEY='<b>Solid</b> is what the page is about. <b>Dashed</b> is an estimate, and not a fact. <b>Pale</b> belongs to another page. Press one to go there.'
def things(n,joined=True):
    o=[x for x in OBJ if x[0]==n][0]
    h('What it holds')
    for g,l in o[3]:
        if g: h3(g)
        tab(['Thing','What it is','What it carries','In GC today'],[[f'<b><a href="#{k}">{a}</a></b>' if k and k!=o[1] else f'<b>{a}</b>',b,c,d] for a,b,c,d,k in l],'x-things4')
    h('What it’s joined to')
    tab(['','',''],[[f'{n} {v}',f'<a href="#{LINK[t]}"><b>{t}</b></a>',w] for v,t,w in o[4]],'x-join')
def put(id,n,title,lead,draw):
    """the object's own table goes first on a page that was written earlier"""
    c=[x for x in CH if x['id']==id][0]; old=c['b'][:]; c['b'][:]=[]
    import lib; was=lib.cur; lib.cur=c
    draw and draw(); things(n); new=c['b'][:]; c['b'][:]=new+old; lib.cur=was
    if title: c['title']=title
    if lead: c['lead']=lead
# ---- the whole
cn=lambda o:[x for g in o[3] for x in g[1]]
ch('map',T,'All of it','Eleven objects. Everything that GC4 knows about belongs to one of them.')
def card(x,y,n,l1,l2): return (x,y,n,l1,l2,LINK[n])
def allmap():
    W,H=230,88
    L=[(20,230,'Athlete','Who you are, and your time'),(415,230,'Plan','Season, phases, sessions'),(810,230,'Workout','What to do'),(810,650,'Activity','What you did. Facts'),(20,650,'Model','Turns facts into estimates')]
    O=[(415,440,'Coach','Watches, and advises','b'),(415,20,'Event','What the day asks','b el'),(810,20,'Course','The road','b el'),(810,860,'Equipment','What you used','b el'),(415,860,'Data','Where it came from','b el'),(20,860,'Chart','Draws any of the others','b el')]
    o='<div class="x-t"><div class="x-on x-all"><svg viewBox="0 0 1060 968" role="img" aria-label="A loop of five. The athlete starts and limits a plan. The plan uses workouts. A workout becomes an activity. An activity gives facts to a model. The model gives estimates of the athlete. In the middle, the coach watches activities, advises on the plan and gets to know the athlete. An event pulls the plan, and is on a course, which a workout can follow. Equipment is used in an activity, and data brings activities in. Charts draw any of them"><defs><marker id="m-l" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="16" markerHeight="16" markerUnits="userSpaceOnUse" orient="auto"><path d="M0 0L10 5L0 10z" class="lm"/></marker><marker id="m-s" viewBox="0 0 8 8" refX="7" refY="4" markerWidth="10" markerHeight="10" markerUnits="userSpaceOnUse" orient="auto"><path d="M0 0L8 4L0 8z"/></marker></defs>'
    for d,x,y,t,a in [('M250 274H405',328,260,'starts, and limits','middle'),('M645 274H800',722,260,'uses','middle'),('M970 318V640',956,400,'becomes','end'),('M810 676H260',530,664,'gives facts to','middle'),('M90 650V328',104,500,'estimates','start')]:
        o+=f'<path d="{d}" class="r lp" marker-end="url(#m-l)"/><text x="{x}" y="{y}" class="v lv" style="text-anchor:{a}">{t}</text>'
    for d,x,y,t,a in [('M530 108V220',542,170,'pulls','start'),('M645 64H800',722,52,'is on','middle'),('M925 230V118',937,180,'can follow','start'),
      ('M530 440V328',542,390,'advises on','start'),('M415 484H200V328',212,472,'gets to know','start'),('M860 650V484H655',668,472,'is watched by','start'),
      ('M925 860V748',937,810,'is used in','start'),('M530 860V716H800',665,704,'brings in','middle')]:
        o+=f'<path d="{d}" class="r" marker-end="url(#m-s)"/><text x="{x}" y="{y}" class="v" style="text-anchor:{a}">{t}</text>'
    for x,y,n,l in L: o+=f'<a href="#{LINK[n]}"><rect x="{x}" y="{y}" width="{W}" height="{H}" rx="14" class="b dk"/><text x="{x+W/2}" y="{y+39}" class="t dk">{n}</text><text x="{x+W/2}" y="{y+62}" class="s dk">{l}</text></a>'
    for x,y,n,l,c in O: o+=f'<a href="#{LINK[n]}"><rect x="{x}" y="{y}" width="{W}" height="{H}" rx="14" class="{c}"/><text x="{x+W/2}" y="{y+39}" class="t">{n}</text><text x="{x+W/2}" y="{y+62}" class="s">{l}</text></a>'
    raw(o+'</svg></div></div>')
allmap()
p('<b>Follow the thick line.</b> An <b>athlete</b> agrees a <b>plan</b>. It uses <b>workouts</b>, and each becomes an <b>activity</b>. That gives facts to a <b>model</b>, which gives better estimates of the athlete, and round it goes.','The <b>coach</b> is in the middle, watching what happens and advising on the plan. The pale ones help: the <b>event</b> pulls, and the rest say where, on what, and where it came from.')
h('The eleven objects')
tab(['Object','What it is','What is in it','Things','In GC today'],[[f'<a href="#{o[1]}"><b>{o[0]}</b></a>',o[2],', '.join(x[0] if i==0 else x[0][0].lower()+x[0][1:] if not x[0].startswith('GC') else x[0] for i,x in enumerate(cn(o))),str(len(cn(o))),f'{sum(x[3]==Y for x in cn(o))}, and {sum(x[3]==P_ for x in cn(o))} partly' if sum(x[3]!=N for x in cn(o)) else 'None'] for o in OBJ],'x-objs')
p('Each has a page that lists everything in it, what each thing carries, and what it’s joined to. The <a href="#things">Index</a> has them all in one place.')
h('Facts, models and estimates','Every number in GC4 says which it is.')
tab(['','What it is','For example','Can it be wrong?'],[
['<b>Fact</b>','Recorded, or counted from what was recorded','247 W for 20 minutes, on 3 April','Only if the recording is'],
['<b>Model</b>','Some sums, and what they assume','The CP model: you can hold CP for a long time, and go above it until W′ runs out','Always, a little'],
['<b>Estimate</b>','What a model says about you, once it’s fitted to your facts','CP 263 W, give or take 6','Yes. So it says by how much'],
['<b>Forecast</b>','What it says about a day that hasn’t come','268 to 276 W by 20 June','Yes, and more so']])
p('<a href="#o-model">Model</a> has the whole of it.')
h('What can be lost, and what can’t')
tab(['','For example','If it’s lost'],[
['<b>It happened, or you said it</b>','A recording. Your weight on Monday. A bad knee. What we agreed','<b>Gone.</b> So it is kept, backed up, and never changed without a trace'],
['<b>Worked out from that</b>','Metrics, the mean-max curve, estimates, what is normal for you','Nothing is. It can be worked out again, and often is'],
['<b>Worked out, and then told to you</b>','A forecast made in March. A piece of advice. An assessment','<b>Gone.</b> Work it out again in June, and you get June’s answer']])
p('GC has the first two, and keeps them well apart. The third is new. A forecast is a calculation, so it looks as if it could be thrown away. But if GC4 is to say how often it was right, <b>it has to keep what it said on the day</b>.')
h('Where each one is in the app')
tab(['','Where you find it'],[
['<b>Athlete</b>','<a href="#v-home">Home</a> for how you are today, and <a href="#v-plan">Plan</a> for your week and your kept time. The rest is behind your initials'],
['<b>Event</b>','<a href="#event">Plan</a>, and the top of Home'],
['<b>Plan</b>','<a href="#v-plan">Plan</a>, and today’s session on Home'],
['<b>Coach</b>','Home, and wherever it has something to say'],
['<b>Activity</b>','<a href="#activities">Activities</a>'],
['<b>Equipment</b>','Behind your initials, all in one place. <a href="#v-train">Train</a> connects to it, and <a href="#v-aero">Aero</a> measures a setup'],
['<b>Workout</b>','<a href="#v-library">Library</a>, to find or write one. <a href="#v-train">Train</a>, to ride one. Home, for today’s'],
['<b>Model</b>','<a href="#critical-power">Critical Power</a>, <a href="#load">Load</a> and <a href="#v-aero">Aero</a>'],
['<b>Course</b>','<a href="#v-library">Library</a>, and <a href="#v-aero">Aero</a> for a race'],
['<b>Chart</b>','Every view'],
['<b>Data</b>','<a href="#settings">Settings</a>, and Accounts behind your initials']])
p('<b>The Library is a place, and not an object.</b> What belongs in it? You go there to look for it, it’s used in more than one place, and it could come from somebody else. Workouts, courses, segments, plans, charts, dashboards and perspectives pass, and so do the metrics you’ve added and ways to coach. Filters and equipment don’t.')
h('Rules for all of them')
rules([
('Everything has a name of its own that never changes.','What you call it can change, and so can its date. Nothing that points to it gets lost.'),
('Things fall in a period by their date.','They don’t live inside it. Delete a season, and its events and activities stay.'),
('Whatever points to something says so at both ends.','An activity knows its workout, and the workout lists every time you rode it.'),
('Worked-out numbers are never typed.','You can see where one came from, and leave out an effort it rests on.'),
('A number is offered, and never put in for you.','A new CP is a suggestion until you take it.'),
('What was made keeps the numbers it was made with.','A pacing plan from April still says what your CP was in April. If that has changed, it tells you.'),
('Removing says what uses it.','A thing with a history is retired, and not deleted. You sold the bike, but you still rode it.'),
('The same few things can be done to anything you use again:','keep, copy, change, remove, save as a file, and bring in.')])
h('What has to change in GC','GC has most of this already. Six things in how it’s joined up don’t fit GC4.')
tab(['In GC today','In GC4'],[
['<b>An activity’s name is its start time</b>, and a workout’s is where its file is. Move either, and what pointed to it may not find it','Everything has a name that never changes'],
['<b>A planned session is an activity that hasn’t happened.</b> The same kind of file, in another folder, joined by a file name','<a href="#a-session">A session</a> is its own thing, with a job. A workout is only one way to do it'],
['<b>A course is a sort of workout</b>, and a segment is somewhere else again','<a href="#o-course">Courses</a> are their own thing. Events, race plans and rides all use the same one'],
['<b>An event is kept inside a season</b>','It belongs to you. You can have one before you have a season'],
['<b>An estimate is one number</b>','It says how sure it is, and what it used'],
['<b>Nothing remembers what it told you</b>','It’s all kept: <a href="#coach-side">forecasts, advice, and your answers</a>']])

# ---- tests and results
ch('a-test',T,'Test and result','How GC4 finds out if something moved, and where the answer is kept.')
dia(394,'A phase has tests. A test is done in a session, which becomes an activity. The activity has efforts. An effort is read as a result. The result changes an ability, and may suggest a new threshold. It is set beside the forecast',[
 (30,50,180,'Phase','wants to move something','a-phase','el'),(290,50,200,'Test','or a check, or a rehearsal','a-test','dk'),(570,50,180,'Session','on a day','a-session','el'),(830,50,200,'Activity','what you did','you-did','el'),
 (830,190,200,'Effort','a stretch of it','you-did','el'),(570,190,180,'Result','what it showed','a-test','dk'),(290,190,200,'Ability','what you can do','range','el'),(30,190,180,'Demand','what the event needs','an-event','el'),
 (570,330,180,'Forecast','what we said before','coach-side','el'),(290,330,200,'Threshold','the number you train to','o-fit','el')],[
 ('M210 77H282',(246,68,'has')),('M490 77H562',(526,68,'is done in')),('M750 77H822',(786,68,'becomes')),('M930 104V182',(940,148,'has','start')),
 ('M830 217H758',(794,208,'is read as')),('M570 217H498',(534,208,'changes')),('M290 217H218',(254,208,'set against')),
 ('M660 244V322',(670,288,'is compared with','start')),('M390 244V322',(400,288,'may suggest a new','start'))])
p(KEY)
h('What a test carries')
tab(['','For example'],[
['<b>What it’s for</b>','Power for an hour. Every test belongs to one demand, or two'],
['<b>Which kind</b>','<a href="#a-phase">A test, a check or a rehearsal</a>'],
['<b>Which part</b>','The baseline, on the way, or at the end'],
['<b>How it’s done</b>','3 minutes and 12, all out, on the same hill, with half an hour between'],
['<b>What is read from it</b>','CP, from both efforts'],
['<b>What it’s compared with</b>','The baseline on 2 March'],
['<b>How small a change it can see</b>','About 8 W. So a phase that should bring 5 needs another test'],
['<b>What we expected</b>','258 to 266 W. Written down before, and not after']])
h('What a result carries')
tab(['','For example'],[
['<b>What came out</b>','CP 263 W, give or take 6'],
['<b>Where it came from</b>','Two efforts on 25 April. Press it, and there they are'],
['<b>What kind it is</b>','You <b>can do</b> this. Or you <b>can do at least</b> this, if you held back'],
['<b>How it was</b>','Rested, 14 degrees, on your own'],
['<b>Beside the forecast</b>','Inside it'],
['<b>Beside last time</b>','Up 11 W, which is more than the doubt. So it moved'],
['<b>If it counts</b>','Yes. You can strike one out, and say why: ill, a flat battery, or your heart wasn’t in it']])
h('Five results that are easily muddled','Each belongs to something different, and answers its own question.')
tab(['The result of','The question','For example','Kept with'],[
['<b>An effort</b>','What can you do?','300 W for six minutes, four hours in','The activity'],
['<b>A session</b>','Did it do its job?','Yes, and it was harder than it should have been','The session'],
['<b>A test</b>','Where is it now?','CP 263 W','The ability, as one more point in its history'],
['<b>A phase</b>','Did it move?','Up 11 W. The target was 12','The phase'],
['<b>An event</b>','How did the day go?','Ten demands, and how each went. And if you enjoyed it','The event']])
p('They build on each other, from the top down. None of them is ever worked out from the one below: a bad day doesn’t mean that your CP was wrong, and a good one doesn’t prove that the plan was right.')
h('Not every result has a number')
p('Eating, descending, riding in a bunch. What is read there is what you say: fine, tense, never again. It’s kept in the same way, with a date, and it’s compared with last time just the same.')
h('In GC today')
p('You can mark an <a href="#o-int">interval</a> as a <b>performance test</b>. The fitness model is fitted to them, and Critical Power can be. What is missing is what the test was for, what you expected, and what it was compared with.')

# ---- recording
ch('d-rec',T,'Activity','Something you did, planned or not. The recording, and what the recording can’t know.')
dia(534,'An original file is read into a recording, which has data series and extra data. An activity holds the recording, was for a session, and has intervals. An interval can match a segment, or be an effort. An effort can be a test, which gives a result, and can be a best',[
 (30,50,180,'Original file','never changed','d-rec','dk'),(290,50,200,'Recording','can be put right','d-rec','dk'),(570,50,180,'Data series','power, HR, speed','d-rec','dk'),(830,50,200,'Extra data','lengths, heartbeats','d-rec','dk'),
 (30,190,180,'Session','what it was for','a-session','el'),(290,190,200,'Activity','what you did','you-did','dk'),(570,190,180,'Interval','eight kinds','o-int','dk'),(830,190,200,'Segment','a piece of road','o-course','el'),
 (30,330,180,'Detail','title, route, notes','d-rec','dk'),(345,330,145,'Equipment','what you used','o-equip','el'),(570,330,180,'Effort','worth looking at','you-did','dk'),(830,330,200,'Test','if it was one','a-test','el'),
 (30,470,180,'How it was','feel, company, food, heat','you-did','dk'),(345,470,145,'Photo','from the day','d-rec','dk'),(570,470,180,'Best','the most, for a time','d-num','el'),(830,470,200,'Result','what it showed','a-test','el')],[
 ('M210 77H282',(246,68,'read into')),('M490 77H562',(526,68,'has')),('M390 50V22H930V42',(660,15,'and may have')),
 ('M390 190V112',(400,152,'holds','start')),('M290 217H218',(254,208,'was for')),('M490 217H562',(526,208,'has')),('M750 217H822',(786,208,'can match')),
 ('M390 244V290H120V322',(200,282,'is described by')),('M418 244V322',(428,294,'used','start')),('M310 290V497H218',(264,488,'and')),('M310 440H418V462',(364,432,'and')),
 ('M660 244V322',(670,288,'can be','start')),('M750 357H822',(786,348,'can be')),('M660 384V462',(670,428,'can be','start')),('M930 384V462',(940,428,'gives','start'))])
p(KEY)
things('Activity')
h('Two copies, on purpose')
p('The <b>original</b> stays as it came. The <b>recording</b> is the one that gets put right. Every fix is written down with it, so you can see what was done, and go back.')
h('What an activity points to','GC keeps most of these as words that you type. In GC4 they’re links, so both ends know.')
tab(['','What that makes possible'],[
['<b>The session</b> it was for','Did it do its job?'],
['<b>The workout or course</b> it followed','Every time you rode this one, side by side'],
['<b>The equipment</b> you used','How far is left in that chain. And was it the other power meter?'],
['<b>The setup</b> you rode in','Was it faster?'],
['<b>The event</b>, if it was the day','What you planned, beside how it went'],
['<b>Where it came from</b>','The same ride from two places is one ride']])
h('More than one sport')
p('Each activity has one sport. A triathlon, or a brick, is several activities in a row that belong together: GC4 shows them as one, and each leg keeps its own sport, thresholds and metrics.')

ch('o-int',T,'Interval','A stretch of one activity. It’s how everything smaller than a whole ride is found, measured and compared.')
dia(394,'An activity has intervals. A step of a workout asks for one. An interval can be found on a segment, has metrics of its own and a mean-max curve, and can be an effort. Marked as a performance test, it gives a result, and that feeds a model. An exhaustion point feeds one too',[
 (30,50,180,'Activity','the whole thing','d-rec','el'),(290,50,200,'Interval','from here to there','o-int','dk'),(570,50,180,'Metric','of its own','d-num','el'),(830,50,200,'Mean-max curve','of its own','d-num','el'),
 (30,190,180,'Step','what a workout asked for','d-use','el'),(290,190,200,'Effort','it shows what you can do','you-did','dk'),(570,190,180,'Segment','a piece of road','o-course','el'),(830,190,200,'Exhaustion point','the moment you blew','o-int','dk'),
 (290,330,200,'Performance test','marked on the interval','o-int','dk'),(570,330,180,'Result','what it showed','a-test','el'),(830,330,200,'Model','is fitted to them','o-model','el')],[
 ('M210 77H282',(246,68,'has')),('M490 77H562',(526,68,'has')),('M440 50V22H930V42',(685,15,'has')),
 ('M210 217H250V94H282',(244,152,'asks for','end')),('M390 104V182',(400,148,'can be','start')),('M455 104V160H620V182',(540,152,'can be on')),('M475 104V128H900V182',(780,120,'can end in an')),('M930 244V322',(940,288,'feeds','start')),
 ('M390 244V322',(400,288,'can be','start')),('M490 357H562',(526,348,'gives')),('M750 357H822',(786,348,'feeds'))])
p(KEY)
h('Two marks that matter most','They’re how a ride reaches a <a href="#o-model">model</a> directly, and not by way of the mean-max curve.')
tab(['','A performance test','An exhaustion point'],[
['<b>What it is</b>','An <b>interval</b>, marked as a test','A <b>moment</b>, marked as the one where you had nothing left'],
['<b>What it says</b>','This was all I had, for this long','W′ was gone, here'],
['<b>Who marks it</b>','The plan, if it was a test. You. Or GC4 asks: <i>that looked like everything. Was it?</i>','You. Or GC4 asks: <i>did you blow, or did you stop?</i>'],
['<b>Where it goes</b>','To the <a href="#a-test">test</a> in the phase, if there was one, and its <a href="#a-test">result</a>','Nowhere else. It’s a fact about that ride'],
['<b>Which models use it</b>','Power duration, Banister, and improvement','Exhaustion: it fits CP, W′ and how fast W′ comes back. And it checks W′bal'],
['<b>Why it’s worth more than a best</b>','A best may only be the hardest you happened to go','It shows the end of what you had, and not only how hard you went']])
p('<b>The mark works both ways.</b> From the test in the plan you can get to the interval, and from the interval to the test. A test you never planned, such as a race with a friend up a hill, is marked in just the same way. Then it counts.')
p('If W′bal says you had 6 kJ left when you blew, one of them is wrong. It’s nearly always the CP or the W′, so GC4 offers to look again.')
h('What it carries')
tab(['','For example'],[
['<b>Where it starts and stops</b>','By time, and by distance'],
['<b>Its name and colour</b>','<i>Third time up</i>. Yours to change'],
['<b>Its kind</b>','One of the eight below, so GC4 knows who made it'],
['<b>Its own metrics</b>','Every metric an activity can have. They’re <a href="#d-num">facts</a>, and worked out the same way'],
['<b>What it was for</b>','The step of the <a href="#d-use">workout</a> that asked for it, if there was one'],
['<b>If it was a performance test</b>','Then a <a href="#a-test">result</a> comes out of it. See above'],
['<b>If you gave it everything</b>','Yes, no, or can’t tell. It decides if it says <i>you can</i>, or only <i>at least</i>'],
['<b>Notes</b>','A few words about this one, and not the whole ride']])
h('The eight kinds')
tab(['Kind','Who made it'],[
['<b>From the device</b>','You pressed Lap'],
['<b>Yours</b>','You marked it here'],
['<b>The whole thing</b>','GC4. It lets one activity be compared with another'],
['<b>Best power</b> and <b>best pace</b>','GC4 found them: the best five minutes, and so on'],
['<b>A sustained effort</b>','GC4 found it'],
['<b>A climb</b>','GC4 found it'],
['<b>A segment</b>','GC4 found a piece of road that you’ve saved']])
p('The ones it finds are worked out again when something changes. The ones you made are never touched. <b>An effort isn’t a ninth kind.</b> It is any of these that says something about what you can do.')
h('What was asked, and what you did')
p('A step in a workout is a <b>plan for an interval</b>, as a session is a plan for an activity. So they’re kept apart, and joined.')
tab(['The step','The interval','What GC4 says'],[
['12 minutes at 255 W','12:04 at 257 W','Done'],
['12 minutes at 255 W','9:10 at 254 W','Stopped early. It may ask why, once'],
['About 12 minutes up the hill, 250 to 260 W','13:30 at 252 W','Done. It was a longer hill'],
['Another one','Nothing','You did two of the three']])
p('Indoors the two line up by themselves. Outdoors GC4 has to go looking, and you can put it right.')
h('Setting them beside each other')
rules([
('In one ride:','the fifth against the first. Did you fade?'),
('On one road:','every time you’ve been up that hill.'),
('For one step:','the same 12 minutes, in February and in May.'),
('For one length of time:','your best five minutes, in each of ten years.')])
h('In GC today')
p('Nearly all of this is there: the eight kinds, a name, a colour, metrics for each, notes, the performance test mark, and exhaustion points. What’s missing is the step that asked for it, and whether you gave it everything.')

# ---- numbers
ch('d-num',T,'Metric','A number about one activity, worked out from its recording. Nobody types one.')
dia(254,'A recording gives metrics and a mean-max curve, which has bests, and goes into a model. An interval has metrics of its own. A formula makes a metric, and can use a detail',[
 (30,50,180,'Interval','a stretch of it','o-int','el'),(290,50,200,'Metric','over 370, and yours','d-num','dk'),(570,50,180,'Formula','one you wrote','d-num','dk'),(830,50,200,'Detail','RPE, notes, weight','d-rec','el'),
 (30,190,180,'Recording','all the way through','d-rec','el'),(290,190,200,'Mean-max curve','every length of time','d-num','dk'),(570,190,180,'Best','one point on it','d-num','dk'),(830,190,200,'Model','is fitted to it','o-model','el')],[
 ('M210 77H282',(246,68,'has its own')),('M210 205H250V94H282',(240,152,'gives','end')),('M210 226H282',(246,244,'gives')),('M570 77H498',(534,68,'makes')),('M830 77H758',(794,68,'feeds')),('M490 217H562',(526,208,'has')),('M390 190V156H930V182',(660,148,'goes into'))])
p(KEY)
p('A metric is about <b>one activity</b>, or one interval in it. What models make of many of them is about the athlete, and is in <a href="#o-model">Model</a>.')
h('Is a metric a fact?','Most are. Some lean on something else, and GC4 says so beside the number.')
tab(['','For example','What it leans on'],[
['<b>Counted</b>','Average power, work, climbing, best 20 minutes','Nothing but the recording'],
['<b>Counted, against your threshold</b>','Time in zone, BikeStress, TRIMP','The threshold you’d agreed for that day. If that was wrong, so is this'],
['<b>Weighted</b>','IsoPower, xPower','A rule about how hard power feels when it goes up and down. The same for everybody'],
['<b>Really an estimate</b>','VO2max from your best five minutes. W′bal','A model. It’s in the list of metrics in GC, and looks like all the others']])
h('Inside, along, or through','A metric belongs to an activity. To say something about a month, you need to know how it adds up.')
tab(['','What it does','For example'],[
['<b>Adds up</b>','Total for the period','Time, distance, work, load'],
['<b>Averages</b>','By how long each one lasted','Average power, cadence'],
['<b>Takes the most, or the least</b>','One activity speaks for all','Best five minutes. Lowest HR'],
['<b>Runs through it</b>','Starts before the period, and goes on after. It’s never added up','Fitness, weight, CP']])
p('Every metric says which it is. Every chart of a period has to know, or it will add up something that can’t be.')
h('In GC today')
p('All of it is there, and it’s the best part of GC: over 370 metrics, your own in a small language, and bests for every length of time.')
# ---- use again
ch('d-use',T,'Workout','What to do, written down, for an activity that hasn’t happened yet. Indoors it drives the trainer. Outdoors it tells you.')
dia(434,'A session uses a workout, which has steps, and each has a target and instructions. The indoor version controls the trainer and is ridden in Train. The outdoor version instructs the athlete, by a head unit or the phone. Both become an activity',[
 (30,50,180,'Session','has the job','a-session','el'),(290,50,200,'Workout','one way to do it','d-use','dk'),(570,50,180,'Step','how long, how often','d-use','dk'),(830,50,200,'Target','power, pace, HR, a feeling','d-use','dk'),
 (30,190,180,'Indoor version','every second','d-use','dk'),(290,190,200,'Outdoor version','in words, and ranges','d-use','dk'),(570,190,180,'Instruction','what, where, food','d-use','dk'),
 (30,330,180,'Trainer','and the ride, in Train','o-equip','el'),(290,330,200,'Athlete','head unit, phone, memory','o-athlete','el'),(570,330,180,'Activity','what you did','d-rec','el')],[
 ('M210 77H282',(246,68,'uses')),('M490 77H562',(526,68,'has')),('M750 77H822',(786,68,'has a')),('M660 104V182',(670,148,'can have','start')),
 ('M330 104V146H120V182',(225,138,'can have an')),('M390 104V182',(400,148,'can have an','start')),
 ('M120 244V322',(130,288,'controls','start')),('M390 244V322',(400,288,'tells','start')),('M490 357H562',(526,348,'does')),('M570 217H498',(534,208,'are in')),
 ('M120 384V410H660V392',(390,426,'ends as'))])
p(KEY)
things('Workout')
h('Indoors and outdoors','The same job, done in two different ways. They can’t be written the same way.')
tab(['','Indoors','Outdoors'],[
['<b>Who it’s written for</b>','The trainer','The athlete'],
['<b>Who’s in charge</b>','GC4 holds the power, or the hill','You do. It can only ask'],
['<b>How hard</b>','255 W','250 to 260 W. Or <i>hard, but you could do one more</i>'],
['<b>How long</b>','12 minutes, to the second','About 12 minutes. To the top, if it’s nearly there'],
['<b>In between</b>','5 minutes at 120 W','However long it takes to roll back down'],
['<b>What it needs</b>','A trainer, and a fan','A hill of 12 minutes, or a flat road without lights'],
['<b>What gets in the way</b>','A sensor drops out','Traffic, wind, rain, a friend'],
['<b>How it reaches you</b>','On the screen, as it happens','On your head unit, on the phone, or in your head'],
['<b>Was it done?</b>','Each step, beside what was asked','The efforts in it, whenever they came. <a href="#you-did">Did it do its job?</a>']])
h('One workout, written twice')
tab(['Indoors','Outdoors'],[
['15 minutes, rising from 110 to 180 W','Ride out easily to the bottom of the hill, 15 to 25 minutes'],
['3 × 12 minutes at 255 W, with 5 minutes at 120 W between','Three times up, about 12 minutes each. Hard and steady, 250 to 260 W. Roll back down'],
['10 minutes, falling to 100 W','Ride home easily. Eat something before you get there']])
p('GC4 can make one from the other. It says what gets lost: <i>outdoors the rests will be longer, so go at the top of the range.</i>')
h('Words are enough')
p('<i>Three hours, easy. Somewhere hilly. Eat every half hour.</i> That is a workout too, and it’s the one most people do most often. It has one step, a feeling for a target, and an instruction. It needs no file and no screen.')
h('Some only work one way')
tab(['','For example'],[
['<b>Indoors only</b>','30 seconds on and 15 off, for ten minutes. No road is long enough, or empty enough'],
['<b>Outdoors only</b>','Descending. Riding in a bunch. Anything over about three hours, unless you’re very keen'],
['<b>Either</b>','Long efforts near CP. An easy hour']])
p('So each workout says where it can be done, and a <a href="#the-week">day in your week</a> says where you’ll be. If it’s raining on Wednesday, GC4 offers the other version, and the job stays the same.')
h('Not only bikes')
p('A swim set is nearly all instructions. A run can be by pace, by HR or by feel. In the gym a step is a lift, with a weight, how many, and how many you should have left. They are all workouts, with steps, targets and words.')
h('What a workout knows about itself')
rules([
('What it’s for is worked out from its steps.','Aerobic, near CP, sprint, and so on, with your own numbers. You can overrule it.'),
('It isn’t the job.','The <a href="#a-session">session</a> has the job. The same workout can do several, and several can do the same one.'),
('Many are the same idea.','4 × 8 minutes and 5 × 8 minutes belong together. So there is always an easier one and a harder one.'),
('How hard is for you, today.','It isn’t kept with the workout. It’s worked out when you look.'),
('Yours and theirs are different.','A rating, and when you last rode it, are about you. They don’t go with it when you send it to somebody.')])
h('What the ride keeps','A ride lasts an hour or two, and then it’s an activity. Until then it’s the only record there is.')
p('It keeps the recording so far, the step you’re on, and everything you changed: skipped, paused, made easier. It’s saved as it goes, so a flat battery doesn’t lose it. When it ends, all of that goes to the activity. That is how GC4 knows that you did four of the five, and turned the last one down.')
h('In GC today')
p('GC’s workouts are written for the trainer: watts or a slope against time or distance, with words that come up on the screen. They can be saved in the usual kinds of file. There’s no version written for a person, no range, and no target by pace, HR or feel.')

# ---- course
ch('o-course',T,'Course','A road, with its hills. The same for everybody, whoever rides it.')
dia(254,'An event is on a course. A course has segments and a film. A plan for the day is made for it. A workout can follow it',[
 (30,50,180,'Event','the day','an-event','el'),(290,50,200,'Course','a road and its hills','o-course','dk'),(570,50,180,'Film','to ride along with','o-course','dk'),(830,50,200,'Workout','in Train','d-use','el'),
 (30,190,180,'Plan for the day','power for each part','the-day','el'),(290,190,200,'Segment','a piece of it','o-course','dk'),(570,190,180,'Interval','every time you rode it','o-int','el')],[
 ('M210 77H282',(246,68,'is on')),('M490 77H562',(526,68,'can have')),('M830 64H790V22H390V42',(590,15,'can follow')),('M120 104V182',(130,148,'has','start')),('M390 104V182',(400,148,'has','start')),('M490 217H562',(526,208,'found as')),('M210 217H250V94H282',(244,152,'is for','end'))])
p(KEY)
things('Course')
h('A workout and a course')
tab(['','A workout','A course'],[
['<b>What it is</b>','How hard, for how long','A road, and how steep it is'],
['<b>It goes by</b>','Time. Sometimes distance','Distance'],
['<b>What the trainer does</b>','Holds the power','Feels like the hill'],
['<b>Written in</b>','Shares of your CP, or watts','Gradient and height'],
['<b>Different for two people?</b>','Yes. It’s worked out from your own numbers','No. It’s the same road'],
['<b>Used by</b>','Sessions, and rides','Rides, events, pacing plans, segments']])
p('A <b>pacing plan</b> is where they meet: a course, ridden by you, in a setup, on a day. It can be turned into a workout, to practise on.')
h('In GC today')
p('A course is a kind of workout file, with slopes in place of watts. Segments are kept somewhere else, and events have neither.')

# ---- look
ch('d-look',T,'Chart','A question, and the picture that answers it.')
dia(534,'A view has perspectives, a perspective has tabs, and a tab holds a dashboard, a chart or an app. A dashboard has tiles. A chart is asked about a period, which a filter narrows. A chart draws curves, and each comes from a formula that uses metrics',[
 (30,50,180,'View','a place on the rail','d-look','dk'),(290,50,200,'Perspective','one way of looking','d-look','dk'),(570,50,180,'Tab','one page','d-look','dk'),(830,50,200,'Dashboard','a page of tiles','d-look','dk'),
 (30,190,180,'Filter','which activities count','d-look','dk'),(290,190,200,'Period, or activity','any dates, or one ride','d-look','dk'),(570,190,180,'Chart','a question','d-look','dk'),(830,190,200,'Tile','a small answer','d-look','dk'),
 (290,330,200,'Comparison','two or more','d-look','dk'),(570,330,180,'Curve','one thing drawn','d-look','dk'),(830,330,200,'Mark','a line, a band, a note','d-look','dk'),
 (570,470,180,'Formula','what it works out','d-num','el'),(830,470,200,'Metric','or load, or the recording','d-num','el')],[
 ('M210 77H282',(246,68,'has')),('M490 77H562',(526,68,'has')),('M750 77H822',(786,68,'can be')),('M660 104V182',(670,148,'can be','start')),('M930 104V182',(940,148,'has','start')),
 ('M210 217H282',(246,208,'narrows')),('M570 217H498',(534,208,'asks about')),('M830 217H758',(794,208,'can be')),
 ('M390 330V252',(400,294,'is between','start')),('M660 244V322',(670,288,'draws','start')),('M750 357H822',(786,348,'can have')),('M660 384V462',(670,428,'comes from','start')),('M750 497H822',(786,488,'uses'))])
p(KEY)
things('Chart')
h('A chart is a question',' It has four parts, and GC4 keeps them apart.')
tab(['','For example','Where it’s kept'],[
['<b>What</b>','Best power for each length of time','The chart'],
['<b>About what</b>','This season','<b>The view.</b> The chart only asks for whatever is picked'],
['<b>Which ones</b>','Only outdoors','The chart, the perspective, or the view. All three are added together'],
['<b>How it looks</b>','Log scale, zones shaded, in lanes','The chart. What you did to it just now isn’t, unless you keep it']])
p('That is why the same chart works for any season, and can be given to somebody else. Nothing about you is in it.')
h('Three sorts of dates')
tab(['','For example','What happens tomorrow'],[
['<b>Fixed</b>','1 November to 20 June','Nothing'],
['<b>Moving</b>','The last six weeks. This year so far','It moves with today'],
['<b>Passing</b>','What you’ve just dragged across','It’s forgotten, unless you keep it']])
p('A <a href="#the-season">season</a> and a <a href="#a-phase">phase</a> are periods too, with a job as well as dates. So anything that can look at a period can look at them.')
h('What makes up a page')
rules([
('The same chart can be in many places.','Each is a copy, with settings of its own. Change one, and the others stay as they were.'),
('A tile, a tab and a chart in an app are the same chart,','at different sizes.'),
('An app isn’t a chart.','It takes something in, such as a target or a test day, and can change things. A chart never changes anything.'),
('What you’ve picked is shared.','Press a ride on one chart, and every other chart on the page shows it.'),
('Charts in R and Python still work.','To GC4, they’re charts that draw themselves.')])

# ---- io
ch('d-io',T,'Data','Where it all comes from, where it’s kept, where it goes, and how GC4 behaves.')
dia(534,'Devices, services, a watched folder and the phone feed an import. The import makes activities and body measures, and keeps the original. Everything is kept in the athlete folder, which has a backup. Activities can be shared, and the plan goes to a calendar',[
 (30,50,180,'Head unit, watch','you plug it in','o-equip','el'),(290,50,200,'Phone','the companion','two','dk'),(570,50,180,'Body measure','weight, sleep','things','el'),(830,50,200,'Calendar','yours, somewhere else','d-io','dk'),
 (30,190,180,'Account','a service','d-io','dk'),(290,190,200,'Import','one batch','d-io','dk'),(570,190,180,'Activity','what you did','you-did','el'),(830,190,200,'Shared thing','a file, for anybody','d-io','dk'),
 (30,330,180,'Watched folder','new files turn up','d-io','dk'),(290,330,200,'Original file','never changed','d-rec','el'),(570,330,180,'Athlete folder','all of yours','d-io','dk'),(830,330,200,'Backup','a copy of it','d-io','dk'),
 (30,470,180,'Setting','how GC4 behaves','settings','dk'),(570,470,180,'The plan','sessions on days','the-plan','el')],[
 ('M210 77H245V205H282',None),('M210 217H282',(232,208,'')),('M210 357H245V229H282',(252,290,'bring','start')),('M390 104V182',(400,148,'sends','start')),
 ('M490 205H530V77H562',(522,148,'adds','end')),('M490 217H562',(526,236,'adds')),('M750 217H822',(786,208,'can go as')),('M390 244V322',(400,288,'keeps','start')),
 ('M490 357H562',(526,348,'is in')),('M660 244V322',(670,288,'is kept in','start')),('M750 357H822',(786,348,'copied to')),('M210 497H540V374H562',(370,488,'the ones for you are kept in')),
 ('M750 497H1054V77H1038',(900,488,'is shown in')),('M660 470V392',(670,436,'is kept in','start'))])
p(KEY)
things('Data')
h('What an import has to settle','Before something becomes an activity, there are four questions.')
tab(['','What GC4 does'],[
['<b>Have we got it already?</b>','The same ride often comes from a watch, a head unit and a service. It keeps one, and remembers the others'],
['<b>What was it for?</b>','It matches it with the session, and says so, with Undo'],
['<b>Is it all right?</b>','It runs the fixes you’ve chosen, and lists what it found'],
['<b>What is new?</b>','Weight, sleep, a best, a segment. Then the numbers are worked out']])
p('A batch that went wrong is kept too, with the reason, so it can be tried again.')
h('What goes out')
tab(['','What goes with it','What never does'],[
['<b>An activity</b>','The recording, and your title. Notes, if you say','How you felt. What GC4 made of it'],
['<b>A workout, a course, a saved plan</b>','Everything it needs, so that it works at the other end','Your numbers. Your rating'],
['<b>A chart, a dashboard, a metric</b>','Any metric of your own that it uses','Your data'],
['<b>All of it</b>, as a backup','Everything','Your passwords']])
h('Where it is')
rules([
('On your computer, in one folder for each athlete.','You can look in it, copy it, and take it with you.'),
('The folder is the truth.','Services and the phone have copies, and not the other way round.'),
('The phone keeps nothing for good.','It asks a question, or rides, and sends what it has when it can. Lose it, and you’ve lost nothing but the last ride you hadn’t sent.'),
('Settings are for you, or for this computer.','Your units and your coach go with you. Window sizes and sensors stay with the computer.'),
('Passwords are kept apart,','and never leave in a backup or a shared file.')])
h('Kept answers','Some of this is slow to work out, with ten years of rides. So the answers are kept, and each remembers what it rested on.')
tab(['When this changes','This is worked out again'],[
['<b>A recording</b>','Its metrics, intervals and bests. Then every estimate that used them, and load from that day on'],
['<b>A detail</b>','The metrics that use it, such as RPE'],
['<b>A threshold or a zone</b>','Every activity from that date, until the next one'],
['<b>Your weight, or HRV</b>','Activities that used it'],
['<b>A segment</b>','Which activities it is found in'],
['<b>A metric you wrote</b>','That one, for every activity'],
['<b>How GC4 works something out</b>','Everything, after an update. It says so, and does it while you carry on']])
rules([
('Nothing you said is ever in the store.','Delete it, and GC4 is slow for a while, and then right.'),
('A number that is out of date looks out of date.','The old one stays, a little faint, until the new one is ready.'),
('What GC4 told you is not in the store.','It goes with <a href="#coach-side">the coach</a>, and is never worked out again.')])
p('GC has two stores. One file has the metrics, details and intervals of every activity. Then each activity has a file of its bests and its time in each zone.')
h('When something was wrong','You tell GC4 that the 1,200 W sprint was a faulty meter.')
rules([('It thinks again about every number that rested on it.','P-max, then the zones, then load from that day on, then the forecasts. At once, and it shows you which ones moved.'),('The plan waits for you.','<i>Your zones are 3 W lower now. Three sessions next week would change. Shall I?</i> It’s a deal, and one side doesn’t change it alone.'),('What you’d already been told stays as it was,','with a note. It said that in good faith, and you may have acted on it.'),('Undo','puts all of it back.')])
h('Other programs')
p('GC can answer questions from other programs on the same computer, such as a spreadsheet: activities, bests, zones and measures. It can read them, and change nothing. That stays.')

# ---- athlete
def d_ath(): dia(674,'The athlete has likings, beliefs and cares, sports, and a state each day, seen against what is normal. Abilities have a range and a response. A threshold is the agreed number, divided into zones. The athlete owns equipment',[
 (30,50,180,'Liking','and belief','o-athlete','dk'),(290,50,200,'Athlete','basics, sports','o-athlete','dk'),(570,50,180,'Ability','CP, pace, lasting','range','dk'),(830,50,200,'Range','floor, usual, best','range','dk'),
 (30,190,180,'Care','a bad knee','o-athlete','dk'),(290,190,200,'State','tired, sore, keen','measures','dk'),(570,190,180,'Response','what it takes to move','range','dk'),(830,190,200,'Tolerance','how much you can take','range','dk'),
 (30,330,180,'Body measure','weight, HRV, sleep','measures','dk'),(290,330,200,'Normal','at rest, at work, habits','normal','wk'),(570,330,180,'Threshold','the number you train to','o-fit','dk'),(830,330,200,'Zone','a share of it','o-fit','dk'),
 (30,470,180,'Equipment','bikes, shoes, meters','o-equip','el'),(30,610,180,'Time','hours you really have','the-week','dk'),(290,610,200,'Your week','its shape','the-week','dk'),(570,610,180,'Day','kind, room, how firm','the-week','dk'),(830,610,200,'Kept time','holidays, family','the-week','dk'),(570,470,180,'Experience','longest, hottest','o-athlete','dk')],[
 ('M290 70H218',(254,61,'has')),('M290 90H250V217H218',(244,152,'has','end')),('M490 77H562',(526,68,'has')),('M750 77H822',(786,68,'has')),
 ('M390 104V182',(400,148,'has, each day','start')),('M660 104V182',(670,148,'moves by','start')),('M750 217H822',(786,208,'up to')),
 ('M390 244V322',(400,288,'is compared with','start')),('M210 357H282',(246,348,'gives')),
 ('M570 90H530V357H562',(524,290,'','end')),('M750 357H822',(786,348,'divides')),('M390 50V22H12V497H22',(200,15,'owns equipment, and has time')),('M12 497V637H22',None),('M210 637H282',(246,628,'spread over')),('M490 637H562',(526,628,'has')),('M830 637H758',(794,628,'takes')),
 ('M490 96H516V497H562',(510,440,'has','end'))])
def d_event(): dia(394,'An aim can have an event. An event has parts and joy, and asks for demands. Levels of success, steps, a plan for the day, and a result belong to it',[
 (30,50,180,'Aim','what you’re after','aims','dk'),(290,50,200,'Event','a day and a place','an-event','dk'),(570,50,180,'Part','a leg, or a day','an-event','dk'),(830,50,200,'Course','a road and its hills','o-course','el'),
 (30,190,180,'Step','a small goal on the way','aims','dk'),(290,190,200,'Demand','one of ten kinds','an-event','dk'),(570,190,180,'Plan for the day','pace, food, kit','the-day','dk'),(830,190,200,'Joy','the reason to go','an-event','dk'),
 (30,330,180,'Ability','what you have','range','el'),(290,330,200,'Event result','each demand, and the joy','a-test','dk'),(570,330,180,'Level of success','agreed before','aims','dk')],[
 ('M210 77H282',(246,68,'can have')),('M490 77H562',(526,68,'has')),('M750 77H822',(786,68,'is on')),('M120 104V182',(130,148,'is reached by','start')),
 ('M390 104V182',(400,148,'asks for','start')),('M480 104V146H660V182',(570,138,'has')),('M420 50V22H1054V217H1038',(790,15,'gives')),
 ('M290 217H250V357H218',(244,290,'is met by','end')),('M390 244V322',(400,288,'ends as part of','start')),('M490 357H562',(526,348,'reaches'))])
def d_plan(): dia(394,'A plan follows an approach and has a season, made of phases, made of cycles, made of weeks, made of sessions. A phase has a mix and tests. A session uses a way, and a workout',[
 (30,50,180,'Approach','how you like to train','the-mix','dk'),(290,50,200,'Plan','the whole deal','the-plan','dk'),(570,50,180,'Rule','must, should, nice','whole','dk'),(830,50,200,'Change','what, and why','the-plan','dk'),
 (30,190,180,'Mix','low, middle, high','the-mix','dk'),(290,190,200,'Season','start to time off','the-season','dk'),(570,190,180,'Phase','purpose, start, end','a-phase','dk'),(830,190,200,'Test','did it work?','a-test','dk'),
 (30,330,180,'Way','what one step up is','a-session','dk'),(290,330,200,'Session','a job, on a day','a-session','dk'),(570,330,180,'Planned week','yours, filled in','the-week','dk'),(830,330,200,'Cycle','three on, one easy','a-round','dk')],[
 ('M290 77H218',(254,68,'follows')),('M490 77H562',(526,68,'obeys')),('M420 50V22H930V42',(730,15,'remembers')),('M120 104V182',(130,148,'says the','start')),
 ('M390 104V182',(400,148,'has','start')),('M490 217H562',(526,208,'has')),('M750 217H822',(786,208,'judged by')),
 ('M660 244V290H930V322',(790,282,'is made of')),('M830 357H758',(794,348,'has')),('M570 357H498',(534,348,'has')),('M290 357H218',(254,348,'uses a')),
 ('M620 244V272H120V252',(370,264,'has one'))])
def d_coach(): dia(394,'The coach sees signs and patterns, and makes an assessment, a forecast and reasons. Those lead to a question or advice in a check-in. What came of the advice goes into its record. Know-how, its way of coaching and its say-so guide all of it',[
 (30,50,180,'Sign','not as usual','noticed','dk'),(290,50,200,'Assessment','working? done? all right?','coach-side','dk'),(570,50,180,'Advice','what it suggests','coach-side','dk'),(830,50,200,'Record','how often it was right','coach-side','dk'),
 (30,190,180,'Pattern','what you tend to do','noticed','dk'),(290,190,200,'Reason','why it went that way','up','dk'),(570,190,180,'Check-in','one conversation','rhythm','dk'),(830,190,200,'Forecast','from, to, by when','an-event','wk'),
 (30,330,180,'Know-how','what is known','sci','dk'),(290,330,200,'Question','what it doesn’t know','coach-side','dk'),(570,330,180,'Way of coaching','tell or ask, push or wait','ways-to-coach','dk'),(830,330,200,'Say-so','what it may do alone','coach-side','dk')],[
 ('M210 77H282',(246,68,'leads to')),('M490 77H562',(526,68,'leads to')),('M750 77H822',(786,68,'is kept in')),
 ('M210 217H250V92H282',(244,156,'leads to','end')),('M390 190V112',(400,152,'explains','start')),('M660 104V182',(670,148,'is given in','start')),('M930 190V112',(940,152,'is kept in','start')),
 ('M490 357H530V230H562',(524,290,'is asked in','end')),('M660 330V252',(670,294,'sets the tone','start')),('M120 330V290H390V252',(250,282,'suggests')),('M830 357H790V130H720V112',(798,290,'limits','start'))])
ch('o-athlete',T,'Athlete','The person, the body, what they can do, and what their life allows.'); d_ath(); p(KEY); things('Athlete')
h('Also theirs','These belong to the athlete too. They’re big enough to have a page of their own.')
p('<a href="#an-event">Events</a>, <a href="#the-plan">plans</a>, <a href="#d-rec">activities</a>, <a href="#o-equip">equipment</a> and <a href="#d-io">accounts</a>. What GC4 has worked out about them is with the <a href="#coach-side">coach</a>.')
h('Ability, threshold, estimate','Three that are easily muddled.')
p('An <b>ability</b> is what you can do, with its whole history. An <b>estimate</b> is a model’s parameter, fitted to your rides. A <b>threshold</b> is the one you’ve agreed to train to. <a href="#o-model">Model</a> has an example of each.')
h('In GC today')
p('GC has the basics, body measures, thresholds and zones, each with dates and for each sport. The rest is new, or is a word that you type. <b>Nearly everything that is missing from GC is on this page or with the coach.</b>')
def d_eq(): dia(394,'A bike has parts, a power meter and other sensors. A setup uses a bike. A head unit reads the sensors and makes the recording. In Train, a connection joins them to the computer',[
 (30,50,180,'Setup','position, wheels, clothes','o-equip','dk'),(290,50,200,'Bike','or shoes','o-equip','dk'),(570,50,180,'Part','tyres, chain, cleats','o-equip','dk'),(830,50,200,'Job done','zeroed, waxed, charged','o-equip','dk'),
 (30,190,180,'Trainer','measures, and holds','o-equip','dk'),(290,190,200,'Power meter','on a bike','o-equip','dk'),(570,190,180,'Other sensor','speed, core temperature','o-equip','dk'),(830,190,200,'HR strap','on you','o-equip','dk'),
 (30,330,180,'Connection','to this computer','o-equip','dk'),(290,330,200,'Ride','in Train','d-use','el'),(570,330,180,'Head unit, watch','outdoors','o-equip','dk'),(830,330,200,'Activity','says what was used','d-rec','el')],[
 ('M210 77H282',(246,68,'uses')),('M490 77H562',(526,68,'has')),('M750 77H822',(786,68,'needs')),
 ('M390 104V182',(400,148,'has','start')),('M450 104V142H660V182',(560,134,'can have')),
 ('M120 244V322',(112,288,'joins by','end')),('M350 244V284H170V322',(270,276,'joins by')),('M210 357H282',(246,348,'feeds')),
 ('M430 244V290H630V322',(530,282,'is read by')),('M660 244V322',None),('M930 244V284H700V322',(815,276,'is read by')),('M750 357H822',(786,348,'records'))])
ch('o-equip',T,'Equipment','Everything you ride, wear, measure with and record on. Each activity says what was used.'); d_eq(); p(KEY); things('Equipment')
h('Why it’s more than a list of bikes')
tab(['If GC4 knows','It can say'],[
['<b>Which power meter</b>','<i>You’re 8 W down since Tuesday, and Tuesday is when you changed bikes.</i> A new meter can look like new legs, or tired ones'],
['<b>How far something has gone</b>','<i>That chain has done 3,000 km. You usually change them about now</i>'],
['<b>Which bike for the event</b>','<i>You’ve ridden the race bike twice since August.</i> Six weeks out is the time to hear that'],
['<b>Which shoes</b>','<i>You’ve changed your shoes, and your shin started a week later</i>'],
['<b>What the trainer can do</b>','<i>Yours stops at 12%, so the last climb will feel easier than it is</i>'],
['<b>What you’ve got</b>','It doesn’t ask for HRV if nothing you own can measure it']])
h('Two meters rarely agree','And each can be steady all the same. So a power number is only fairly compared with others from the same meter.')
rules([
('Every recording says which meter it came from.','Most files carry its number already, so you’re asked once, the first time one turns up.'),
('GC4 can work out the difference.','Ride with both, such as the trainer and the pedals, and it keeps how far apart they are.'),
('It never corrects a recording on its own.','It tells you, and offers the fix.'),
('An ability knows too.','A CP from one meter and a CP from another are on the same line, and marked.')])
h('Who fills it in')
p('Nobody should have to type in a list. The first time GC4 sees a new meter, strap or bike, in a file or in Train, it adds it and asks what you call it. Strava and some others send the name of the bike or the shoes. After that, it picks the usual ones for that kind of ride, and you put it right if it’s wrong.')
h('Yours, or this computer’s?')
p('The strap is <b>yours</b>. How it’s joined to this computer is a <b>connection</b>, and that stays with the computer. So the same strap can be joined to the phone as well, and it’s still one strap. Two athletes can share a trainer.')
h('When something’s due')
p('You say how far a chain lasts, or GC4 goes by how far you let the last one go. Then there’s one line on the bike’s page, and one on Home when it’s close: <i>your chain’s due in 300 km</i>. That’s all. There’s no service book and no list of costs. Other apps do that well.')
h('Retired, and not deleted')
p('Sell the bike, and it leaves the lists you choose from. The rides you did on it still say so.')
h('In GC today','It’s in six places, and none of them knows about the others.')
tab(['Where','What is there'],[
['<b>A detail called Equipment</b>','A word that you type on an activity. Nothing adds up how far it has gone'],
['<b>Device Info</b>','What the file said about the head unit and sensors, as text'],
['<b>Train’s devices</b>','Trainers and sensors, each with a name, how it connects, and a wheel size'],
['<b>The athlete’s settings</b>','One crank length and one wheel size, however many bikes you have'],
['<b>The simulated bike</b>','Weight, wheels, rolling and air resistance, for riding hills in Train. Only one'],
['<b>Aerolab</b>','A CdA and a Crr that you type in each time']])
h('Still to settle')
rules([
('Sensors are still in two places.','What you own is on <a href="#kit">one page</a> in You. Connecting a trainer is in Settings.')])
put('an-event','Event','Event',None,lambda:(d_event(),p(KEY)))
put('the-plan','Plan','Plan','The deal. Everything you’ve agreed: what for, how you’ll go about it, and when.',lambda:(d_plan(),p(KEY)))
_c=[x for x in CH if x['id']=='the-plan'][0]; import lib; _w=lib.cur; lib.cur=_c
h('A saved plan is not the plan')
p('<a href="#the-plan">The plan</a> is the deal you have now. A saved plan is sessions to start from. When you use one, it’s copied in and fitted round your week, and from then on it’s yours. Changing the saved one later changes nothing that you agreed.')
lib.cur=_w
put('coach-side','Coach','Coach','What GC4 knows, sees and says. You’re the head coach, and it advises you.',lambda:(d_coach(),p(KEY)))

ch('o-model',T,'Model','Some sums, and what they assume. You give it facts about an athlete, and it gives back estimates.')
dia(394,'An activity gives a mean-max curve. A model is fitted to it, and the fit gives the parameters, which are the estimates. An estimate is a point in an ability. You agree a threshold from it. The fit also gives predictions, which feed forecasts',[
 (30,50,180,'Activity','the recording','d-rec','el'),(290,50,200,'Mean-max curve','or tests, or load. Facts','d-num','el'),(570,50,180,'Fit','one athlete, one day','o-model','dk'),(830,50,200,'Model','the sums, and assumptions','o-model','dk'),
 (290,190,200,'Estimate','CP, W′, P-max, VO2max','o-model','wk'),(570,190,180,'Parameter','fitted, or fixed','o-model','dk'),(830,190,200,'Prediction','something not seen yet','o-model','wk'),
 (30,330,180,'Threshold','the one you agreed','o-athlete','el'),(290,330,200,'Ability','its whole history','range','el'),(830,330,200,'Forecast','by a day','coach-side','el'),(30,190,180,'Athlete','the person','o-athlete','el')],[
 ('M210 77H282',(246,68,'gives')),('M490 77H562',(526,68,'goes into')),('M830 77H758',(794,68,'is used in')),('M660 104V182',(650,148,'gives the','end')),
 ('M570 217H498',(534,208,'is an')),('M290 217H218',(254,208,'is about')),('M710 104V146H930V182',(820,138,'gives a')),
 ('M390 244V322',(400,288,'is a point in','start')),('M290 357H218',(254,348,'suggests')),('M930 244V322',(940,288,'feeds','start'))])
p(KEY)
h('From a ride to a CP')
txt('<ol class="x-steps">'+''.join(f'<li><b>{a}</b><span>{b}</span></li>' for a,b in [
('Facts','Out of each activity come its metrics and its mean-max curve: the most you held, for every length of time. Put six weeks of them together, and you have one curve for the athlete.'),
('A model','The CP model says that curve has a shape, and that a few numbers decide it. Those are its <b>parameters</b>: CP, W′ and, in some, P-max.'),
('A fit','Find the values that bring the model closest to your curve.'),
('Estimates','Those values are the estimates. They stand for something in your body that no ride can show directly. Some others, such as VO2max, are worked out from the fitted curve.'),
('An ability','The estimate goes into the history of that ability, with its date and its doubt.'),
('A threshold','GC4 offers it to you. If you say yes, it’s the number you train to.')])+'</ol>')
p('So <b>an estimate is a model’s parameter, fitted to one athlete</b>. Use another model on the same facts, and you get another CP. Neither is wrong. That is why an estimate always says which model it came from.')
things('Model')
h('Where they come from','Most are somebody else’s work, published and argued over. Some are GC’s own.')
tab(['','Whose','Published?'],[
['<b>CP and W′</b>','Hugues Monod and Jean Scherrer [[monod]]. The one with P-max is Hugh Morton’s [[morton]]','Yes, and studied for 60 years'],
['<b>Extended</b>','GC’s own','On our website. As far as we know, it hasn’t been through a journal'],
['<b>W′bal</b>','Philip Skiba and others: the integral form [[skiba12]], and a later one [[skiba15]]','Yes'],
['<b>Fitness and fatigue</b>','Eric Banister and others [[banister]]. GC follows a later explanation of it [[clarke]]','Yes'],
['<b>Load</b>','TSS is Andrew Coggan’s [[allen]], BikeScore is Skiba’s [[skibabs]], and RPE times minutes is Carl Foster’s [[foster]]. Hills, in the one for running, come from Alberto Minetti [[minetti]]','Mixed. Some are in a book or a paper of their own'],
['<b>VDOT</b>','Jack Daniels [[daniels]]','In his book'],
['<b>Aerolab</b>','Robert Chung’s virtual elevation [[chung]]. It rests on a model that was checked on the road [[martin]]','The model, yes. The method is his own slides']])
h('Fitted, or fixed?')
tab(['','What it is','For example'],[
['<b>Fitted</b>','It comes out of your own facts, so it says something about <b>you</b>','CP and W′. How much fitness you get for a day’s load'],
['<b>Fixed</b>','Somebody chose it, so it says something about <b>the model</b>','42 days and 7 days, in Fitness and Fatigue']])
p('The blue line has only fixed ones. Two people who did the same training get the same line, whatever it did for them. The Banister model fits some of its own, so it can tell them apart.')
h('What GC has, and what GC4 needs')
p('GC has a good many models already. Twelve of the fifteen kinds above are there today. (Three more are in the code and nobody can use them: Ward-Smith and Veloclinic are switched off, and the motor unit model is left out when GC is built.) They’re scattered, though: some are in a chart, some are called metrics, some are called fixes, and some are in Train.')
p('Three are missing, and the <a href="#rhythm">conversations</a> lean on all three: <b>lasting</b>, <b>improvement</b> and <b>normal</b>. Without them, GC4 can say what you can do today, fresh. It can’t say what you’ll have left on the last climb, what you’ll be like in June, or if this morning is odd.')
h('Most of them have nothing of yours in them')
p('Only four kinds fit anything to you: power duration, exhaustion, Banister, and Aerolab with your help. One you write yourself can too. The rest are the same for everybody, apart from the threshold or the weight you give them. That’s no reason not to use them. It is a reason not to say <i>your fitness</i> when it means <i>your load, averaged</i>.')
h('What an estimate has to say')
rules([
('How sure it is.','CP 263 W, give or take 6.'),
('Which model, and what it was fitted to.','Press it, and there are the efforts.'),
('When you last showed it.','If nobody’s asked your legs for two months, the estimate gets less sure. It doesn’t go down.'),
('When it doesn’t fit.','If there’s no hard effort between 3 and 20 minutes, a CP model has nothing to go on. It says so, and doesn’t give a number.'),
('It never overrules a fact.','If you held 280 W for 20 minutes, then you can. If the model says you can’t, the model is wrong.')])
h('Six numbers that could all be called your CP','On one day, they can all be different, and all be right. The model never lets one stand in for another.')
tab(['','What it is','For example'],[
['<b>A best</b>, which is a fact','What you did','284 W for 20 minutes, on 3 April'],
['<b>An estimate</b>','A model’s parameter, fitted to your bests or a test','263 W, give or take 6'],
['<b>A threshold</b>','What you’ve agreed to train to','255 W, since 1 February'],
['<b>An ability</b>','What you can do, over the years','255 now. Usually 245 to 268. Best 284'],
['<b>A forecast</b>','What we think it will be','268 to 276 W by 20 June'],
['<b>A target</b>','What you’d like, or what the event asks','275 W']])
p('Your zones, your workouts and your metrics all hang from the <b>threshold</b>, so it moves only when you say. The estimate can go up and down in the meantime.')
h('In GC today')
p('GC has had all of these for years. What it lacks is the doubt, and a clear line between what it counted and what it estimated.','Estimates are made once a week from the bests of the six weeks before it, by each model in turn. They don’t say how sure they are. They go down when you have an easy six weeks, which is often only <i>nobody asked</i>.')

ch('o-fit',T,'Fitness and load','Load is a fact, more or less. Fitness, Fatigue and Form are what a model makes of it.')
dia(114,'A metric of each activity is chosen as the load. A model turns it into fitness and form',[
 (30,50,180,'Metric','one you choose','d-num','el'),(290,50,200,'Load','day by day','o-fit','dk'),(570,50,180,'Model','42 days, and 7','o-model','el'),(830,50,200,'Fitness, Fatigue, Form','lines through time','o-fit','wk')],[
 ('M210 77H282',(246,68,'is the')),('M490 77H562',(526,68,'goes into')),('M750 77H822',(786,68,'gives'))])
p(KEY)
h('Load is counted four times')
tab(['','What it’s made of'],[
['<b>Done</b>','What you did'],
['<b>Planned</b>','Everything in the plan, whether you did it or not'],
['<b>Expected</b>','What you did up to today, and the plan from tomorrow'],
['<b>From the phase</b>','The amounts agreed for each week, before there are any sessions in it. In GC there’s no screen to put them in yet']])
p('GC works out all four, each for one sport or all of them, and for whichever metric you choose. <a href="#load-is">What load is good for</a> says how GC4 uses them.')
h('In GC today')
p('All of this is there. You choose the metric, and the two numbers of days.')
#LOOP
for c in CH:
    if c['id'] in NAME and c['part']==T: c['title']=NAME[c['id']]; c['sect']=next(k for k,v in SECT.items() if c['id'] in v)
