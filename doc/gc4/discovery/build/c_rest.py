from lib import *
def cut(s,a,b=None):
    i=s.index('## '+a); j=s.index('## '+b) if b else len(s); return s[i:j]
B='Charts'
K='Apps'
ch('dash',K,'Dashboard','An app whose job is to hold tiles, so you can see how things stand at a glance. A tile can hold a chart. GC calls it an Overview.','part')
board('Overview2','The Overview in Trends. The first row are small tiles, and the rest are larger.','A dashboard')
now('Tiles shuffled about to fill the space while you dragged one. The charting branch has already changed that.')
h('A dashboard is not a chart')
tab(['','A chart','A dashboard'],[['<b>What it is for</b>','One question, in depth','Many answers, at a glance'],['<b>What you do</b>','Point, pin, pick a part, zoom','Read it, then open the one that stands out'],['<b>Room</b>','The whole page','Shared, so each tile says less'],['<b>Who arranges it</b>','The chart does','You do'],['<b>What it follows</b>','What is picked in the sidebar','The same, for every tile at once']])
h('Where they are')
rules([('In Activities and Trends,','as a tab in a <a href="#sets">perspective</a>. You can have as many as you like.'),('Each tile follows what is picked in the sidebar,','with its own dates or filter if you give it one.'),('Today isn’t a dashboard.','It says what to do, and you don’t arrange it. An Overview is for looking further.'),('The page of athletes','is made in the same way, with a card for each.')])
p('How tiles are arranged, how they move, what each kind says and how it’s set up are the same everywhere, so they’re in the <a href="#tiles">design system</a>.')
note('<b>Built:</b> the grid, dragging, sizing, stacks, tidying, filling the page, comparing, and the rounded look. <b>Not built:</b> the design of what is inside each tile, the controls, and the settings beside the page.')

Q='Analytic applications'
ch('critical-power',Q,'Critical Power','What your efforts say you can hold, what that rests on, and how well it fits.','next')
pic('cp','Drag the time in the sentence, and it says the power for that')
now('39 saved settings, results in a panel over the chart, and a solver in a dialog that is easy to miss.')
tab(['Part','What it does'],[['The sentence','CP, W′, and the power for a time you drag. For one activity: where it came closest to your best'],['Data, Model','2 parameter, 3 parameter, Extended, or none'],['Fitted to','Bests, tests, or exhaustion'],['The plot','Your bests, the model, the efforts it is fitted to (filled), others (open), and tests (diamonds). Point at one for its ride and date'],['Look at','Where the envelope looks for its efforts. Drag an end. It takes the place of eight number boxes'],['How well it fits','In a word: well (CV under 3%), fairly well (3 to 6%), not well. These limits are a guess'],['Next to what you use','Your zones, this, and the percentile. Neither replaces the other without you']])
p('Nothing lies over the plot. Until a sentence you can drag can be built, the numbers go on a line of their own, between the legend and the plot, with how well the model fits at its right. Every chart with a model on it does the same: it’s <code>ModelLine</code> in the <a href="#values">design system</a>.')
h('The model is a choice','Each answers a different question, and the screen says which.')
pic('cp-ext','The same bests, with the Extended model and Power Profile behind it')
rules([('2 parameter:','about 2 to 20 minutes, and nothing about sprints [[monod]].'),('3 parameter:','adds P-max, from your best second [[morton]].'),('Extended:','up to hours, if there is an effort over 4000 seconds. If not, it says so.'),('Envelope or least squares:','the first believes your best was all you had. The second doesn’t, and needs more efforts.')])
tab(['One athlete, the same 90 days','CP','W′','Power for 20 min'],[['cp + w/t, 8 efforts from 3 to 20 minutes','<b>271.7 W</b> ± 11','<b>22.25 kJ</b> ± 4.1','290.3 W'],['The same, with easy days, 12 efforts','268.7','20.36','285.7'],['The same, out to 40 minutes, 9 efforts','267.3','23.49','286.9'],['a · t<sup>−b</sup>, a power law','has none','has none','281.8']])
p('Four sensible choices are 9 W apart, or 3%. A good block of training may add 2 to 5%. So a change of model can look like a season’s work, and the doubt is part of the answer.')
h('Exhaustion is evidence too')
pic('cp-exh','Rides you emptied yourself on')
p('Mark the moment you were done, on any ride. It looks for the CP, W′ and tau that leave W′bal at 500 J at every mark, which is about as empty as riders get. It is the only one of the three that shows how fast W′ comes back.')
h('One activity against your best')
pic('cp-ride','Where this ride came closest, and how close')
h('The 39 settings')
tab(['Where they go','How many','Which'],[['On the screen','16','Data, model, tests, zones, Power Profile, best efforts, percent, and the eight ends of <i>Look at</i>'],['In the panel','13','How it is fitted, CP falling in long efforts, dates, filter, time axis, this activity'],['Follow from what is shown','2','Difference, and difference in percent, while comparing'],['Gone','8','<code>variant</code>, <code>season</code>, Power Index, sustained efforts, grid, both heat settings, shaded intervals. Centile for this activity goes too, though its setting stays']])

