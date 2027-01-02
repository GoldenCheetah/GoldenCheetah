from lib import *
A='Apps'
APP,CHT,DSH='app','chart','dash'
VIEWS=[ # id, name, sidebar, tabs (name, kind, link), can add
('v-you','You','Your own pages',[('Your week',APP,'you-week'),('What you can do',APP,'abilities'),('How you’re coached',APP,'coached'),('What you use',APP,'kit')],0),
('v-home','Home','',[('Today',APP,'home'),('Am I ready?',APP,'ready')],0),
('v-plan','Plan','Your training',[('Calendar',APP,'calendar'),('The plan',APP,'the-deal'),('Load',APP,'load'),('How it went',APP,'how'),('Event',APP,'event')],0),
('v-train','Train','Workouts',[('Workout',APP,'train'),('Editor',APP,'workout-editor'),('Outside',APP,'train'),('Every time',APP,'train')],0),
('activities','Activities','Your training, and intervals',[('Overview',APP,'dash'),('What happened',APP,'happened'),('Ride',CHT,'chart-ride'),('Critical power',APP,'critical-power'),('Aerolab',APP,'aerolab'),('Map',APP,'part-routemap'),('Details',APP,'part-propertylist'),('Editor',APP,'activity-editor')],1),
('trends','Trends','Your training',[('Overview',APP,'dash'),('Fitness and form',CHT,'chart-point'),('Critical power',APP,'critical-power'),('Time in zones',CHT,'chart-point')],1),
('v-aero','Aero','Rides and courses',[('Aerolab',APP,'aerolab'),('Pacing',APP,'pacing')],0),
('v-library','Library','What kind, whose, and what to filter by',[('Workouts',APP,'library'),('Plans',APP,'library'),('Courses',APP,'library'),('Charts',APP,'library'),('Metrics',APP,'library')],0)]
KN={APP:'App',CHT:'Chart'}
PS={'activities':'General, Run, Swim, Climbing, and your own','trends':'General, Power duration, Triathlon, Measures, and your own'}; ONE='One, so its name isn’t shown'
def chip(t,k,l): return f'<a class="x-k {k}" href="#{l}">{t}</a>'
def tabsof(v): return ''.join(chip(*x) for x in v[3])+('<span class="x-k add">+ your own</span>' if v[4] else '')
def shape(n,side,tabs,on=0,add=0):
    rail=''.join(f'<i class="{"on" if r==n else ""}{" gap" if r=="Library" else ""}"></i>' for r in ['Home','Plan','Train','Activities','Trends','Aero','Library','Settings'])
    lst=f'<span class="l"><b>{side}</b><u></u><u></u><u class="s"></u><u></u><u></u></span>' if side else ''
    t=''.join(f'<em class="{"on" if k==on else ""}">{e}</em>' for k,e in enumerate(tabs))+('<em>+</em>' if add else '')
    if add: t='<b class="ps">General</b>'+t
    return f'<span class="x-shp{" stk" if add else ""}" aria-hidden="true"><span class="r">{rail}</span>{lst}<span class="p"><span class="tb">{t}</span><span class="bd">@@</span></span></span>'
ch('frame','The whole app','How it fits together','Pick a view on the rail. It has a sidebar of its own. To the right is a perspective, one of a stack, and its tabs. Each tab holds a chart or an app.','drawn')
raw('<div class="x-model"><div class="m-r"><b>The rail</b><span>Picks the view</span></div><div class="m-v"><p><b>A view</b> Home, Plan, Train, Activities, Trends, Aero, Library</p><div class="m-in"><div class="m-s"><b>Its sidebar</b><span>What you are looking at: a phase, a ride, a workout, a course</span></div><div class="m-st"><a class="k k3" href="#sets">Climbing</a><a class="k k2" href="#sets">Run</a><div class="m-t"><p><b><a href="#sets">A perspective</a></b> One of a stack, for one way of looking. This one is <i>General</i></p><p><b>Its tabs</b> <em>One</em><em class="on">Two</em><em>Three</em></p><div class="m-c"><a href="#chart-ride" class="chart"><b>A chart</b><span>One question about your data. You can make your own</span></a><a href="#apps" class="app"><b>An app</b><span>Made for one job: the calendar, Aerolab, or a dashboard, whose job is to hold tiles</span></a></div></div></div></div></div></div>')
tab(['Layer','In GC today','In GC4'],[['View','Four, and Home is not one','Seven, with Home first'],['Sidebar','Up to seven sections, to show and hide','One list for each view'],['<a href="#sets">Perspective</a>','In Activities, Trends, Train and Plan','<b>Kept.</b> A stack in Activities and Trends, and for the ride in Train. One each in the rest, for now'],['Tab','One style of perspective. The others show tiles, or one long column','Every perspective has them'],['Chart','Yes','Yes, redrawn'],['App','Yes, but listed as a chart: Overview, Calendar, Critical Power, Aerolab','Named, as they are made for a job'],['Tile','On Overview, in Activities and Trends','On any <a href="#dash">dashboard</a>, and while you <a href="#riding">ride</a>']])
h('Which app goes in which view')
MV=[('v-home','Home','None'),('v-plan','Plan','Your training'),('v-train','Train','Workouts'),('activities','Activities','Your training, intervals'),('trends','Trends','Your training'),('v-aero','Aero','Rides, courses'),('v-library','Library','Kinds, filters')]
MX=[('Today','home','x......'),('Am I ready?','ready','x......'),('Calendar','calendar','.x..o..'),('The plan','the-deal','.x.....'),('Load','load','.x..o..'),('How it went','how','.x..o..'),('Event','event','.x..o..'),('The workout and the ride','train','..x....'),('Workout editor','workout-editor','..x....'),('Dashboard','dash','.oxxx..'),('Critical Power','critical-power','.o.xx..'),('Aerolab','aerolab','...x.x.'),('What happened','happened','...x...'),('Map','part-routemap','...x...'),('Details','part-propertylist','...x...'),('Activity editor','activity-editor','...x...'),('Pacing','pacing','.....x.'),('Workouts, plans, courses, charts and more','library','......x'),('What other people have made','sharing','......x'),('<b>Any chart</b>','chart-ride','.o.xx..')]
def matrix():
    c={'x':'<td class="y"><i></i><span>Yes</span></td>','o':'<td class="o"><i></i><span>Would fit</span></td>','.':'<td></td>'}
    return '<div class="x-scroll x-mx"><table><thead><tr><th></th>'+''.join(f'<th><a href="#{i}">{n}</a><small>{d}</small></th>' for i,n,d in MV)+'</tr></thead><tbody>'+''.join(f'<tr{" class=last" if "Any chart" in n else ""}><th><a href="#{l}">{n}</a></th>'+''.join(c[k] for k in m)+'</tr>' for n,l,m in MX)+'</tbody></table></div><p class="x-mk"><i class="y"></i> There from the start <i class="o"></i> Its sidebar suits, but it isn’t offered there</p>'
