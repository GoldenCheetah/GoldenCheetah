from lib import *; import lib
from collections import Counter
from uc_data import TO,CV
from fit_data import D
from c_uc import TI
W='The whole app'
FN={'F':'Fits','C':'Needs changing','N':'No home'}; SN={'do':'Do something','ask':'Ask something','talk':'Talk it through'}
ck=lambda f:f'<span class="x-v v-{dict(F="stays",C="changes",N="new")[f]}">{FN[f]}</span>'
fc=Counter(d['f'] for d in D.values()); ids=[t[0] for _,l in TO for t in l]; n=len(ids)
LK=lambda i:f'<a href="#{i}">{TI[i]["t"]}</a>'
def cnt(s): return Counter(d['f'] for d in D.values() if d['s']==s)
from done_data import DONE,NEED
VO=[('You','v-you'),('Home','v-home'),('Plan','v-plan'),('Train','v-train'),('Activities','activities'),('Trends','trends'),('Aero','v-aero'),('Library','v-library'),('Settings','settings'),('Phone','phone')]
ch('fit',W,'Where each use case is answered',f'All {n} of them, and the page that does it. When this was first counted, {fc["F"]} had one that worked.')
tab(['','At first','Now'],[[ck('F'),f'{fc["F"]}',f'<b>{n}</b>'],[ck('C'),f'{fc["C"]}','0'],[ck('N'),f'{fc["N"]}','0']],'x-num3')
p('<b>Now</b> means that it has been designed, and most of it can be tried in <a href="#prototype">the prototype</a>. It doesn’t mean that somebody has tested it, or that the sums behind it are settled.')
h('What has to be worked out first','The page is drawn. The answer on it isn’t known yet.')
tab(['What','Where','What it needs'],[[f'<b>{a}</b>',b,c_] for a,b,c_ in NEED])
h('View by view')
for v,l in VO:
    us=[u for u in ids if D[u]['B']==v]
    if us: h(f'<a href="#{l}">{v}</a>',f'{len(us)} use cases'); tab(['You want to','Where','How'],[[LK(u),f'<a href="#{DONE[u][0] if u in DONE else D[u]["sc"]}">@@{DONE[u][0] if u in DONE else D[u]["sc"]}@@</a>',(DONE[u][1] if u in DONE else 'As drawn')] for u in us],'x-fit3')
# ---------- shapes
vt={X:{} for X in 'ABC'}
tot={X:sum(len({D[u][X] for u in l.split() if D[u][X]!='Phone'}) for _,_,l in CV) for X in 'ABC'}
cv={X:Counter(d[X] for d in D.values()) for X in 'ABC'}
ch('shapes',W,'Why it’s this shape','Three were compared: what goes on the rail, and where the coach is. B is the one, and it’s the <a href="#prototype">prototype</a> now.')
S=[('A','Add a coach','The seven we have, and one more',[('Home','Today'),('Coach','Every conversation, in one place'),('Plan','Calendar, load, event'),('Train','The ride, and the editor'),('Activities','One ride'),('Trends','A stretch of time, and your abilities'),('Aero','Aerolab, and pacing'),('Library','Workouts, courses, charts')],'You, your week and your equipment stay behind your initials, with the settings'),
('B','Add You, and a coach beside you','The seven we have, and you at the top',[('Home','Today, and where the coach starts'),('You','What you can do, what works, your week, your equipment'),('Plan','Calendar, phases, and the event with its plan for the day'),('Train','Find a workout, write it, ride it or take it outside'),('Activities','One ride'),('Trends','A stretch of time'),('Aero','Aerolab, and pacing'),('Library','Courses, charts, saved plans')],'The coach sits beside you in any of them'),
('C','Five, and no more','As few as it can be',[('Home','Today, and where the coach starts'),('You','What you can do, what works, your week, your equipment'),('Plan','Calendar, phases, events and courses'),('Train','Find a workout, write it, ride it or take it outside'),('Training','A ride, a week or a year, in the same place')],'The coach sits beside you. The Library opens where you need it')]
o='<div class="x-t"><div class="x-sh">'
for X,nm,sub,vs,foot in S:
    o+=f'<section class="{"pk" if X=="B" else ""}"><h3>{X}. {nm}{" <small>The one we picked</small>" if X=="B" else ""}</h3><p>{sub}</p><ol>'+''.join(f'<li class="{"nw" if v in("Coach","You","Training") else ""}"><b>{v}</b><span>{d}</span><i>{cv[X][v]}</i></li>' for v,d in vs)+f'</ol><p class="ft">{foot}</p></section>'