ch('aerolab',Q,'Aerolab','Which position is faster? Virtual elevation, by Robert Chung’s method, with the controls on the screen and the picture following your hand.','research')
pic('aero-laps','Eight laps of a loop: four on the hoods, four on the bars')
now('The same sums, with sliders under a plot, and limits that act without a word.')
note('<b>There is one new Aerolab, and this is it.</b> The charting work only moves today’s onto the new engine.')
h('Where it is')
rules([('In Aero, it does everything.','Every ride that has runs in it, with their setups, and your courses for Pacing.'),('On a ride’s own Aerolab tab,','it is the same app, for that ride. A ride with no laps is judged by its recorded elevation, as today.'),('You can still just type a CdA and a Crr.','That is <i>What if?</i>, and the line follows.')])
h('The result')
rules([('Each lap has to end at the height it began [[chung]],','so you need no hills and no altimeter.'),('Two setups in one ride:','a CdA for each, and one Crr. It is linear, so it follows your hand.'),('It leads with the difference.','Both setups share the same error, so it cancels. The bars save 1:26 over 40 km at 250 W, and 1:43 with the odd lap left out.'),('It names the lap to doubt,','says what it might be, and offers to leave it out. It never does so by itself.'),('Keep this result','with the ride, and with the setup in your details. Ctrl+S saves the ride.')])
tab(['A ride made with known answers','Hoods','Bars','Crr','The bars are better by'],[['What it was made with','0.312','0.287','0.0046','<b>0.025</b>'],['All 8 laps','0.305','0.284','0.0051','0.021'],['Lap 6 left out','0.302','0.277','0.0054','<b>0.025</b> ± 0.004'],['By recorded elevation, lap 6 left out','0.320','0.294','0.0039','0.026 ± 0.006']])
p('Each CdA is out by 0.010, as Crr took up the error. The difference is right.')
h('Not only airfields')
pics(('aero-oab','Out and back, in wind','Each trip comes back to the same height. The heading is from GPS'),('aero-track','On a track','Flat, with no wind, and lean in the turns'))
pics(('aero-tyres','Tyres','Turn it round: one CdA, and a Crr for each'),('aero-road','A road ride','No laps, so it is judged by recorded elevation, and the doubt is larger'))
pics(('aero-leave','Lap 6 left out','The answer moves, and says why'),('aero-take','What would it take?','Drag the time, and it finds the CdA or the power'))
h('The runs')
pics(('aero2-tests','Runs','Each has a setup, notes, and what you wanted to find out'),('aero2-gates','Finding the laps','From your lap button, a point, two points, or out and back. It shows how far apart your marks really were'))
h('Any day against any other')
pics(('aero2-cmp','Compare','Any run from any day, with its doubt. Most gaps between days are too close to call, and it says so'),('aero2-data','Data','Every lap, and where each number came from'))
h('The coach')
rules([('It says what came out,','and if a lap doesn’t fit, it offers to leave that lap out.'),('It helps you plan the next test.','Four laps of one, four of the other, and then the first again. If the two lots of the first don’t agree, the wind changed and not your position. GitHub issue #3561 asks for this.')])
h('What the sums must keep')
rules([('Known faults are fixed.','Stopping no longer loses height, and a strong tailwind now helps.'),('A new ride starts from 97.5% efficiency,','and not 100%. Saved rides keep their own.'),('The tags are the same,','so the release before can open a ride saved here.')])
h('Needed before it is built')
rules(['How laps are found in GPS that wanders.','How doubt adds up over days, tyres and weather.','What to do when two results used a different efficiency.','Real rides with laps to try it on.'])