txt(matrix())
p('The line under each view is its sidebar. Plan and Trends have the same one, so whatever works in one would work in the other. All that sits between them is a choice about which tabs to offer. For now the calendar, Load, How it went and Event are only in Plan, and charts and dashboards are not.')
h('Five rules')
rules([('The sidebar decides what the tabs are about.','Pick a ride, and every tab is about that ride.'),('A tab never changes the sidebar.','You pick at the left, and the page follows. If a tab changed the list, you’d lose your place by looking at something. So if it has to change, it isn’t a tab, and belongs in the sidebar.'),('A tab can go in any view whose sidebar it understands.','Critical Power works on dates and on a ride, so it is in Trends and in Activities. Aerolab works on a ride, so it is in Activities and in Aero.'),('A perspective is a way of looking, with the tabs it needs.','In Activities, one for runs and one for rides. In Trends, one for modelling load and one for modelling power and duration. Change it, and what you picked in the sidebar stays picked.'),('In Activities and Trends the perspectives and tabs are yours.','The other views have one perspective each, made for the job, so its name isn’t shown. The structure is the same, so more can be added when there is a reason.')])
p('Every view follows them. Two needed some thought:')
rules([('Aero has one list, of rides and courses,','in the same order whichever tab you’re in. A ride you pick opens in Aerolab and a course in Pacing, since each can only work on its own kind.'),('The Library has no tabs.','Workouts, plans, courses, charts and metrics are at the top of its list, because they’re what you’re looking at. Each has filters of its own under it.')])
p('One thing steps outside. When you ride, the rail and the sidebar go, and the ride has the whole window.')
pic('trends','Trends. From the left: the rail, the sidebar with a phase picked, the tabs, and what is in the first')
now('A view bar, a sidebar with seven kinds of section to show and hide, a toolbar, perspectives, tabs, and tabs inside tabs.')
h('The rail')
rules([('Six views:','Home, Plan, Train, Activities, Trends and Aero. Home is first, and GC4 opens there.'),('Library and Settings','sit at the bottom. The Library is a view like the rest, but one you visit to fetch something. Settings is a list of pages.'),('Your initials','are at the top, and go to <a href="#v-you">You</a>: your week, what you can do, how you’re coached and what you own. It’s where you change athlete, too.'),('Changing place keeps what is picked.','Pick an activity in Plan, press Activities, and it is there.'),('Aero can be turned off','in Settings, for people who don’t ride with power.')])
h('The page')
rules([('A header','says where you are and what is picked, with the way back up. Going back is a different thing, and it’s on the rail.'),('Tabs','come next, where the page has any. In Activities and Trends the first names the <a href="#sets">perspective</a>.'),('No toolbar.','Each of its nine items is where it is used. The menu bar stays as the full index.')])
h('What every view shares')
pic('nav-back','You pressed Change it on The plan. The line at the top of the list takes you back')
p('You go back in the same way everywhere, change things in the same way, undo them in the same way, and are interrupted as little. Those rules aren’t about any one view, so they’re in the <a href="#parts-find">design system</a>, under <i>Behaviour every view shares</i>. <a href="#today">Where everything goes</a> is there too: every dialog in GC today, and what takes its place.')
uses('Rail','TrainingList','PageHeader','Tabs','SidePanel','Toast','Notice','StopWindow')

ch('sidebar','The whole app','The sidebar','Each view has its own, and it answers one question: what are you looking at?','drawn')
tab(['View','What is in it','Pick something, and'],[['<a href="#v-plan">Plan</a>, <a href="#activities">Activities</a>, <a href="#trends">Trends</a>','Your training: events, phases, weeks and activities. In Activities, the intervals too','Every tab is about it'],['<a href="#v-train">Train</a>','What is planned, your favourites, and what you used lately','It is ready to ride'],['<a href="#v-aero">Aero</a>','Rides that can be tested, with their setups, and courses','A ride opens in Aerolab, and a course in Pacing'],['<a href="#v-library">Library</a>','The six kinds, whose they are, and filters for the kind you picked','The results narrow'],['<a href="#settings">Settings</a>','Its pages','It opens'],['<a href="#v-home">Home</a>','None','There is nothing to pick']])
rules([('They all look and work alike:','a find box at the top, one thing picked, and it folds away.'),('Seven kinds of section have gone.','Nothing is shown or hidden, and there are no sections to manage.')])
h('Your training')
p('The sidebar in Plan, Activities and Trends. What you pick stays picked when you go from one to another.')
rules([('One list of your training,','in place of seven sidebar sections: seasons, phases, weeks, activities, and the intervals of the one you picked. Plan, Trends and Activities all use it.'),('Three orders:','<i>Latest</i>, <i>Season</i> and <i>Dates</i>.'),('Events come first in the season,','with the main one marked. Each is also on its day further down.'),('Pick a phase and you see the phase.','Pick an activity and you see the activity. Nothing is “opened”.'),('Find and filter','at the top. Type a name, or press the filter and tap: sport, done, planned, missed, easy, hard, how long, any metric. Filters show as chips, and can be kept.'),('Compare','puts ticks in the sidebar, up to five. There is no pane to drag things into.'),('+','adds anything: import files, a device, your accounts, something you did, a planned activity, an event, a phase, a season, weight and HRV.'),('It folds away,','and can be dragged from 240 to 480 px.')])
pics(('trends-filter','Filters are taps','What is on is a chip, and the count says how much is left'),('plan-add','One way to add','The same menu wherever the list is'))

ch('sets','The whole app','Perspectives and tabs','What sits to the right of the sidebar. A perspective is one way of looking, with the tabs it needs. You have a stack of them, and pick one.','drawn')
pic('set-acts','The name of the perspective is the first thing in the row. Press it for the rest of the stack')
rules([('Each has a purpose.','A run and a ride need different charts. So do modelling load, and modelling power and duration.'),('Activities starts with four:','General, Run, Swim and Climbing. Trends starts with General, Power duration, Triathlon and Measures. They are yours to change.'),('It can choose itself.','One marked “for runs” comes up when you pick a run.'),('The sidebar doesn’t move.','Change perspective, and you are still looking at the same ride or the same weeks.'),('A tab holds one of two things:','a <a href="#chart-ride">chart</a>, or an <a href="#apps">app</a> such as a <a href="#dash">dashboard</a>, <a href="#critical-power">Critical Power</a>, Aerolab, the map or the details.'),('+ adds a tab','from the <a href="#library">Library</a>, where each chart is drawn with your own data.'),('Drag a tab','to move it. A right-click has Settings, Rename and Take off.'),('The menu','makes a new one, and renames, reorders or removes the others. There is no window for it.'),('Never tabs inside tabs.','')])
h('In the other views')
p('In Train they are for the ride itself: <a href="#riding">Workout, Route and Film</a>, each with its own dashboards. Home, Plan, Aero and the Library have one perspective each, and don’t show its name. Nobody has found what a second would be for. They have the same layer, so when somebody does, it is a matter of offering it and not of building it. In Plan it could be one for each event, or one for a coach. Those are guesses.')
h('What changes from today')
tab(['A perspective today','In GC4','Settled?'],[['Its name, in a menu on the toolbar','First in the row of tabs, as there is no toolbar','Yes'],['Shown as tabs','Tabs','Yes'],['Shown as tiles','A dashboard, as one tab. That needs any chart to work as a tile, which comes with M11 and M12','Proposed'],['The old single column','Opens as tiles','Yes'],['<b>Switch expression</b>, in Activities','Kept. One can be “for runs”, and comes up when you pick a run','Yes'],['<b>Activities filter</b>, in Trends','One can hold a filter for all that is in it, such as rides only. Nothing on the screen says so yet','<b>Not drawn</b>'],['<b>Switch for</b>, in Train: erg, slope, video, map','Kept. In Train, Workout, Route and Film come up <a href="#riding">by themselves</a>','Yes'],['Perspectives in Plan and Train','In Train they are kept, for <a href="#riding">the ride itself</a>. In Plan they aren’t carried over. The files aren’t touched','Yes'],['Manage Perspectives, and dragging charts between them','The menu beside the tabs','Yes'],['Import and export, as <code>.gchartset</code>','In the Library, beside charts','Proposed']])
uses('Tabs','Menu','SidePanel')

def view(i,n,lead):
    v=[x for x in VIEWS if x[0]==i][0]
    ch(i,'The views',n,lead,'drawn')
    raw(f'<div class="x-view">{shape(n,v[2],[] if i=="v-library" else [x[0] for x in v[3]],0,v[4]).replace("@@",KN[v[3][0][1]])}<dl><dt>Sidebar</dt><dd>{v[2] or "None"}</dd><dt>Perspectives</dt><dd>{PS.get(i,ONE)}</dd><dt>Tabs</dt><dd class="t">{"None. What would be tabs are at the top of the sidebar" if i=="v-library" else tabsof(v)}</dd><dt>Can you add tabs?</dt><dd>{"Yes, charts and apps, kept as perspectives" if v[4] else "No" if i=="v-library" else "No. They are made for the job"}</dd></dl></div>')
