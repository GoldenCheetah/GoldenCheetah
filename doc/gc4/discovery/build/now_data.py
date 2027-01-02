# what has been answered since the use cases were first read against the design (2 January 2027)
# requirement: new state | chapter | what does it
R='''
first-day#1|d|settings|Zones can fill in the years that have no numbers.
first-day#3|d|hello|The first ten minutes, started with <i>Nowhere yet</i>.
first-day#4|d|hello|It says your weight is missing, and leaves W/kg empty.
time-i-have#0|d|you-week|Each day has a room, a kind, and how firm it is.
time-i-have#1|p|you-week|The plan goes round your days. Adapt, in Load, still knows only the week.
time-i-have#3|d|you-week|Keep some time back, by dates.
move-computer#1|d|settings|Put one back.
move-computer#2|d|settings|It shows what would change before it does anything.
how-stretch-went#4|p|coach-talk|What you learned is kept after an event. It isn’t yet offered with a phase.
enter-the-race#2|p|library|One list of courses now. Only the bike leg uses one.
race-day-plan#0|p|event|Pace the bike opens it. It doesn’t bring the event’s own course yet.
race-day-plan#3|d|event|Put it on my head unit, or print it on one page.
how-did-race-go#1|p|event|Afterwards sets how it went beside what you said. The times for each part aren’t there.
how-did-race-go#2|d|event|Afterwards has a line for each demand.
how-did-race-go#3|p|coach-talk|It keeps what you learned. Nothing shows it coming back.
race-moved#1|d|event|Move it, or drop it. The coach says what it does to the plan first.
all-my-races#0|d|event|Every one you’ve done, in Afterwards.
all-my-races#1|d|event|With the result, and how you felt about it.
change-this-week#2|d|calendar|The coach says so, and offers a way out.
change-this-week#3|d|you-week|Your days off, and the time you’ve kept.
was-it-the-session#0|d|happened|What came in says what it matched, and you can say that’s wrong.
was-it-the-session#1|d|happened|Each step asked, beside what you did.
take-it-outside#0|d|train|Outside: the head unit, the watch or the phone.
take-it-outside#1|d|train|Power, heart rate or how it feels, each as a range.
swap-session#3|d|calendar|What it’s for is a line of its own.
do-a-test#1|p|happened|You can say it was a test. It doesn’t do it by itself.
morning-check#0|d|home|Three rows of circles along the foot of Home.
plan-from-others#0|d|library|Plans, a tab of its own.
plan-from-others#1|d|library|Its weeks, its hours, and who it’s from.
plan-from-others#2|p|library|It’s cut to fit the weeks before your event. You can’t choose another day.
plan-from-others#3|d|sharing|Curated, in Plans. Somebody still has to write them.
is-it-enough#2|d|the-deal|The most you’ve held is beside the next four weeks.
my-records#1|d|abilities|Bests, with the day and the ride.
my-records#2|d|abilities|Bests, by distance.
false-best#2|p|abilities|You can strike out a glitch. A true ride that shouldn’t count is the same press.
ride-in#1|d|happened|The same ride from two places is one ride.
ten-years#0|p|happened|Choose several. There’s no <i>all of these</i> yet.
ten-years#1|d|happened|Choose several, then change a detail.
ten-years#2|d|happened|Choose several. What you delete is kept for 30 days.
get-out#0|d|happened|Send it to somebody, or save it as a file.
get-out#1|d|happened|Choose several, then save them as files.
get-out#2|d|happened|Send it to somebody.
get-out#3|d|settings|Take it with you: every metric, as a table.
mark-test#0|p|happened|The whole activity can be. One interval can’t.
my-climb#0|p|library|Make one from a ride. There’s no way from an interval.
my-climb#2|d|library|Every time you’ve been up it.
tidy-segments#0|p|library|They’re with your courses. Renaming and removing aren’t drawn.
shoe-miles#0|d|kit|Each thing you own, with its distance.
shoe-miles#1|d|happened|The usual ones are filled in. One press changes it.
shoe-miles#3|d|kit|Look after it says what’s due.
run-session#3|d|happened|The same for any sport.
take-outside#0|d|train|Outside.
take-outside#1|d|happened|Step by step, indoors or out.
harder-again#0|d|train|Every time you’ve done it.
race-road-home#0|d|library|One list of courses.
road-from-ride#0|d|library|Make one from a ride.
every-time#1|p|library|Every time is there. Home and outside aren’t kept apart.
meters-differ#0|p|kit|The meter is one of your things, and it’s compared with the other. Each activity doesn’t say which.
what-i-rode#0|d|happened|What you used.
practise-plan#0|d|train|Ride a pacing plan.
practise-plan#1|d|train|With your last time beside you.
trust-number#1|d|happened|Press a number, and it says what it rests on.
by-hand#2|p|library|Session RPE is there as a chart. It is not said that a typed-in session gets a load.
'''
REQ={l.split('|')[0]:tuple(l.split('|')[1:]) for l in R.strip().split('\n')}
# functions that a new page covers, by the start of their name
FN={'in':['Attach pictures to an activity','Drop pictures on an activity','Delete many activities at once','Export many activities to a folder','Set one detail on many','Export an activity to a file','Export every metric of every activity','Keep deleted activities in a backup','Limit the solver'][:8]+['Make a route from a ride you did','Ride any GPX or GC activity file','Say what a phase is for','Send an activity to','Upload the open activity','Send the activity you are looking at','Choose which body measures','Send done activities to your online calendar'],
 'partly':['Write an activity as','Describe a plan','Mark an interval as a test','Import or export a perspective']}
GAP={'An event and how it went':'<a href="#event">Event</a>, Afterwards','One list of courses':'<a href="#library">Library</a>, Courses','A recording and the plan it was for':'<a href="#happened">What came in</a>','Getting activities out':'<a href="#happened">Choose several</a>, and <a href="#settings">Take it with you</a>','Doing one thing to many':'<a href="#happened">Choose several</a>','Segments':'<a href="#library">Library</a>, with your courses','Your own zones':'<a href="#settings">Zones</a>','Putting a backup back':'<a href="#settings">Backup</a>, Put one back','How you feel, in one tap':'<a href="#home">Home</a>, and <a href="#phone">the phone</a>','Plans in the Library':'<a href="#library">Library</a>, Plans','Time off':'<a href="#you-week">Your week</a>, Keep some time back','A session on your watch':'<a href="#train">Train</a>, Outside. It still needs a service that takes it','Kit that adds itself up':'<a href="#kit">Bikes, shoes and sensors</a>','What each day asks for, and what you have done':'<a href="#happened">What happened</a>, press a number','Marking a test':'<a href="#happened">What happened</a>, for a whole activity'}