ch('pacing',Q,'Pacing','What is the fastest way round this course, with these legs, in this wind?','drawn')
pic('pace','24 km in the Lakes, with 260 m of climbing')
now('Nothing. People use other programs, or guess.')
rules([('It uses what the others found:','CP and W′ from your zones, and the CdA of a setup you tested.'),('Spend on the climbs, and get it back.','390 W up climb 2, then ease. It finds 59 seconds over riding steadily with the same legs.'),('The tank','is W′bal along the road [[skiba12]]. It never goes under the 3 kJ you kept.'),('Draw on the bars','to fix a part, and it works the rest out round you.'),('How much can go wrong:','if your legs are more than 1.5% down on the day, the fastest plan falls apart. What you keep back is the price of insurance.')])
pics(('pace-few','A plan you can remember','A handful of numbers in place of 120: 42:47, against 42:24'),('pace-road','Plan again from here','9.2 kJ left, where the plan had 14.0. It works out the rest from that'))
h('How it is found')
rules([('Speed every 20 m,','from power against drag, rolling and slope, with the wind by heading [[martin]].'),('Corners:','√(grip · g · radius), with braking before and getting back up to speed after. The grip is a guess for now.'),('The search:','dynamic programming over distance and what is left of W′, then a local search over 120 powers. A general solver found 31 seconds where 50 could be had.')])
pic('pace-int','The same course, with the integral form of W′bal. It is half a minute faster, but only if W′ comes back above CP')
note('Nothing here has been compared with a real ride. That comes before anyone races on it, and so does a build plan.')

D='The design system'
F='Future directions'
ch('home-thinks',F,'What Home thinks','Is it working? Am I ready? What should I change? The most useful part of the design, and the least proved.','research')
pic('home-decide','Two checks have come in short, and she is coping. So there is room for one addition')
h('How it judges','In this order. The first that applies is the answer.')
txt('<ol class="x-ol"><li>Are you well?</li><li>Did the training happen? If not, fix the week. Never cram.</li><li>Can you keep it up? If not, do less, even when results are good.</li><li>Are you still enjoying it? If not, change the training before the numbers.</li><li>Was the test fair and clear? If not, “can’t tell yet”.</li><li>Are you where you should be by now? Then change nothing.</li><li>Is there time to close the gap? If not, change the target.</li><li>Otherwise one change, with a date to judge it, <a href="#sci-defaults">about six weeks out</a>.</li></ol>')
rules([('“Change nothing” and “do less”','are two of the most useful things it can say, and are real answers.'),('One change,','and everything else stays. Change five things and you never learn which one worked.'),('It has to be possible.','“I haven’t the time” brings a smaller offer, or a new target.'),('“Can’t tell yet” will be common.','One test before and one after can only show a change of about 7%. A good block may add 2 to 5%.'),('It keeps a record','of what it said and what you chose, so it can be shown to have been wrong.')])
pic('home-down','Run down. It takes “I feel fine” for an answer')
h('What has to be proved','Each part goes in only when its research holds up.')
tab(['Question','How we would find out','Good enough when','Until then it says'],[['<b>How does a test become a finish time?</b> A bike leg needs course, weight, drag, and how much of CP is held for hours. A triathlon adds three errors','The simplest model for each. Predict past events from the tests before them. Compare with a dull guess, such as last year’s time','It beats the dull guess, and its usual error is smaller than the gap it shows','Can’t tell yet, with the tests themselves'],['<b>How much rehearsal is enough?</b>','Published work first. Then what athletes rehearsed, against how their day went','It would have warned before bad days, and not before most good ones','60 g an hour, and it asks for 75'],['<b>When should it speak?</b> Skips, days off, run down','Replay past seasons day by day, using only what was known then','It speaks a few times a season, and is mostly right','The guesses, marked as guesses'],['<b>What is a session for?</b>','Check the cut-offs against training studies','Coaches agree, on workouts chosen beforehand','What you said it was for']])
note('This rests on very few athletes so far, and the limits are guesses. The first question can fail. Then there is no gap chart, and your tests are shown as they were.')
h('Deeper ideas','Kept, and none of them on Home itself, or it would be busy again.')
rules([('Setting a target.','Say what is realistic from where you are, using your own history first, and help you choose.'),('What to watch.','Three to five measures follow from the target. Each is on course, behind or not tested.'),('Where a demand can be practised:','at home, at home with some effort, or only by going there. Trips are raised months ahead.'),('A change as a trial,','with an end, a way back, and an agreed sign to stop early.'),('The biggest things first:','training often enough and long enough, then hard work, then how the two are mixed, then the finer points.'),('Phases counted back from the event,','and redrawn after a missed month. They say what matters now, and promise nothing.'),('Your body, in two questions.','Is it changing, over months: CP, heart rate at a steady power? Is it coping, over days: resting heart rate and HRV, beside how you feel?'),('Noticing a rut.','Same weeks, same results. It speaks a few times a season, and accepts “I like it this way”.'),('Coaching knowledge as rules,','running both ways: back from what went wrong, and forward from today’s habits. Every link says where it came from.'),('Whether the numbers can be trusted,','before any verdict. A new athlete starts with a CP of 250 W that nobody chose.'),('The story of the day,','afterwards. It is the first question for the next event.')])