view('v-home','Home','Where GC4 opens. What to do today, and whether you will be ready.')
pic('home','Today')
rules([('It has no sidebar,','as there is nothing to pick. Today picks itself.'),('Today','is the first thing you see. <a href="#home">How it works</a>.'),('Am I ready?','is the second tab, for each event ahead. <a href="#ready">How it works</a>.'),('The events themselves are in Plan.','The line at the top right goes to the main one.')])
view('v-plan','Plan','What you are training for, what you mean to do, whether it is enough, and how it went.')
pic('cal','The calendar, with your training in the sidebar')
rules([('Five apps on the same plan.','Pick a phase or an event in the sidebar, and they show that.'),('<a href="#calendar">Calendar</a>','to arrange it.'),('<a href="#the-deal">The plan</a>','for what you’ve agreed, and why.'),('<a href="#load">Load</a>','to see if it is enough, and adapt it.'),('<a href="#how">How it went</a>','to compare it with what you did.'),('<a href="#event">Event</a>','for what you want from the day, and what it asks for.')])
now('Charts can be added to Plan. In GC4 they go in Trends, which shows planned training with done.')
view('v-train','Train','Choose a workout, ride it, and say how it felt.')
pic('train-pick','The workout, with what is planned at the top of the sidebar')
rules([('The workout comes first,','with easier and harder versions, and your sensors.'),('Then the ride.','The rail and the sidebar go, and it fills the window. It has <a href="#riding">perspectives of its own</a>, for a workout, a route and a film.'),('Both are one app.','<a href="#train">How it works</a>.'),('Editor is the second tab.','It changes the workout you picked, or makes a new one. <a href="#workout-editor">What it does</a>.')])
now('Charts can be arranged in Train, in sets that switch by the kind of workout. GC4 keeps that, with the same tiles as any <a href="#riding">dashboard</a>.')

ch('apps','Apps','What an app is','A screen made for one job. It fills a tab, as a chart does, but it has its own controls and does more than show.','drawn')
raw('<div class="x-map apps">'+''.join(f'<div><a class="n" href="#{i}">{n}</a><span class="s">{w}</span><span class="t">{d}</span></div>' for i,n,w,d in [('home','Today','Home','What to do, and why'),('ready','Am I ready?','Home','How far off, and what you have yet to show'),('calendar','Calendar','Plan','Arrange your training'),('you-week','Your week, and what you like','You','What the plan has to fit round'),('abilities','What you can do','You','Now, at your best, and what got you there'),('coached','How you’re coached','You','How it talks, and how often it’s right'),('kit','Bikes, shoes and sensors','You','What you own, and if it agrees'),('the-deal','The plan','Plan','What you’ve agreed, and why'),('load','Load','Plan','Is it enough, and what would be?'),('how','How it went','Plan','Planned beside done, and how it felt'),('event','Event','Plan','What you want from the day, and what it asks'),('happened','What happened','Activities','One activity, and what to make of it'),('train','The workout and the ride','Train','Choose, ride, and after'),('workout-editor','Workout editor','Train','Make one, or change one'),('dash','Dashboard','Activities, Trends','How do things stand, at a glance?'),('riding','Dashboard, while you ride','Train','What am I doing, and what is next?'),('critical-power','Critical Power','Activities, Trends','What can I hold?'),('aerolab','Aerolab','Aero, Activities','Which position is faster?'),('pacing','Pacing','Aero','How should I ride this course?'),('activity-editor','Activity editor','Activities','What is wrong with the recording, and put it right'),('library','Workouts, plans, courses and charts','Library','Find one, and use it'),('data','Import, and the rest','From + in the sidebar','Get data in')])+'</div>')
h('How an app differs')
tab(['','A chart','An app'],[['<b>It is for</b>','One question about your data','A job to be done'],['<b>Can it change things?</b>','No','Yes: the plan, a result, the tiles on a page'],['<b>Can you make one?</b>','Yes, a User Chart','Dashboards, as many as you like. The rest not yet: see <a href="#own-apps">Apps anyone can write</a>'],['<b>Where can it go?</b>','Where the sidebar suits, and on a dashboard','Where the sidebar suits. See <a href="#frame--which-app-goes-in-which-view">the matrix</a>']])
rules([('A dashboard is an app too.','Its job is to hold tiles, and a tile can hold a chart. It is the one app you fill yourself.'),('It looks like the rest.','The same parts, words, side panel and Undo.'),('It works on what is picked in the sidebar,','as any tab does.'),('The analytic ones share a way of asking.','Aerolab and Pacing are a sentence that you change. See <a href="#questions">How an analytic app works</a>.')])
note('The map and the details of an activity are apps too, and small ones. See '+link('RouteMap')+' and '+link('PropertyList')+'.')

ch('home',A,'Today','What to do today, why, how far there is to go, and whether you are ready for the day. It is a second pair of eyes for an athlete who hasn’t got a coach.','drawn')
pic('home','29 December, ten weeks before a middle-distance triathlon')
now('It opens on Trends or Activities, whichever you chose. A lot of code looks at what you did. Nothing says how it moved you on.')
note('<b>What ships first.</b> Home arrives without verdicts: today, the event, and what has been rehearsed. The judging parts wait for research. See <a href="#home-thinks">What Home thinks</a>.')
h('The page')
rules([('Left: today.','One headline, the session in a line, its shape, and one sentence of reason. An action and a reason, never a score.'),('Right, above: the needle.','How far your real performances are from the finish time you asked for. Each point is something you did. Training alone never moves it.'),('Right, below: the day.','Up to three things the event will ask for that you have least shown, and when you next can.'),('Below: why today.','Three small charts, each led by a sentence. They change with the advice, and open the analysis behind it.'),('The event, top right,','is always there, and opens it in <a href="#event">Plan</a>.'),('See how','opens the second tab, <a href="#ready">Am I ready?</a>')])
h('Rules it is held to')
rules([('No readiness score, streak or badge,','and no percent of plan done. None of them says you are getting faster.'),('Fitness is background.','Never a target, a headline or a colour for good. When it should fall, Home says that is right.'),('Never merge the two answers.','A good needle can’t make up for never having eaten on the bike.'),('Only a real performance moves the needle.','It never says that training did.'),('It offers one change at a time,','with a date to judge it. It never changes the plan by itself.'),('Every verdict opens','to show what it used, what it left out, and how sure it is.'),('It always works with no answers.','What isn’t known says “not known”, and never “done”.'),('Hold this density.','A new idea takes the place of something, or goes a level deeper.')])
h('How are you?')
pic('b-home','Three rows of circles, along the foot of the page')
rules([('Tired, sore and keen.','Three presses, and you needn’t. If you say you’re in a bad way, the coach asks what to do about today.'),('Take a reading.','A minute sitting still, with the strap you’ve already got on. It says if that’s usual for you.'),('Talk to the coach','starts <a href="#coach-talk">a conversation</a>, and the page moves over to make room.')])
pic('b-read','Taking a reading')
h('Two ways to say no','Not fancying it and being unwell are different things, and get different answers.')
pics(('home-no','I’m not up to it','It doesn’t ask why. Just start and see, do something you’d enjoy, leave it, or say you’re worn out. Nothing has to be made up later'),('home-ill','I’m unwell','Training stops until it has gone, and so does judging you. It never diagnoses. It says when to see a doctor'))
h('Different days','One layout. The words and the evidence change.')
pics(('home-long','After a long one','Done. One question while you remember: did you manage 75 g an hour?'),('home-taper','The taper','The needle has gone. In its place are the numbers for the day'))
pics(('home-none','No event','It shows what is planned, and helps you choose something to aim for'),('home-fun','Something I’d enjoy','An easy run instead, with no pace to hold'))
tab(['Day','What it says','What else changes'],[['Ordinary','Fast running today','The session’s shape is drawn'],['After a hard session','Done. That was one that counts','What was ridden takes the place of the plan'],['After an easy one','Done. Easy, as it should be','Nothing. If it crept up, <a href="#happened">What happened</a> says so'],['After a long one','Done. That was your long ride','One question about food'],['A test went badly','That one didn’t go to plan','“Did something go wrong?” Just tired, food, heat, cramp'],['Hard days keep being skipped','The session, as usual','Once: “What’s putting you off?”'],['Back from time off','Welcome back. Start easy','“There is nothing to catch up on”'],['Time to decide','Time to change one thing','<i>I’ll do that</i>, or <i>I haven’t the time</i>, which brings a smaller offer'],['Run down','Ease off for a few days','The evidence turns to how sessions felt, resting heart rate and load'],['No event','What is planned','“What are you training for?”']])
h('Asking')
rules(['One question, one tap, no typing. It sits under the session it is about.','Only when a session gave a reason, and only if the answer changes something you can see.','Ignored, it is gone the next morning. After three skips in a row that question stops.'])
h('How it talks')
rules(['A plain sentence first, then the number, then the chart.','“Your climb got faster during those six weeks”, and not “the hard climbs worked”.','“Your tests vary by this much anyway, so this could be chance”, and not a statistic.','Each suggestion says how good the evidence is: well supported, a reasonable bet, or worth a try.','Standard phrases joined by rules, in plain C++. No language model.'])
uses('EffortShape','HowAreYou','Question','Status','Stat','HowSure','Button','Coach')