raw(o+'</div></div>')
p('The number is how many of the use cases each one would hold. Settings and the phone have the rest.')
h('How they do')
def cov(X): return [len({D[u][X] for u in l.split() if D[u][X]!='Phone'}) for _,_,l in CV]
a,b,c=cov('A'),cov('B'),cov('C')
tab(['','A','B','C'],[['<b>Views on the rail</b>','8','7, and you at the top','5'],
['<b>Views that a conversation touches</b>, all twelve added up',str(sum(a)),f'<b>{sum(b)}</b>',f'<b>{sum(c)}</b>'],
['<a href="#meet">Getting to know you</a>',str(a[0]),str(b[0]),str(c[0])],['<a href="#road">How shall we go about it?</a>',str(a[3]),str(b[3]),str(c[3])],['<a href="#daily">How are you today?</a>',str(a[4]),str(b[4]),str(c[4])],['<a href="#up">What’s up?</a>',str(a[9]),str(b[9]),str(c[9])],
['<b>Each view is about one or two things in the model</b>','No. You are in three places','Yes','Nearly. <i>Training</i> has to be two things'],
['<b>What GC’s users have to learn again</b>','Least. The four they know all stay','A little more. The four they know stay, and their zones move','Most. Activities and Trends become one']],'x-num3')
p('Fewer is better for the second row: each extra one is somewhere else you have to go to finish the same conversation. It’s a count of where I’ve put things, and not a test with people.')
h('Why B')
p(f'<b>It does nearly as well as five views, and asks much less of people.</b> C does better than B in only one conversation of the twelve, and to get that you’d have to merge Activities and Trends, which GC’s users know best.','A keeps everything where it is, and that’s the trouble. You are spread over three places, and a coach who lives in a view of their own is a coach you have to go and visit.')
tab(['On the rail','Objects in the model','The question it answers'],[
['<b>Home</b>','Coach','What now?'],['<b>You</b>','Athlete, model, equipment','What can I do, and what do I do well on?'],['<b>Plan</b>','Event, plan','Where am I going, and how?'],['<b>Train</b>','Workout','What am I doing today?'],['<b>Activities</b>','Activity','How did that go?'],['<b>Trends</b>','Activity, over time, in charts','How has it been going?'],['<b>Aero</b>','Model, course, equipment','How do I go faster for the same power?'],['<b>Library</b>','Course, chart','Where can I find one?']])
p('<b>Data</b> has no view of its own. Nobody goes to look at it: it’s in Settings, and on the <b>+</b>.')
p('<b>You</b> is the initials in a circle at the top, and not another icon. So there are seven views on the rail, as there were, and the athlete above them. <b>Aero stays</b>: I’d taken it off because so few use cases need it, and that was counting and not judging. Aerolab and Pacing belong together, and there’s a lot in them.')
h('The coach isn’t a view','It’s somebody beside you. So it needs somewhere to start, and a chair in every room.')
import html as H
def win(x,on,body,lab,w=330):
    V=['You','Home','Plan','Train','Activities','Trends','Aero','Library']
    o=f'<g transform="translate({x},0)"><rect x="0" y="0" width="{w}" height="236" rx="12" class="b"/><path d="M66 0V236" class="r ln"/>'
    for k,v in enumerate(V):
        if v==on: o+=f'<rect x="6" y="{8+k*28}" width="54" height="22" rx="6" class="b dk"/>'
        o+=f'<text x="33" y="{23+k*28}" class="w{" dk" if v==on else ""}">{v}</text>'
    return o+body+f'</g><text x="{x}" y="266" class="h">{lab[0]}</text><text x="{x}" y="288" class="l">{lab[1]}</text><text x="{x}" y="306" class="l">{lab[2]}</text>'