ch('be-ready',F,'Be ready, and Speed','Two more questions on the same frame.','idea')
h('What load gets me there by this date?')
board('OneReady','Change a number in the sentence, press one to have it worked out, or pull down a week. An early drawing, with another athlete.','Be ready')
rules([('Load’s own model, asked as a question.','Click the date instead, and it says when you would be ready.'),('Fitted to your tests:','here, 1.10 W for each point of fitness, less 0.55 for each of fatigue.'),('It can say no.','281 W by 22 February means building 10.3% a week, and the limit is 6%. So aim lower, take longer, or allow more.'),('It is about load, and says so.','It is not the same as being ready for the day.')])
h('What is speed made of?')
board('OneSay','Every mix of power and drag, and the speed it gives. Your rides are the dots.','Speed')
rules([('Lines of equal speed make the trade plain:','from here, 10 W or 0.010 of CdA.'),('It is the test for the frame.','Its numbers, rule, evidence and sentence fit on one page.')])
h('How far to trust a forecast')
board('Trust','Pull the slider. It is drawn for Fitness, because that can be forecast today. It would be worth more for a finish time, once there is a tested model.','How sure is a forecast')
rules([('Measured is solid, planned is dashed, predicted is a band,','and “can’t say” is left empty, with the reason.'),('Twenty dots','in place of a percentage. Here, about 6 chances in 20.'),('Has it been right before?','Forecasts have to be saved when they are made, or there is never a record to show.'),('A model that always rewards more load','has to stop at loads you have held.')])

ch('chart-ideas',F,'Ideas for charts','None of this is planned. It is here because some of it affects what is built now, such as how charts share a selection.','idea')
board('Tomorrow','Six of them, and most of it works: pull a slider, draw a box, or move through the season.','Ideas for charts')
tab(['Idea','What it does','What GC has now'],[['<b>Find efforts like this</b>','Pick an interval, and it finds others by length and power, without GPS. “Heart rate ended higher than in 9 of 13 earlier repeats”','GPS segments, and Compare for what you pick'],['<b>When in the ride was that?</b>','Draw a box round dots in a scatter, and the ride and every other chart light up at those moments','Intervals show on every chart, but a box stays on its own'],['<b>Ask the chart</b>','“Why did my fitness dip in autumn?” The answer is marked on your own data: nine days ill, then a taper','Nothing found'],['<b>Travel through the season</b>','One slider, and every chart is drawn as it was then, with nothing to set up','Compare, for dates you choose'],['<b>What if I rode more?</b>','Pull the weekly load, and see where race day would land. By load alone','Planned rides are projected'],['<b>Show what we don’t know</b>','The power curve widens where you have no recent effort','A scatter has a standard error. The curve has none'],['<b>Targets on any chart</b>','What the event asks for, drawn on the date it is needed, with the gap in view. Never for Fitness or Form','Events store targets, and no chart shows them'],['<b>Why believe it?</b>','Behind any forecast: has it been right, what changed it, what it rests on, and where the doubt comes from','Nothing']])
ch('own-apps',F,'Apps anyone can write','Today anyone can write a chart, and share it. This would do the same for questions.','idea')
board('AppOne','Four subjects on one frame and one solver. Change the subject at the top right. An early drawing, with another athlete.','One frame, any question')
rules([('Four short parts, and not a program:','the numbers, the rule, your rides, and what counts as good.'),('Type a rule, and a letter it doesn’t know becomes a number to work out.','If your rides can’t settle that many, it says so.'),('Describe it, and have it written.','“I fade at the end of long rides. When does it start?” An assistant fills in the four parts, and you can read and change all of them.'),('GC checks it and runs it,','so the answer comes from your data, and is the same each time.'),('Your rides stay on your computer','unless you agree to share them, and an application works without the assistant once it is made.')])
h('Needed first')
rules(['The four parts have to be right before anything can write them, as they would need support for ever.','Whether a formula can keep up with dragging, on a long ride. Measure this first.','Cost, accounts, privacy, and which assistants.'])