ch('ready',A,'Am I ready?','For each event ahead: how far off the time you are, by sport, and which of the things it asks for you have shown you can do.','drawn')
pic('ready','Lakes middle. The events ahead are across the top')
now('Nothing says this. You can type targets for fitness, CP and FTP on an event, and nothing reads them.')
rules([('Two answers, never merged.','Speed, and whether you are ready for the day. A good one can’t make up for a bad one.'),('Speed is by sport,','with the test each came from. Press one to see that activity.'),('One change at most,','with a date to judge it. Most of the time it says to change nothing.'),('When you will know more','lists the next chances to test or practise, by date.'),('What the day asks for','comes from the event in Plan. Here it gains what you have shown.'),('Four states:','done, partly, not yet, not known. A line is done only when you have done it in training.'),('Each has its evidence.','60 g an hour on 12 and 19 December, and the day asks for 75.'),('Every event gets the same page.','The 10k is behind and that is your call. The indoor triathlon has no time to aim for, so nothing is made up.')])
pic('ready-10k','A smaller event. The page shrinks to what there is to say')
p('The whole list, with what you’re looking forward to and what a good day would be, is with <a href="#event">the event</a>. This page is the short answer.')
h('How this was worked out')
pic('ready-how','Each question it asked before saying “on course”, and the answer')
note('The finish times, and how much rehearsal is enough, both need research. In the first version you enter what the day asks for, and it shows your real tests as they were.')
uses('Status','PropertyList','Tabs','HowSure')

ch('event',A,'Event','What you want from it, what it asks of you, and the plan for the day itself.','drawn')
h('Before')
pic('ev-before','What you’re looking forward to comes first')
now('An event is a name, a date and a priority. You can type targets for fitness, CP and FTP, and nothing reads them. Nothing in GC knows what it will be like.')
rules([('What are you looking forward to?','is the first thing it asks, because it’s the reason for the rest. It can change the plan: five minutes to look at the view.'),('What would be a good day?','Four of them, and not one time. Each has how likely it looks, in words.'),('All ten demands,','each with what it asks for, what you’ve shown, and where you’ll be by the day. Press one to see where you practise it.'),('Small successes on the way','each have a job: find something out, build, or rehearse.'),('Move it, or drop it.','The coach says what that does to the plan before you agree.'),('It shows the event you pick','in the sidebar, or the main one if you haven’t. The events ahead are at the top of the season.'),('What you want from it','is a finish time, split by part, with the pace or power each one needs. No time is a fair answer.'),('The targets are here, and <a href="#load">Load</a> uses them','to say if the plan gets you there.'),('The short answer is on Home.','<a href="#ready">Am I ready?</a> says it in a few lines.')])
h('The day')
pic('ev-day','One page to take with you: times, power, food, weather, and what to do if it goes wrong')
h('Afterwards')
pic('ev-after','The first question is whether you enjoyed it')
rules([('It’s set beside what you said beforehand,','and not only beside a time.'),('Each demand gets a line,','so next time it knows.'),('Every event you’ve done is kept,','with how you felt about it.')])
h('Changing it')
p('A panel takes the sidebar’s room, and each line opens where it is.')
p('An event stands apart from the training. It has its own days, priority, notes and easing off, and an activity on the day is optional.')
uses('PropertyList','SidePanel','Tabs','Button')

ch('calendar',A,'Calendar','One surface that scrolls for ever and zooms from years to a day. It takes the place of four calendars.','drawn')
pic('cal','December. Filled is done, outlined is planned, and the shape is effort over time')
now('A calendar chart, a small month picker, a mini calendar in the sidebar and the one behind each date field. Planning is spread over menus, wizards and dialogs.')
h('What it shows')
rules([('Each activity is drawn as effort over time,','so a week can be read at a glance. Yoga and weights are hatched, as they have no effort to draw.'),('Any type.','Swim, bike and run are the obvious ones. Yoga, pilates, weights and anything else count too.'),('A brick is one activity with parts.','The files stay apart underneath.'),('Done, planned, missed, event, phase and rest day','each look different without relying on colour.'),('The week','has its total, and time by sport.'),('Events and phases','are things of their own, beside the training.')])
h('Moving about')
rules([('Year, month, week and day','all scroll without end, both ways.'),('Going from one to another is a zoom,','so you see where you went. Press a month in the year to go in, and the trail at the top to come out.'),('Today','brings you back from anywhere.')])
pics(('cal-year','Year','A row for each week, with the shape of the season down the side'),('cal-week','Week','By time of day'))
pics(('cal-day','Day','The steps, <i>Sooner</i>, <i>Later</i> and <i>Edit</i>, and a row of what you usually add, with <i>Other</i>'),('plan-edit','Edit','In the panel. The calendar changes as you do'))
h('Doing things')
rules([('Click an activity to pick it.','It is then picked in the whole app. There is no opening.'),('Drag to move, and hold a key to copy.','Or use the keyboard. If that puts three hard days together, the coach says so, and offers a way out.'),('Every session says what it’s for,','above its workout. The workout is only one way to do it.'),('Right-click for the rest:','edit, train, say how it felt, copy, unmatch, show only ones like this, remove.'),('The menu for the plan:','move it by a few days, repeat part of it, import, export, send to your online calendar, and what the calendar shows.'),('A change to many things is previewed first,','in the calendar itself, with <i>Use this plan</i>. Then it is one step to undo.'),('All that today’s calendar does is here.','Matching and unmatching, copying, rest days, measures, saving, and filtering to similar ones.')])
pic('plan-more','The plan’s menu: six things, most of which took a wizard')
uses('CalendarItem','PhaseAndEvent','EffortShape','DragAndDrop','PreviewBar','SidePanel')