ln=lambda x,y,w,c='g':f'<rect x="{x}" y="{y}" width="{w}" height="8" rx="4" class="{c}"/>'
b1='<text x="86" y="40" class="q">Ride easy today.</text>'+ln(86,56,190)+ln(86,70,150)+'<rect x="86" y="96" width="92" height="26" rx="8" class="b dk"/><text x="132" y="113" class="w dk">Fine</text><rect x="186" y="96" width="112" height="26" rx="8" class="b"/><text x="242" y="113" class="w">Not today</text>'+''.join(f'<rect x="{86+k*78}" y="150" width="68" height="64" rx="8" class="p"/>' for k in range(3))
cal=lambda w:''.join(f'<rect x="{172+c*(w/5):.0f}" y="{20+r_*50}" width="{w/5-6:.0f}" height="42" rx="5" class="p"/>'+(f'<rect x="{178+c*(w/5):.0f}" y="{38+r_*50}" width="{w/5-18:.0f}" height="{8+((c*3+r_*5)%4)*4}" rx="2" class="g"/>' if (c+r_)%3 else '') for r_ in range(4) for c in range(5))
b2=cal(146)+'<path d="M162 0V236" class="r ln"/><text x="76" y="30" class="q s1">Your coach</text>'+ln(76,44,76)+ln(76,58,66)+ln(76,72,72)+ln(76,98,76)+ln(76,112,50)+'<rect x="76" y="146" width="76" height="24" rx="7" class="b dk"/><text x="114" y="162" class="w dk">Do that</text><rect x="76" y="176" width="76" height="24" rx="7" class="b"/><text x="114" y="192" class="w">Why?</text>'
b3='<path d="M162 0V236M66 196H162" class="r ln"/>'+''.join(ln(76,24+k*20,(70,56,74,60,66,50,70,58)[k]) for k in range(8))+'<text x="76" y="221" class="w st">Coach</text><text x="152" y="221" class="w en">Talk</text><path d="M176 170L196 130L210 148L230 90L248 120L268 72L286 108L302 84L320 100" class="r lp"/><path d="M176 196H320" class="r ln"/>'
raw('<div class="x-t"><div class="x-on x-coach"><svg viewBox="0 0 1060 320" role="img" aria-label="Three windows. On Home, the coach leads. In Plan, the coach takes the place of the list while the calendar changes. In Activities it is one line at the foot of the list">'+win(0,'Home',b1,('It leads','On Home. One thing to do today, and','anything that’s waiting to be talked about.'))+win(365,'Plan',b2,('It sits beside you','Where the list was, while you talk. Nothing you’re','looking at moves, except what you agree to.'))+win(730,'Activities',b3,('It keeps quiet','One line at the foot of the list, always in the','same place. You can shut it up altogether.'))+'</svg></div></div>')
rules([
('A conversation happens where its subject is.','You talk about the plan with the plan in front of you. Agree, and you see it move.'),
('You can start one, or it can.','It’s at the foot of the list, in the same place in every view that has one. <a href="#coach-talk">What you can talk about</a>.'),
('Close it, and it waits.','Home says what’s unfinished.'),
('You never have to.','Everything it does can be done by hand, in the same view. People who want GC as it was can shut the panel, and it stays shut.'),
('What was said is on Home,','with what came of it.')])
h('What moved')
tab(['','From','To'],[
['<b>Your zones, weight, week and equipment</b>','Behind your initials, with the settings','You'],
['<b>What you can do</b>, in plain words','Nowhere','You. <a href="#critical-power">Critical Power</a> stays in Trends and Activities, for looking into it'],
['<b>What the day asks for</b>, in full','Home','The event. <a href="#ready">Am I ready?</a> keeps the short answer'],
['<b>Finding something to ride today</b>','Library','Train. The Library keeps the whole collection']])
p('<b>Load stays as it is.</b> Move the target, and the weeks fill themselves. What’s new is that the coach works it too: it can move the target or the weeks for you, and it says what yours cost when you do.')
h('What could be wrong with it')
rules([
('You and Trends may overlap.','Your CP over three years is about you, and it’s a trend. My rule: <i>You</i> is about the athlete, whatever the dates. <i>Trends</i> is about the dates you pick.'),
('The coach hides the list.','They take turns in the same place. So you can’t pick another activity in the middle of a conversation, but no chart has to shrink to make room.'),
('<i>You</i> could fill up.','It has the most use cases of anything new. It needs a clear first page.'),
('It isn’t tested.','It’s all drawn now, and you can <a href="#prototype">click round it</a>. That shows it holds together. It doesn’t show that other people can find their way.')])
ch('prototype','Start here','The prototype','GC4, working enough to click round. This is the design: if a picture or a page here disagrees with it, the prototype is right. The athlete is made up.')
board('ShapeB','The coach is at the foot of the list on the left, in Plan, Activities, Trends and You. On Home it has the page to itself.','GC4, the prototype')
h('Things to try')
tab(['','Where','What to watch'],[
['<b>Find your way back</b>','Plan, <i>The plan</i>. Press <i>Change it</i>, beside <i>Your life</i>','<i>Back to The plan</i> is at the top of the list, and the arrows are above your initials'],
['<b>Pick an interval</b>','Activities. Pick one under the list, then change tabs','It follows you: on the curve, on the map, in Aerolab and the Editor'],
['<b>The whole deal</b>','Plan, <i>The plan</i>. Press <i>Push back</i>','It asks what you don’t like, says what changing it costs, and waits for you to agree'],
['<b>The day itself</b>','Plan, <i>Event</i>, then <i>The day</i>','Times, food, weather, kit, and what to do if it goes wrong'],
['<b>You, in full</b>','Your initials. Go down the list','Abilities, bests, what works, what’s normal, and how you’re coached'],
['<b>How are you?</b>','Home, along the foot. Say you’re very tired','It asks what to do about today, and changes the plan'],
['<b>Take it outside</b>','Train, <i>Outside</i>','The same workout, in words, for the road'],
['<b>Move the target</b>','Plan, <i>Load</i>. Drag 4:45','The weeks fill themselves, inside your limits'],
['<b>Move it with the coach there</b>','Load. Press <i>Talk</i>, and then drag the target','It tells you what that costs, and what gives'],
['<b>Let the coach do it</b>','Load. Press <i>Talk</i>, and choose <i>Change the weeks to get there</i>','It works the same controls as you do. Nothing goes in the calendar until you use it'],
['<b>Lose your Saturdays</b>','You, <i>Your week</i>. Press any day','It takes you to Plan and moves January. Then ask what that does to the load'],
['<b>You’re stronger than this says</b>','You, <i>Zones</i>. Press <i>Talk</i>','Your zones move, from 12 December'],
['<b>How did that go?</b>','Activities. Press <i>Talk</i>','What you say is kept with the activity'],
['<b>Pace the bike</b>','Plan, <i>Event</i>, for the Lakes middle. Press <i>Pace the bike</i>','It opens Pacing, in Aero'],
['<b>What have other people made?</b>','Library. Press <i>Everyone’s</i>, for any of the five, then <i>Keep it</i>','It works out the load and the watts for you first. What you keep is in <i>Yours</i>'],
['<b>Which position is faster?</b>','Aero. Press <i>Talk</i>, then leave out lap 6','The answer moves, and the coach says what to test next. <i>Runs</i>, <i>Compare</i> and <i>Data</i> work too'],
['<b>Aerolab on a ride</b>','Activities, any ride, <i>Aerolab</i>','The same app, for that ride'],
['<b>What shall I ride?</b>','Train, at the top of the list. Then <i>Ride it</i>, and press <i>30 times faster</i>','Three that fit. In the third hard effort it eases off, and says so'],
['<b>Leave me alone</b>','Press <i>Don’t talk to me</i>','One small line is left, in case you change your mind']])
h('What it can’t do')
rules([('The numbers on the newest pages','are made up, where they aren’t worked out from the season.'),('The Library’s shelves are made up.','It doesn’t look at GoldenCheetah’s cloud, TrainerDay or Strava.'),('The coach only knows its buttons.','What it says about load, weeks and how things felt is worked out from the made-up season. The rest is written in.'),('Typing and talking.','You can only press the answers it offers.')])