H='Getting there'
ch('order',H,'The order of work','A step at a time, behind a switch, and each step leaves GC working. There are no dates.','ref')
h('Charts','Under way, on the charting branch. The M numbers are the steps of its plan. The U numbers are this one’s.')
tab(['Step','What','State'],[['M1 to M9a','The engine, User Charts, Overview, compare, Trends, histogram, scatter, power duration. Pointing, pins, lanes and rows','<b>Built</b>'],['M9b','The legend of gauges, before the Python and R charts','<b>Next</b>'],['U1, U2','One set of values and one style. The controls that charts need','<b>Next</b>, before M10a'],['M10a','Critical Power. Today’s Aerolab on the new engine, and otherwise as it is','Next'],['M10','The ride plot','Then'],['M11','Tabs and tiles, and Train’s plots','Then'],['M12, M13','What remains of the charts. Chart settings in the panel','Then'],['M14','Finishing, and the last of qwt','Then']])
h('The app','Beside the charts, where they don’t touch the same files.')
tab(['Step','What','Needs'],[['U3','Safer files, and undo for seasons, events and the plan','A trial of undo'],['U4','Side panel, lists and messages','U2, U3. Before M13'],['U5, U6','The frame, and the one list','U4'],['U7','Settings, and the athlete’s pages. <b>The first release worth offering as a choice</b>','U4, U5'],['U8, U9','Calendar, then the rest of Plan','U6'],['U10','Home, with what is known','U9'],['U11','Home, with what it thinks','The research'],['U12','Activities and Trends','U6, M11'],['U13, U14','Sensors, then the new Train and the Library','U4, M11, and the rules for easing off'],['Aero','The new Aerolab, and Pacing','U6, and the research for each'],['U15','Import, fix, edit, split, calculators','U4, U6'],['The service','Workouts, plans and courses in GoldenCheetah’s cloud, with versions and search','Its own code. <a href="#sharing">What it needs</a>'],['U16','The old interface removed, and translation','All']])
h('Old and new, side by side')
rules([('A switch','turns the new interface on. Both use the same files, so you can go back.'),('Nothing old is removed until U16,','after one release with the new one on by default.'),('Critical Power changes in both,','as it comes with the charts.'),('Aerolab and Train change only in the new one.','The old interface keeps today’s, with Aerolab on the new engine.')])
h('Four things to try first','Throwaway code, with an answer at the end.')
tab(['Try','It passes if','If it fails'],[['One style on macOS, Windows 11 and Linux','It looks the same, a screen reader reads each name, and text at 1.5 size isn’t cut','More controls are painted by us'],['One list of 10,000 activities','It opens and filters no slower than today’s, and nothing jumps','A model of its own, under the list'],['Undo a delete, a move and a two-week shift, with the disk failing half-way','The folder is as it was, each time','Undo covers seasons and settings. Plan changes keep a preview and a backup'],['A calendar that zooms through five years, on the chart engine’s page','It is smooth, and a screen reader says what is picked','An ordinary widget, with fades in place of the zoom']])
p('The parts come in an order too: which are needed before Critical Power, which before the frame, and how to know that one is done. That’s in the <a href="#parts-do">design system</a>, under <i>What to build first</i>.')

ch('files',H,'Your data stays put','Nothing is moved or renamed. What is new is added beside it.','drawn')
tab(['New data','Where it goes'],[['An event’s days, start, finish time, and parts with sport, distance, climbing and route','More attributes on the event, in <code>seasons.xml</code>'],['How you feel, daily, from 1 to 5','A group of measures, beside HRV'],['Advice given and what you chose. Questions asked and skipped. Unwell, and time off','<code>advice.json</code>, new'],['What a planned session is for','A tag on the activity: <code>Purpose</code>'],['A workout’s purpose, when you overrule it','A table of its own, beside the workouts'],['Which sensor for each reading, best first','The athlete’s settings'],['The shape of a done activity','A small picture in the cache'],['Aero setups, with their history','A new file, with the athlete']])
rules([('Safer saving comes first.','Today seasons, layouts and measures are emptied and then rewritten. They will be written beside, and swapped in.'),('An older release drops what it doesn’t know','when it saves <code>seasons.xml</code>, so a copy is kept from before the first new write.'),('The workout database keeps its version number.','Raising it makes an older release drop its tables, with your ratings and tags.'),('Charts you added to Plan and Train don’t come across,','and the release notes say so. The old interface still shows them.'),('GC4 still asks before it turns a file into JSON.',''),('Formulas, metrics, filters, Python and R carry on as they are.','')])