ch('load',A,'Load, and adapting the plan','Set a target and a date. The plan works out the load, stays inside your limits, and adapts when things change.','drawn')
pic('load','A target for each event and each sport. Going by load alone, the 10k falls short')
now('The PMC draws planned and expected load. To reach a target you change the plan, look, and change it again.')
rules([('A target for each event, by sport,','in power or pace. Several events can have them.'),('The rule is one you know:','a base, plus so much for fitness over 42 days, less so much for fatigue over 7. It is fitted for each sport.'),('A band and not a line.','It gets wider with the days ahead.'),('“Going by load alone”','is said every time. Load knows nothing of illness, heat, or what the training was.'),('Drag anything:','a week’s load, a target, how fast you will build, how long you will train.'),('Fitness itself is never a target.','<i>Overall</i> shows it, and calls it the load you are used to.')])
h('Adapt')
pic('load-adapt','It can’t be done within these limits, and it says so')
rules([('One button for each target.','It solves for the least extra load that meets it by its date.'),('Easy time gives first,','then the smallest sessions. The long one, weights and events stay.'),('It leaves your rest alone.','Easy weeks stay easy, and so do the weeks where you’re getting fresh. It never fills them to reach a number.'),('Two limits, both yours:','here, build up to 8% a week and train up to 12:30. <a href="#sci-defaults">The 8% is habit</a>, and not a safe number.'),('When it can’t be done, something has to give:','a slower target, longer weeks, a faster build, or this event before that one. It is your choice.'),('A week you set by hand is held,','and the others make up for it. <i>Away this week</i> does the same.'),('Adding an event can offer to adapt,','as an option.'),('Nothing changes in the calendar until you say <i>Use this plan</i>.','')])
pics(('load-fits','Aim for what fits','It takes the slower target, and shows the weeks that get there'),('load-all','Overall','Load across every sport, with Fitness named for what it is'))
note('This model always wants more load. That is why it has limits, and why Home doesn’t use it to say you are ready.')
h('With the coach')
pic('load-coach','You move the target, or it moves the weeks. It’s the same either way')
rules([('It says what your target costs','while you drag it: how many weeks move, the biggest change, and where your limits stop it.'),('More load isn’t the only answer.','It says so, and offers you less to ask for, or a different kind of work.'),('Three levers come first.','How often, how long and how hard are on <a href="#the-deal">the plan</a>. This is the next step.')])
uses('Slider','NumberField','PreviewBar','AnswerLine','BarChart')

ch('how',A,'How it went','What you planned, beside what you did, with one press to say how hard it felt.','drawn')
pic('how','December. Early, on the day, late, missed, and not planned')
now('Plan Adherence says if it was done. RPE is a field in the details, and easy to forget.')
rules([('A shape you can read down the page:','each row sits where it was done, against the day it was planned for.'),('How hard it felt, in one press,','on the row. It uses GC’s own 1 to 10, and shows what is usual for that session. There is nothing to open.'),('Harder than usual, for the same work,','is one of the first signs of being run down. Home reads it from here.'),('A missed one asks what happened,','and offers <i>I did it on Fri</i> or <i>Plan it again</i>.'),('It asks about the last three days only,','one at a time, and stops after three skips.'),('No score.','34 of 35 done is a fact, and there is no grade beside it.')])
uses('EffortField','Status','Question','Table')

ch('activities',A,'Activities','One activity: what you did, and how it compares.','drawn')
pic('acts','A ride, with its intervals in the sidebar')
now('Three sidebar sections, a pane to drag things into for comparing, and a chart for everything.')
rules([('Your charts stay yours,','as tabs in a perspective. A new athlete gets Overview, <a href="#happened">What happened</a>, Ride, Critical power, Aerolab, Map and Details.'),('Intervals sit in the sidebar, under your training,','yours first, then the best powers. They’re there in every tab. It opens on the last thing you did, so there are always some to pick.'),('Pick an interval, and every tab follows.','The ride goes grey around it. It’s a point on your curve in <a href="#critical-power">Critical power</a>, a stretch of the road in Aerolab and on the map, and the rows to work on in the <a href="#activity-editor">Editor</a>. Hold shift to pick more than one. Aerolab and the Editor work on the last one you picked.'),('Details are changed line by line,','where they stand. A metric you have changed says so, with a way back.'),('It waits for Ctrl+S,','as a recording is yours to keep safe. One tap to say how it felt is saved at once, if nothing else is waiting.'),('Compare','two to five activities or intervals by ticking them.')])
pics(('act-iv','Intervals','The sentence says if the last was as good as the first'),('act-ivcp','The same two, in Critical power','Where they sit against the best you’ve done'))
pics(('act-cmp','Compare','One gauge for each ride, in its colour'))
uses('TrainingList','RideChart','Legend','RouteMap','PropertyList')

ch('trends',A,'Trends','A week, a phase, a season, or any dates: what it added up to.','drawn')
pic('trends','Build 2. Solid is done, outlined is planned, and the line ahead is dashed')
rules([('Pick it in the sidebar','and every chart follows: a week, a phase, a season, or dates you drag.'),('Compared with what came before, by itself.','“3:13 more than the 21 days before.”'),('Planned training is shown with done,','and never mixed up with it.'),('Fitness and form are here,','called “the load you are used to”. Tools behind Home, and not a score.'),('Charts come from the <a href="#library">Library</a>,','and each is drawn for what you have picked.')])
pics(('trends-cmp','Compare','Each phase starts from nought, so you can compare their shapes'),('trends-zones','Time in zones','One question, one chart'))
uses('TrainingList','BarChart','Legend','ChartTile','ChartMarks')

view('v-aero','Aero','For riding with power: how fast a position is, and how to pace a course.')
pic('aero-laps','Aerolab, with your rides, their setups, and your courses in the sidebar')
rules([('Two apps that feed each other.','A setup you test in <a href="#aerolab">Aerolab</a> is what <a href="#pacing">Pacing</a> plans with.'),('One list, of rides and courses.','A ride opens in Aerolab and a course in Pacing.'),('Aerolab is in Activities too,','for the ride you have picked.'),('It can be turned off','in Settings, if you don’t ride with power.')])
view('v-library','Library','Workouts, plans, courses, charts and metrics: yours, and what other people have made.')
pic('lib-charts','Charts, with what they answer in the sidebar')
rules([('Six collections, at the top of the sidebar,','each with its own way to filter. <a href="#library">How they work</a>.'),('Yours, Curated, or Everyone’s:','one choice under them, the same for all six. <a href="#sharing">What other people have made</a> is here, and not in windows of its own.'),('You come to fetch something:','a workout for a day, a plan to start from, a road to ride, a chart for a tab.'),('It opens from where you need it,','such as the <b>+</b> at the end of the tabs, and takes you back.')])

ch('library',A,'Workouts, plans, courses, charts and more','The six collections in the Library.','drawn')
p('Pick a kind at the top of the sidebar, and under it, whose: <i>Yours</i>, <i>Curated</i> or <i>Everyone’s</i>. This chapter is about yours. The other two are in <a href="#sharing">What other people have made</a>.')
h('Workouts')
pic('lib-box','A box drawn round the size you want: how hard, against how long')
now('A list at the side, with a filter you type. It knows the zones, and not what a session is for.')
rules([('What it looks like and what it is for are kept apart.','The aim is worked out from the steps, with your CP, W′ and P-max, and is yours to overrule.'),('Eight aims, with a main one and others.','30/15s are for VO2max, and get W′ back too. <i>Plain</i> or <i>Physiology</i> changes the words, and nothing underneath.'),('Intensity against time is the way round.','Drag a box. The ring is what the plan has for tomorrow.'),('Families.','127 workouts are 16 ideas with versions. <i>Easier one</i> and <i>Harder one</i> step along.'),('Hard for you, today.','It says how deep W′bal would go, before you start.'),('Ride it, or put it on a day,','with the load already on that day beside it.')])
pic('lib-wo','127 workouts, in 16 families')
note('The cut-offs behind the aims need checking against published work. The evidence that W′ can be raised is weaker than for the rest.')
h('Charts')
pic('lib-charts','Drawn for what you have picked in Trends')
rules([('The 39 ready-made charts fold into families,','sorted by what they answer: Am I getting fitter? What can I do? How do I train?'),('A real chart, with your data,','and not a picture of one. The dates and the activity are chosen in the view, and never here.'),('Add it to a perspective and stay here.','It says so if it is there already.'),('Yours, the ones that come with GC, and the ones you’ve kept','are in one place.')])
h('Plans')
pic('lib-plans','Yours, a friend’s, and a few to start from')
rules([('It’s fitted round you first,','and says how: your days, the weeks you’ve got, the time you’ve kept, and what you’d rather not do.'),('Then it’s on <a href="#the-deal">the plan</a>, to agree or not.',''),('Give it to somebody','and it goes with its workouts and courses. None of your numbers go with it.')])
h('Metrics')
pic('lib-metrics','One you kept from somebody else, and they’ve changed it since')
rules([('The ones you’ve added.','Written by you, or kept from somebody. The 370 that come with GC4 aren’t listed here, because you meet them wherever you choose one.'),('It says where each is used,','so you know what a change would touch.'),('Keep one, and it’s worked out for everything you’ve done,','in the background.')])
h('Ways to coach')
pic('lib-coach','Somebody else’s beliefs, and what they’d do to your plan')
rules([('What it believes, in a few lines.','And behind them, what it does first and for how long. <a href="#ways-to-coach">Ways to coach</a> has the thinking.'),('Try it on your plan.','You see the plan it would make, and nothing changes until you agree.'),('Some things it can’t change.','It gives a reason, takes no for an answer, and never pushes you through illness.')])
h('Courses')
pic('lib-courses','A climb, and every time you’ve been up it')
rules([('One list of the roads you care about,','for an event, for pacing, and to ride at home. They were called routes, and only the last could use them.'),('From a file, or from a ride.',''),('Every time you’ve been up it','is found in all your rides, old and new, with the wind beside it.'),('With a film or without','is a filter, for riding at home.')])
uses('SearchField','Chip','EffortShape','Segmented','RideChart')

ch('sharing',A,'What other people have made','One place to find it, use it, and give something back. It takes the place of ten menu items and the windows behind them.','drawn')
pic('lib-all','Everyone’s. Six from GoldenCheetah’s cloud, four from TrainerDay, and one waiting in an account')
h('Whose?','The same three words in the sidebar, for all six kinds.')
tab(['','What is there'],[
['<b>Yours</b>','What came with GC4, what you’ve made, and what you’ve kept. On your computer, so it works with no connection'],
['<b>Curated</b>','What a curator has used, and checked that it does what it says. From GoldenCheetah’s cloud'],
['<b>Everyone’s</b>','All of that, whatever else people have shared, TrainerDay, and your own things in other services. The checked ones have a tick']])
p('The cloud is only a shelf. Nothing happens there. You look at it from the Library, and what you keep is copied to your computer and is yours.')
h('Looking')
pic('lib-cur','Curated charts')
rules([
('The same filters as your own.','What it works on, what it answers, how long. Where it’s from is one of them, and not a different window.'),
('It’s about you already.','A workout says its load and its watts for your CP. A chart is drawn with your rides. A metric shows your last five.'),
('It says if you’ve got one like it.','Workouts are compared by their steps, whatever they’re called.'),
('Your language first.','The others are there too, and say what they’re in.')])
h('Using')
rules([
('<i>Keep it</i>, and it’s in Yours.','Or go straight to what you wanted it for: ride it, pace it, see it in your plan, add it to Trends. That keeps it as well.'),
('Change it as you like.','It’s your copy, and it still says who made the first one.'),
('If they change theirs, it tells you once.','You see what’s different, and choose. Yours never changes by itself.'),
('<i>Something’s wrong with it</i>','sends a note to the curators. Something that’s been taken out stays on your computer, and says why.')])
pic('lib-code','A chart with Python in it, and nobody has checked it')
p('<b>Some charts and metrics are programs.</b> A formula in GC’s own language can only do sums. Python and R can do anything that you can: read your files, or send them somewhere. So these always say so, the program is one press away, and one that nobody has checked asks you to read it before it runs for the first time. If Python or R isn’t switched on, it says that as well, and not after you’ve added it.')
h('Giving')
pic('lib-give','The same page for all six')
rules([
('<i>Give it to somebody</i>, wherever the thing is:','in the Library, or on the menu of a chart’s tab.'),
('A file, or everyone.','A file goes to a friend, and nobody else ever sees it.'),
('It asks for one line: what is it for?','That’s what people read when they’re choosing.'),
('What it needs goes with it.','A plan takes its workouts and courses. A chart takes any metric of yours that it uses. Today GC turns those charts away.'),
('What’s yours doesn’t.','No rides, no CP, no dates. Today a picture of your chart goes up too, with your own data in it. That stops, because people see it drawn with theirs.'),
('A course loses its first and last 500 m,','in case that’s your front door.'),
('You can take it back.','People who’ve kept it still have theirs. That’s what the licence says, and the page says so first.')])
h('Curating')
pic('lib-curator','What a curator sees, and nobody else does')
p('<b>One small group looks after all six kinds.</b> Anybody in it can ask somebody who knows more, and a thing can wait. They do it in the same place, with one more filter and three more buttons: put a tick on it, ask for a change, or take it out. Today it needs GC to be started in a special way, and has windows of its own.')
h('What it takes the place of')
tab(['In GC today','In the Library'],[
['<i>Download Chart</i>, and the same for metrics, in two windows with pages of five','Curated, or Everyone’s'],
['<i>Upload Chart</i>, and the same for metrics, with a name, email, language and sport to fill in','Give it to somebody'],
['<i>Maintain charts</i>, <i>Maintain user metrics</i>','On the thing itself: change it, or take it back'],
['<i>Curate charts</i>, <i>Curate user metrics</i>','In place, for curators'],
['<i>Cloud Status</i>','Gone. If the service is down it says so where you’re looking, and shows what it last had'],
['The page of rules to accept first','One line beside <i>Share it</i>, with the rest a press away. Looking doesn’t ask'],
['<i>Download workouts from TrainerDay</i>, with a search you type in a small language, or a list of everything','Workouts, under Everyone’s. The ordinary filters are turned into its search'],
['<i>Download workouts from Strava Routes</i>','Courses, under Your accounts'],
['<i>Download workouts from Tredict</i>','Workouts, under Your accounts. They have a date there, so it offers to put them on that day']])
h('Which service goes where')
tab(['','What it gives','Where you meet it'],[
['<b>GoldenCheetah’s cloud</b>','All six kinds','The Library. No account'],
['<b>TrainerDay</b>','Workouts','The Library. No account. Each says it’s theirs, and opens there'],
['<b>Strava</b>','Routes','The Library, once you’ve signed in'],
['<b>Tredict</b>','Workouts planned there','The Library, and then your plan'],
['<b>Strava, Garmin and the rest</b>','Activities and measures','<a href="#settings">Settings</a>, Accounts. They come in by themselves, so there’s nothing to look through']])
p('<b>That’s the line between the two.</b> Settings is where you sign in, and what arrives by itself. The Library is what you choose from. A new service is one more place for it to look, and never another menu item.')
h('What the service needs')
p('It holds two kinds of thing now: charts and metrics. It has its own code, apart from GC.')
rules([
('Four more kinds:','workouts, plans, courses and ways to coach. A plan is a bundle, so one thing has to be able to hold others.'),
('A version for each,','so that it can tell you there’s a newer one.'),
('Searching where the things are.','Today GC fetches the whole list, and looks through it itself.'),
('A way to say that something’s wrong.',''),
('Email addresses kept in.','Every chart carries its author’s. Curators need it, and it shouldn’t come down with the chart. That needs checking in the service.'),
('The licence stays as it is:','anybody can use it and change it, if they say who made it.')])
h('Until then')
p('Charts and metrics can move into the Library with the service as it is, and so can TrainerDay, Strava and Tredict. Workouts, plans and courses can be given as files from the start, and shared with everyone when the service is ready.')
h('Still to settle')
rules([
('Should a checked thing stay checked?','A new version would lose its tick until somebody looks. That’s safer, and more work.'),
('What TrainerDay and Strava allow.','How long what they send can be kept, and whether it can be passed on. We’ve assumed that it can’t: what came from them can’t be shared through us.'),
('How much to show of who made it.','A name they choose, and nothing more.')])