h('What leaves your computer','Nothing, unless one of these. Each one says so, and each can be turned off.')
tab(['','What is sent, and to whom'],[
['<b>A service you’ve signed in to</b>','Your rides, if you’ve said so, to Strava or whoever it is. From then on they have a copy, and their own rules'],
['<b>A map</b>','Which squares of the map to draw, to whoever draws it. So they can tell roughly where you were'],
['<b>The weather</b>','A place and a day, and nothing about you'],
['<b>The Library</b>','Looking asks for the list. <a href="#sharing">Giving something</a> sends that one thing, and never your data with it'],
['<b>Your phone</b>','This week, your event, and what you said. Across your own Wi-Fi, and through nobody else'],
['<b>A new version</b>','It asks if there is one'],
['<b>Counting who uses it</b>','GC asks once if it may. Yes sends which computer, which version, and roughly where you are. In GC4 the answer is no until you say yes'],
['<b>A chart with Python or R in it</b>','Whatever it was written to send. That’s why GC4 <a href="#sharing">asks you to read it first</a>']])
p('What GC4 thinks about you is in a file that you can open, with everything else. Keep your computer locked and backed up, because anybody who can open your files can read them.')

ch('open',H,'What isn’t settled','Drawn, or half drawn, and not decided. Nothing here holds up the next steps.','ref')
tab(['Question','Where','What the design has now'],[
['Colours and icons from a word in a detail','<a href="#sidebar">The sidebar</a>','Colour there says the sport, and if it is done'],
['Comparing with somebody else’s season or ride','<a href="#trends">Trends</a>','Not possible, as the list shows one athlete'],
['Old head units on a cable, and services that may have closed: Sixcycle, Azum, SportPlusHealth','<a href="#data">Import</a>','Kept, unless nobody uses them'],
['Do the three “ready for the day” lines always show, or only when something can be done?','<a href="#home">Home</a>','Always'],
['The average beside each row, in <i>Rows</i>, now that the legend has it','<a href="#chart-ride">Charts</a>','It goes'],
['The words for how well a model fits, and their limits of 3% and 6%','<a href="#critical-power">Critical Power</a>','A guess'],
['When laps “agree”: 0.5 m and 1.5 m','<a href="#aerolab">Aerolab</a>','A guess'],
['Whether a new Critical Power looks for long efforts from 420 or 600 seconds, in the Extended model','<a href="#critical-power">Critical Power</a>','600, as the User Charts do'],
['Which form of W′bal a pacing plan should use','<a href="#pacing">Pacing</a>','Differential, and it shows what happens if the other is true'],

['A perspective in Trends can filter all that is in it, as today. How the screen says so','<a href="#sets">Perspectives</a>','Nothing. A chip beside the name, as other filters have, would do it'],['What a second perspective would be for in Home, Plan, Aero or the Library','<a href="#sets">Perspectives</a>','One each. The layer is there for when it is worked out'],['A perspective shown as tiles','<a href="#sets">Perspectives</a>','It becomes a dashboard, in one tab'],['Where an application that someone wrote would appear','<a href="#own-apps">Apps anyone can write</a>','A tab in Activities or Trends, as any app that suits the sidebar'],['Five kinds of tile, drawn small: bests, table, route, RPE and PMC','<a href="#tiles">Tiles</a>','The parts, and no picture'],
['Event day and the day after, as Home would show them','<a href="#home">Home</a>','Described, and not drawn. The page for the day is in <a href="#event">Event</a>'],
['The cut-offs that say what a workout is for','<a href="#library">The Library</a>','Made up, and marked as such']])
h('What nobody has tried')
rules([('Nothing outside charts has been built.','What is said about Qt is judgement, from reading the code.'),('Every number in the pictures is invented.','So are the athletes. The sums behind Critical Power, Aerolab and Pacing are real.'),('No picture has been seen by someone who doesn’t know GC.','That is worth doing before the frame is built.')])