ch('train',A,'The workout and the ride','A workout that fits you, and that changes while you ride. It can be read from two metres away.','research')
now('Five sidebar sections, and the view that has changed least. A device is a radio, so which one power comes from is chosen by radio, and forgotten when GC closes.')
h('Something that fits')
pic('t2-pick','60 minutes, and VO2max. Three versions, each with how hard it is likely to feel, and what it does to the week')
rules([('Say how long you’ve got and what you want.','It builds three from your CP, your W′, and how the last few felt.'),('Sure of it, about right, or a stretch.','You choose, and you can change any of them.'),('It looks at the week.','With a brick on Saturday, it won’t offer you anything too long.')])
h('What is planned')
pic('train-pick','It opens on what is planned')
rules([('What is planned comes first,','then favourites and what you used lately. <i>Just ride</i> is always there.'),('Not quite right today?','Easier, harder, shorter and longer are beside it, each with its load.'),('Lowest W′bal','says if you can finish it.'),('Ready to ride','lists what is measured, live, with the sensor it comes from.')])
h('Sensors')
pic('train-sens','Turn the pedals, and see which numbers move')
rules([('Listed by what they measure,','and not by radio.'),('Best one found','is where it starts. You can choose, for each reading, and it is remembered.'),('If one drops out it moves to the next,','and says so. Nothing stops.'),('One list,','shown here and in Settings.')])
h('During')
pic('train-ride','What to hold, how long is left, and what is next')
rules([('The two numbers that matter are the largest.','The rest are in a row beneath.'),('What you see is a dashboard,','and you can change it. <a href="#riding">How that works</a>.'),('Large controls,','for wet hands. Ending a ride takes two presses.'),('Trainer holds it, or you do.','One button changes it.')])
pics(('train-video','A film','With tiles round the edges'),('train-drop','A sensor drops out','It says what happened, and what it is using now'))
h('It changes while you ride')
pics(('t2-adapt','It eases before you fail','Under target with cadence falling, so it went to 95% and said so. One press puts it back'),('t2-pace','Ride a pacing plan','On the trainer, with last time’s rider 57 seconds back'))
pic('t2-heat','Hold something else: heart rate, or core temperature for heat work, with power left to follow')
rules([('It tells you, every time.','What it did, why, and one press to undo it.'),('It eases. It doesn’t stop you.','Finishing a little easier beats not finishing.'),('You can turn it off.','Then it is the workout as written.')])
h('After')
pic('train-after','Saved, and it counts as the one that was planned')
p('One press for how hard it felt. What you held in each step, against what was asked, and the depth W′bal reached.')
p('Changing a workout is its own app: <a href="#workout-editor">Workout editor</a>.')
uses('LiveNumber','RideControls','SensorRow','EffortField','EffortShape')

h('Take it outside')
pic('tr-out','The same job, for a person and not for a trainer')
rules([('Choose how it talks:','power, heart rate, or how it feels. Each is a range.'),('The words are yours to change,','and they’re what you see on the road.'),('It says what you lose, and what you gain,','so you can choose which to do today.'),('On the head unit, the watch or the phone.','When you get back, it knows which one this was.')])
h('Is it getting easier?')
pic('tr-every','Every time you’ve done it. More power, for fewer beats')
p('When it feels like a 6 out of 10, it offers you the next one up.')
h('Needed before it is built')
rules(['The rules for easing off and adding, and their limits.','“Likely to feel 7”, checked against real ratings.','Many more workouts, and where they come from.','What a trainer does when its target moves often.'])

ch('riding',A,'Dashboard: while you ride','The same grid and tiles as any dashboard, with live numbers in them. It fits the window, it can be read from the bike, and it can sit on top of a film.','drawn')
pic('train-ride','The <i>Workout</i> perspective, with <i>Numbers</i> picked')
now('Three pages that are nearly the same, for a workout, a slope and a map. Charts flow across them like words on a line, so changing one can move the rest. Each number is a whole chart. Numbers over a film come from a file that you edit by hand.')
h('How it differs from other dashboards')
tab(['','Any dashboard','While you ride'],[['<b>Room</b>','It can scroll','It always fits the window'],['<b>Text</b>','Keeps its size','Grows with its tile, to be read from two metres'],['<b>Changing it</b>','At any time','Before you start, or when you pause. A wet hand can’t move a tile'],['<b>A film</b>','Doesn’t have one','In a tile, or behind them all']])
h('What always stays')
rules([('What to hold,','how close you are, how long is left, and what comes next: one row, under the tiles.'),('The buttons:','easier, harder, pause, and who holds the power.'),('A warning when a sensor drops out.','It comes in above the tiles.'),('None of them is a tile,','so none can be lost.')])
h('The kind of ride is the perspective')
pics(('train-graph','Workout, Steps','The last few minutes and the next few'),('train-route','Route, Climb','The road ahead, how steep it is, and where you were last time'))
rules([('Three come with it:','Workout, Route and Film. As in Activities, its name is first in the row, and its tabs follow.'),('It chooses itself.','Start a route and Route comes up. You can change which one opens for what, or switch while you ride.'),('Each tab is a dashboard.','Workout has Numbers and Steps. Route has Climb and Numbers. Film has On the road, Steps and Clean.'),('Make your own,','a dashboard or a <a href="#sets">perspective</a>. The ones that came with it can be put back as they were.')])
rules([('Every number sits on the bottom of its tile,','with its name at the top, so a row of them reads as a line. Tiles of one size have numbers of one size.')])
h('Over a film')
pic('train-climb','<i>On the road</i>. The road ahead came in by itself, as the climb began')
rules([('Tiles go round the edges.','The middle stays clear, so you can see where you are going.'),('A tile can come in only when it matters:','the road ahead on a climb, W′bal when less than half is left, the time in the last 30 seconds.'),('It works over another app too.','The film is then whatever you are watching, and the tiles stay on top.')])
h('Changing one')
pics(('train-dash','Add, name and choose','Press a tile to add it. It goes where there is room'),('train-over','Over a film','The striped part is kept clear'))
rules([('Drag a tile to move it,','and its corner to change its size. The arrow keys do the same.'),('The ones underneath move over.','They only shrink when they have to. If there is no room, it says so and nothing changes.'),('Any number tile can show any of 23 numbers.','Heart rate, W′bal, time to go, and so on.'),('It shows a real ride while you change it,','so you can see what will fit.'),('Undo','goes back through all of it.')])
note('<b>Not drawn yet:</b> smoothing a number over a few seconds, choosing which film, and keeping a dashboard in the <a href="#library">Library</a> to share.')
note('<b>For the code.</b> Moving today’s tiled pages to the page that Overview is built on is already in the charting plan, as M11. Tiles over a film also need the film to be drawn in the same scene as the charts, and the plan has no step for that yet.')
uses('LiveNumber','RideControls','ChartTile','RouteMap')

ch('settings','The whole app','Settings and your details','Pages of the app and not a window. Every change is made at once, and can be undone.','drawn')
pic('set-app','The app’s settings. A search box finds any of them')
now('A window with seven sections and a second for the athlete, with tabs three deep. Closing it throws your changes away without asking.')
rules([('The app’s settings','are at the foot of the rail: general, appearance, activities, training indoors, files and links.'),('The athlete’s','are in <a href="#v-you">You</a>: weight and heart, zones, finding intervals, fitness and fatigue, accounts, watched folders, backup.'),('No jargon that can be avoided,','and a line of help where a choice matters.'),('Metrics are worked out again after a pause,','once, with a line that says so.')])
h('Appearance')
pic('set-look','A theme, a font, a size, and movement. You see each as you choose it')
rules([('A theme is the page, text and series colours.','The rest is worked out from them.'),('Zone and trace colours are yours.','Changing the theme leaves them alone.')])
h('Your data is yours')
rules([('Put one back.','A copy is made every week. You can look at one before you use it, and take back one activity or all of it.'),('Take it with you.','Every file as it came, and everything you’ve added, in formats that other apps can read.'),('Your calendar.','Your sessions go out to it. If you let it, the times you’re busy come in, and the plan keeps clear of them.')])
h('Zones')
pic('set-zones','A step for each time your numbers changed')
rules([('Each set holds from its day until the next,','so old activities keep the numbers you had then.'),('It offers a new CP','when your rides suggest one, and says what it comes from. It never puts it in by itself.')])
rules([('How many there are, and their names,','are yours.'),('It can fill in the years that have none,','from your best efforts then, and it says that they’re estimates.')])
pics(('set-aero','Aero','A CdA for each position and kit, with its history. They are all true at once, and one is the usual one'),('set-accounts','Accounts','What is up to date, and what needs you'))
uses('PropertyList','Switch','DropDown','Segmented','NumberField','RowActions')

ch('activity-editor',A,'Activity editor','The recording itself. What looks wrong with it, and everything you can do about it, in one place.','drawn')
pic('act-editor','Press a spike in the picture and the table goes there. Everything you can change is on the right')
now('The editor is a table called <i>Raw Data</i>, in a tab inside a chart called <i>Data</i>. The 21 fixes are in the Edit menu, Split and Combine are in the Activity menu, and to do one to many rides you go to Batch Processing. Each opens a window over the top, and none shows what it would do.')
rules([('What looks wrong comes first.','It looks as soon as you open it, for what <i>Anomalies</i> finds today. Press one to see it, or fix them all.'),('Then everything you can change,','in plain groups, with a box to find it. The Edit menu goes.'),('Picture, table and list go together.','Press or drag in one, and the others follow.'),('Type in a cell','to change a second. Drag along the picture to change a stretch: smooth it, set it to nothing, copy it, or keep it as an interval.'),('Nothing is saved until you say.','Undo steps back, and <i>As it was recorded</i> puts it all back.'),('⋯ on any activity comes here too:','<i>Fix the data</i>, and <i>Split or combine</i>.')])
h('One fix, before you do it')
pic('act-editor-fix','Power spikes. It has found them, and says what taking them out would do to your numbers')
rules([('It shows what it found,','and that changes as you change the settings.'),('It says what would happen to your numbers.','Here the best 5 seconds goes from 737 W to 302 W.'),('It says when there is nothing to do,','in place of running and changing nothing.'),('Do it by itself:','never, when imported, or when saved. That is in the settings today, away from the fix.'),('On others too','ticks more activities in the sidebar. That takes the place of Batch Processing.')])
h('Split and combine')
pic('act-editor-split','It starts at the longest stop. Drag to move the cut')
h('Where each one goes','All 21 are kept, and so is what they work out. Only the words and the place change.')
tab(['In the Edit menu','In the editor','Group'],[
['Fix Power Spikes','Power spikes','Put right'],['Fix Gaps in Recording','Gaps in the recording','Put right'],['Fix HR Spikes','Heart rate spikes','Put right'],['Fix Elevation errors','Elevation','Put right'],['Fix GPS errors','GPS','Put right'],['Fix Speed from Distance','Speed, from distance','Put right'],['Fix freewheeling power/cadence','Freewheeling','Put right'],['Fix Running Cadence','Running cadence','Put right'],['Fix Lap Swim from Length Data','Pool lengths','Put right'],['Fix SmO2 and/or tHb Anomaly','SmO2 and tHb','Put right'],
['Adjust Power Values','Power, up or down','Turn up or down'],['Adjust Torque Values','Torque, up or down','Turn up or down'],
['Estimate Power Values','Power, from speed and hills','Work out what is missing'],['Estimate Running Power','Running power','Work out what is missing'],['Estimate Distance Values','Distance, from GPS','Work out what is missing'],['Estimate Headwind Values','Headwind','Work out what is missing'],['Add Torque Values','Torque, from power and cadence','Work out what is missing'],
['Set SmO2/tHb from Speed and Cadence','SmO2 and tHb, sent as cadence and speed','Move to the right column'],['Set XData.CdA from HR','CdA, sent as heart rate','Move to the right column'],
['Filter R-R Outliers','Heartbeats, for variability','Put right'],['Snippet export','Goes with the other ways to get an activity out. It is not a fix','<a href="#gaps">Missing</a>'],['Your Python fixes','By their own names','Yours']])
tab(['Also today','In the editor'],[['Split activity, Combine activities, in the Activity menu','<i>Cut and join</i>. Trimming the ends is new'],['Save, undo and redo, Find, Anomalies, XData, on the toolbar','Along the top, above the table, and under <i>Columns</i>'],['Cut, copy, paste, Paste Special, insert and delete, on a right-click','The same keys and the same right-click. Paste asks which columns in a panel']])
note('Not drawn yet: combining two recordings, extra data such as pool lengths, and what the picture shows for a run or a swim.')
uses('Table','PropertyList','Tabs','SearchField','NumberField','Notice','Toast')

ch('workout-editor',A,'Workout editor','Make a workout, or change one. Pull the picture about, change the words, or type it.','drawn')
pic('train-edit','The steps are at the right, and your workouts stay at the left. The picture and the words are the same workout')
now('An editor in Train with a toolbar of 13 buttons, where you choose to draw or to select before you do either. A separate Workout Creator, in the Tools menu, asks for rows of minutes and watts.')
rules([('Three ways, always in step.','Drag the picture, change a number in the steps, or type the shorthand.'),('Add a piece, not a point.','Steady, ramp, repeats, over and under, sprints, rest. Then change it.'),('Change one, change them all.','The six repeats are one step, done six times.'),('It says if you can do it.','W′bal is drawn as you work, with how low it gets and when. A part you couldn’t finish turns red.'),('Follows your CP, or fixed watts.','That is what choosing MRC or ERG means today.'),('Words to show','when a step starts.'),('<i>Keep as a new one</i>','leaves the first as it was. For a planned session, the change is for that day only.')])
h('Typing it')
pic('train-typed','The shorthand GC has now, with room for sets and words')
h('Where each part goes')
tab(['Today','In GC4'],[['New, as ERG or MRC','Add a workout, in the sidebar. <i>Follows your CP</i> or <i>Fixed watts</i>'],['Save, Save As','Done, and Keep as a new one. To a file, erg, mrc or zwo, from ⋯'],['Undo, Redo','Undo, and Redo from ⋯. Ctrl+Z and Ctrl+Y'],['Draw and Select','Gone. Press a step to pick it, and drag past the end to add one'],['Cut, Copy, Paste','The same keys. <i>Another</i> makes a copy'],['Properties, the code','<i>Typed</i>'],['Zoom in and out','The same, with <i>Fit</i>'],['IF, TSS and the lowest W′bal','Under the picture, with what they mean for you'],['Workout Creator: absolute, relative','Fixed watts, follows your CP'],['Workout Creator: gradient','<i>Use distance and hills</i>, from ⋯. Not drawn'],['Workout Creator: from the activity you picked','<i>Start from a ride you did</i>, from ⋯. Not drawn']])
uses('EffortField','NumberField','Segmented','Tabs')

ch('data',A,'Import, and the rest','Getting data in, and three jobs that were windows.','drawn')
p('What came in, doing something to several at once, and getting back what you deleted are in <a href="#happened">What happened</a>.')
p('These are put together from the parts, to show that the parts are enough. They work the same way: what it found, what it would do, and one button.')
for c in ['ScreenImport','ScreenFixData','ScreenCalculator','ScreenAthletes']: comp(c)
