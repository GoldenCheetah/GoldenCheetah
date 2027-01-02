# every thing in the model, by the object it belongs to: name, what it is, what it carries, if GC has it, page
Y,P_,N='Yes','Partly','No'
OBJ=[
('Athlete','o-athlete','The person, the body, what they can do, and what their life allows.',[
 ('Who you are',[
  ('Basics','Name, date of birth, sex, height, a photo. Some sums need them','Each with a date, if it can change',Y,''),
  ('Sport','What you do','Which ones, for how many years, which comes first',P_,''),
  ('Liking','Something you enjoy, or would rather avoid','What, how strongly, and if you said so or GC4 noticed',N,''),
  ('Belief','What you think about training. It goes before anything GC4 thinks','What, and how firm you are about it',N,'ways-to-coach'),
  ('Care','Something to be careful of, such as a knee','What to avoid, since when, and until when',N,'')]),
 ('How you are',[
  ('Body measure','Weight, resting heart rate, HRV, sleep','Value, date, time, how it was measured, by what',Y,'measures'),
  ('State','How you are on a day, with or without training','How tired (ROF), how sore, how keen, how you slept. A few words',P_,'measures'),
  ('Normal at rest','Your usual resting heart rate, HRV, sleep and tiredness','The middle, how much it wobbles, and the dates it was learned from',N,'normal'),
  ('Normal at work','Your usual HR, and how hard it feels, for any power or pace','The same, and in which conditions',N,'normal'),
  ('Normal habits','How often you turn up, what you choose, what you usually say','The same',N,'normal')]),
 ('What you can do',[
  ('Ability','CP, W′, P-max, pace, how well you last, how fast your position is. One history for each','Now, and how sure. Every value before it, and where each came from',P_,'range'),
  ('Range','For each ability: your floor, your usual, and your best so far','The values, and when',N,'range'),
  ('Experience','What you’ve ever done: the longest, the hottest, the highest, the most you’ve eaten','How much, how many times, the last time, and how it went',N,''),
  ('Response','How much you improve for the work you put in. An estimate as well','For each ability and each way of training: how much, how fast, from how many tries',P_,'range'),
  ('Tolerance','How much training you can take, and how little keeps you where you are','Hours, hard days, for how many weeks, and what happened when you went past it',N,'range')]),
 ('What the models say about them',[
  ('Estimate','A model’s parameters, fitted to this athlete: CP, W′, P-max, and VO2max from those','Value, give or take how much, which model, and which efforts it was fitted to',P_,'o-model'),
  ('Fitness and form','The blue line and its two friends. What a model makes of the load','Fitness, fatigue, form, and the days the model was told to use',Y,'o-fit')]),
 ('What their life allows',[
  ('Time','The hours you really have','How many a week, from when, until when',P_,'the-week'),
  ('Your week','The shape you like, and what stays when the phases change','Seven days, and which two or three matter',N,'the-week'),
  ('Day','One day of that week','Its kind (long, hard, easy, gym, family, off), how much room, where, and how firm: fixed, moves, never',N,'the-week'),
  ('Kept time','Time that belongs to something else: a holiday, a birthday, a busy spell, an illness','From, until, what it’s for, if you can train at all, and if it comes back every year',N,'the-week')]),
 ('Your numbers',[
  ('Threshold','The number that you’ve agreed to use, from a date: CP, pace, heart rate','Value, sport, from when, and where it came from',Y,'o-model'),
  ('Zone','A share of a threshold, with a name','Name, from, to, colour',Y,'')])],
 [('looks forward to','Event','or has an aim without a day'),('agrees','Plan','with the coach. Their week and their kept time limit it'),('does','Activity','planned or not'),('owns','Equipment',''),('is got to know by','Coach','over the years')]),
('Event','an-event','A day that asks something of you, and gives you something back. It’s what the plan is for.',[
 ('The day',[
  ('Aim','What you’re really after, and why. It may have a day, or not','In your words, why, and how you’d know',N,'aims'),
  ('Event','A day, a place, and how much it matters','When, where, who with, what it’s for, with A to E beside it, entered or only thinking about it',P_,''),
  ('Part','One leg of a triathlon, or one day of a week in the Alps','Sport, its place in the order, and a course',N,''),
  ('Joy','What it gives you. The reason to go','In your words',N,'')]),
 ('What it takes',[
  ('Demand','One thing it asks for, of ten kinds. It’s met by an ability, or by experience','Target, now, forecast and result. Which part it’s for',N,''),
  ('Level of success','One of several, agreed before the day','What it is, and how likely it looks',N,'aims'),
  ('Step','A small goal on the way. Often a smaller event','Its job: to build, rehearse, find out, keep going, or for its own sake',N,'aims')]),
 ('On the day',[
  ('Plan for the day','Pacing, food, kit, and what to do if it goes wrong','Power or pace for each part, the numbers it was made with, the wind',N,'the-day'),
  ('Event result','How it went, beside what you’d hoped for','Each demand, the level you reached, the reasons, and if you enjoyed it',N,'a-test')])],
 [('pulls','Plan','by what it asks and by its date'),('is set against','Athlete','each demand beside an ability'),('is on','Course','one for each part'),('is ridden with','Equipment','a setup for each part'),('ends as','Activity','one, or several'),('is forecast by','Coach','from the day you enter it')]),
('Plan','the-plan','What you’ve agreed to do about it. The deal between you and the coach.',[
 ('The agreement',[
  ('Plan','The whole deal, as it stands today','Events, your life, approach, phases, and how you’ll work together. Every older one',P_,''),
  ('Approach','How you like to train, such as a pyramid all year','Which phases it uses, and the mix in each',N,'the-mix'),
  ('Rule','Anything that limits the plan','Who it came from, what it’s for, and how firm: must, should or nice',N,'whole'),
  ('Change','What was moved, swapped or dropped','What, when, who asked, and why',N,'')]),
 ('From large to small',[
  ('Season','From starting again to time off','Start, end, and the phases in it',P_,'the-season'),
  ('Phase','A stretch of weeks with one purpose','Kind, purpose, demands to move, mix, start, end, tests, and what came of it',P_,'a-phase'),
  ('Mix','How much you train, and how it is divided between low, middle and high','Hours, three shares, how many hard days',P_,'the-mix'),
  ('Cycle','A few weeks that build, and then an easy one','How many on, and how much less in the easy one',P_,'a-round'),
  ('Camp','A stretch that somebody else plans. Nothing is planned in it, and nothing is missed','Dates, how long the days are and how sure you are, who runs it',P_,'a-camp'),
  ('Planned week','Your week, with this phase’s work in it','Ordinary, easy, test or different. The two or three sessions that matter',N,'the-week'),
  ('Session','A job on a day','Its job, what else it carries, how long, how hard, which workout, and if it can move',P_,'a-session'),
  ('Way','A kind of session that moves a demand','Which demand, where you are on it, and what one step up is',N,'a-session'),
  ('Test','How a phase finds out if it worked. A test, a check or a rehearsal','What for, how it’s done, what it’s compared with, how small a change it can see',P_,'a-test')]),
 ('To start from',[
  ('Saved plan','A stretch of training to use again, from last year or from a friend','Who made it, sport, how many days, the sessions and their workouts',Y,'')])],
 [('is pulled by','Event','or by an aim'),('starts from','Athlete','what they can do, how they like to train, and the time they have'),('is offered and watched by','Coach','and agreed by you'),('uses','Workout','one for a session, if it needs one'),('becomes','Activity','one session at a time')]),
('Workout','d-use','What to do, written down, for an activity that hasn’t happened yet. Indoors it drives the trainer. Outdoors it tells you.',[
 ('What to do',[
  ('Workout','The whole thing','Name, what it’s for, sport, where it can be done, steps, tags, your rating, when you last did it, who wrote it',Y,''),
  ('Step','One piece of it','How long or how far, how hard, how many times, and what comes after',Y,'workout-editor'),
  ('Target','How hard a step is','Watts, a share of CP, pace, HR, a slope, or a feeling (RPE). One number, or a range',P_,''),
  ('Instruction','Words for the athlete','What to do, where to do it, what to eat, what to look out for',P_,'')]),
 ('Two ways to do it',[
  ('Indoor version','It controls the bike','Power or slope for every second, words on the screen, and a film if there is one',Y,''),
  ('Outdoor version','It tells you what to do, and the road does the rest','What sort of road it needs, a range and not a number, and what to do if the road doesn’t fit',N,'')]),
 ('In use',[
  ('Family','Workouts that are the same idea, easier or harder','What they have in common, and the order',N,'library'),
  ('Ride','A workout as it happens, in Train','What it follows, where you’ve got to, and what was skipped or made easier',P_,'riding')])],
 [('is chosen for','Plan','a session has the job, and a workout is one way to do it'),('becomes','Activity','so you can see what was asked beside what was done'),('controls','Equipment','a trainer, indoors. Outdoors it goes to a head unit'),('is worked out for','Athlete','in shares of their thresholds'),('can follow','Course','indoors or out'),('is suggested by','Coach','with two others to pick from')]),
('Activity','d-rec','Something you did, planned or not. The recording, and what the recording can’t know.',[
 ('The recording',[
  ('Original file','Exactly what came from the device or the service. It is never changed','Where it came from, and when',Y,''),
  ('Recording','The data, all the way through. This is the copy that gets put right','Device, start, how often it records, every change made to it',Y,''),
  ('Data series','One thing that was recorded, such as power or HR. GC knows 55','Unit, values, and if it was recorded or worked out',Y,''),
  ('Extra data','Anything that doesn’t come once a second: lengths in a pool, every heartbeat, a sensor nobody has heard of','Its own names, units and times',Y,''),
  ('Fix','A way to put a recording right, such as spikes or a wrong height. Built in, or your own','Settings, when it runs, and what it changed',Y,'activity-editor')]),
 ('What is in it',[
  ('Interval','A stretch of it. You marked it, the device did, or GC4 found it','Kind, name, start and stop, colour, its own metrics, and if it was a test',Y,'o-int'),
  ('Performance test','An interval marked as everything you had','Which test in the plan it was, if it was planned. Models can be fitted to it',Y,'o-int'),
  ('Exhaustion point','The moment you had nothing left','When. It says W′ was gone, so a model can be fitted to it, or checked',Y,'o-int'),
  ('Effort','An interval that says something about what you can do','How long you’d been out, if you gave it everything, how it came about',P_,'you-did'),
  ('Result','What a test, or an effort, showed','What came out, how sure, beside the forecast, beside last time, and if it counts',N,'a-test')]),
 ('What is worked out',[
  ('Metric','A number for the activity, or for an interval. GC has over 370','Unit, how it adds up over a week, which sports, and how far to trust it',Y,'d-num'),
  ('Formula','A metric that you wrote yourself. Filters and curves are written the same way','The program, and what it uses',Y,'d-num'),
  ('Mean-max curve','The most you held, for every length of time in it','One value for each second. Any stretch of time has one too, made from all of its activities',Y,'d-num'),
  ('Best','One point on that curve, or the quickest over a distance','How much, how long, when',Y,'d-num'),
  ('Load','One of the metrics, chosen to stand for what it cost. It adds up by the day','Done, planned, expected, and from the phase',Y,'o-fit')]),
 ('What it was like',[
  ('Detail','Something written about it: a title, a route, notes','Name, kind, value, and the usual ones to pick from',Y,''),
  ('How it felt','RPE for a session, reps in reserve (RIR) in the gym','The number, and anything you said',P_,'after-session'),
  ('Conditions','Heat, height, wind, indoors or out','Value, and if it was recorded, looked up, or said',P_,'you-did'),
  ('Company','Who you were with, and if anybody was racing','Who, if you said',N,'you-did'),
  ('What you ate','Only when it matters','Roughly how much, when, and if it stayed down',N,'you-did'),
  ('Photo','A picture from the day','When, and where it was taken',Y,'')]),
 ('How it met the plan',[
  ('Outcome','For each session we agreed: done, changed together, changed on your own, or missed','Which activity, if it did its job, and why, if you said',P_,'you-did')])],
 [('is done by','Athlete',''),('was done with','Equipment','the bike, the setup, and whatever measured it'),('was for a session in','Plan','or nobody planned it, and it counts just the same'),('followed','Workout','or a course, and both remember'),('gives facts to','Model','which makes estimates of them'),('came in from','Data','sometimes from two places at once'),('tells something to','Coach','on most days, very little')]),
('Model','o-model','Some sums, and what they assume. You give it facts about an athlete, and it gives back estimates.',[
 ('What any model has',[
  ('Model','The same for everybody, until it’s fitted to somebody','What goes in, what comes out, what it assumes, where it came from, and where it stops working',Y,''),
  ('Parameter','A number inside it. Some are fitted to you, and some are fixed','What it means, its unit, and if it was fitted or fixed',Y,''),
  ('Fit','One athlete’s facts, put through one model, on one day','Which model, which efforts, the parameters that came out, how well it fits, and what it left out',P_,''),
  ('Prediction','What a fitted model says about something that hasn’t been seen','For what, how much, and how sure',P_,'')]),
 ('What you can do',[
  ('Power duration (PD)','How long you can hold any power. Three: 2 parameter, 3 parameter and Extended','Takes the mean-max curve, or tests. Fits CP, W′, P-max. Gives the whole curve, FTP and VO2max',Y,'critical-power'),
  ('Exhaustion','CP and W′ from rides where you blew up, in place of a curve','Takes the moments you marked. Fits CP, W′ and how fast W′ comes back',Y,''),
  ('Daniels','What a race result says about the others, for running','Takes one result. Gives VDOT, paces, and times for other distances',Y,''),
  ('Lasting','How much of it is left after three hours','Takes hard efforts, and how long you’d been out. Would fit how fast you fade',N,'range')]),
 ('What is left, as you ride',[
  ('W′bal','How much W′ you have left. Two: integral and differential','Takes power, CP and W′. Gives a value for each second',Y,''),
  ('Core temperature','How hot you are inside','Takes HR. Gives a value for each second. Nothing in it is fitted to you',Y,'')]),
 ('What a ride cost',[
  ('Load of a ride','IsoPower and BikeStress, xPower and BikeScore, TRIMP, aerobic and anaerobic TISS, GOVSS for running, SwimScore','Takes power, pace or HR, and a threshold. Everything else is fixed',Y,'load-is')]),
 ('What the training does',[
  ('PMC','Fitness, Fatigue and Form','Takes load for each day. Two numbers of days, both fixed',Y,'o-fit'),
  ('Banister','What the training does to <i>you</i>','Takes load and tests. Fits how much good and how much harm a day’s load does you. The days are fixed',Y,''),
  ('Improvement','How fast each ability moves, for the work put in','Takes phases and their results. Would fit your response. Every forecast needs it',N,'range')]),
 ('What is normal',[
  ('Normal','What to expect from you on an ordinary day','Takes HR, power, heat, how you said it felt. Would fit your usual, and how much it wobbles',N,'normal')]),
 ('The bike, the road and the air',[
  ('Aerolab','Where the watts went','Takes speed, power, height and weight. Fits CdA and Crr',Y,'aerolab'),
  ('Power from speed','When there’s no meter: a trainer’s own curve, power from hills and wind, running power','Takes speed, slope, wind, weight. All fixed',Y,''),
  ('Simulated bike','How fast you’d go for that power, on that hill','Takes power, slope, and the weight of the bike and wheels. All fixed',Y,'')]),
 ('Your own',[
  ('Your own model','Anything you can write as a formula, and fit','Takes whatever you give it',Y,'')])],
 [('is fitted to facts from','Activity','the mean-max curve, tests, or load'),('gives estimates of','Athlete','its parameters'),('gives forecasts to','Coach','who says how much to trust them'),('works out the load for','Plan','before you’ve done it'),('measures','Equipment','CdA and Crr, in Aero'),('is drawn by','Chart','beside the facts it was fitted to')]),
('Coach','coach-side','What GC4 knows, sees and says. You’re the head coach, and it advises you.',[
 ('What it goes by',[
  ('Know-how','Ways to train, rules of thumb, approaches, and GC4’s own beliefs','What it says, what it’s for, where it came from, how sure anybody is',N,'sci'),
  ('Way of coaching','Tell you or ask you, push or wait, a lot or a little','Five settings, and which way they lean today',N,'ways-to-coach'),
  ('Say-so','What it may do by itself, and what it has to ask about','One for each kind of change',N,'')]),
 ('What it makes of things',[
  ('Sign','Something isn’t as it usually is','What, which normal it was compared with, how sure, how many times',N,'noticed'),
  ('Pattern','Something in what you do, in plain words','What, how often, since when, and if you agree',N,'noticed'),
  ('Assessment','Is it working? Are you doing it? Are you all right?','Which question, the answer, the evidence, the date',N,''),
  ('Forecast','What an ability, or a day, will come to','From, to, by when, and what it rested on. Every old one is kept',N,'an-event'),
  ('Reason','Why something went as it did. More than one can be true','What, how likely, and if you said so. Yours counts for most',N,'up')]),
 ('What is said',[
  ('Check-in','One conversation','What set it off, what each side said, and what was decided',N,'rhythm'),
  ('Question','Something GC4 doesn’t know and would like to','What, why, and by when the answer matters',N,''),
  ('Advice','What it suggests','Why, how much it minds, what you said, and what came of it',N,''),
  ('Record','How often it was right','Worked out from the forecasts and the advice, for each kind',N,'')])],
 [('gets to know','Athlete','and never stops'),('watches','Activity','every day, quietly'),('reads metrics and load from','Activity','and compares them with your normal'),('offers and looks after','Plan','but only you agree it'),('talks to','Athlete','on the computer or the phone')]),
('Equipment','o-equip','Everything you ride, wear, measure with and record on. It belongs to the athlete, and every activity says what was used.',[
 ('What you ride and wear',[
  ('Bike','Any kind. A rowing machine or a pair of skis is the same sort of thing','Kind, weight, crank length, wheel size, gears, which parts and sensors are on it, how far it has gone',P_,''),
  ('Shoes','For running, or riding','How far they’ve gone, when they were new, and what they’re for',P_,''),
  ('Part','Something that wears out: tyres, wheels, a chain, cleats','Which bike it’s on, since when, how far it has gone, and when to change it',N,'')]),
 ('What measures',[
  ('Power meter','On the bike, or in the shoe','Which bike, one side or two, crank length, when it was last zeroed, and how it compares with your others',P_,''),
  ('HR strap','Or a watch, or a band','Kind, and if it can measure HRV',P_,''),
  ('Other sensor','Cadence, speed, a foot pod, core temperature, muscle oxygen, wind','What it measures, and which bike it’s on',P_,''),
  ('Trainer','It measures, and holds the power or the hill','How hard and how steep it can go, when it was calibrated, and how it compares with your meter',P_,'')]),
 ('What records',[
  ('Head unit, or watch','It makes the recording','Kind, and whether you plug it in or it goes through a service',Y,'')]),
 ('Together',[
  ('Setup','How you ride: a bike, a position, wheels, and what you wear','CdA, Crr, weight, how it was measured, and how sure',P_,'aerolab'),
  ('Connection','How a sensor is joined to this computer, or to the phone','Bluetooth or ANT+, its own number, what it’s used for, and if it’s the first choice',Y,'settings'),
  ('Job done','A battery, a zero, a chain waxed, a service','What, when, and what’s due next',N,'')])],
 [('belongs to','Athlete',''),('is used in','Activity','so it knows how far it has gone. A new power meter can look like new legs'),('is chosen for','Event','as a setup'),('is controlled by','Workout','when it’s a trainer'),('hands its recordings to','Data','')]),
('Course','o-course','A road, with its hills. The same for everybody, whoever rides it.',[
 ('',[
  ('Course','A whole route','Distance, height, a map, and what the ground is like',P_,''),
  ('Segment','A piece of road that is looked for in every activity','Name, where it is, and every time you rode it',Y,''),
  ('Film','Something to ride along with','How fast it was filmed, so that it can keep pace with you',Y,'')])],
 [('is where you ride','Event','one for each part'),('can be ridden as','Workout','the trainer feels like the hill'),('was followed in','Activity','so you can see every time you rode it')]),
('Chart','d-look','A question, and the picture that answers it. It changes nothing.',[
 ('What is asked',[
  ('Period','Any stretch of time. A season or a phase, or the last six weeks','Two dates, or a rule such as <i>this year so far</i>',Y,''),
  ('Filter','Which activities count','Words to find, or a formula, and a name if you keep it',Y,''),
  ('Comparison','Two or more periods, or intervals, side by side','Which ones, a colour for each, and what they are lined up by',P_,'')]),
 ('The picture',[
  ('Chart','A question','Title, curves, axes, settings, and a filter of its own',Y,'chart-ride'),
  ('Curve','One thing that is drawn on it','A formula, a colour, and how it is drawn',Y,''),
  ('Mark','Something pointed out: a line, a band, a note','Where, what it says, and if you put it there',P_,'chart-point')]),
 ('Where it is put',[
  ('Tile','A small answer on a dashboard','Kind, size, place, and what it shows',Y,'tiles'),
  ('Dashboard','A page of tiles','The tiles, and how they are laid out',Y,'dash'),
  ('App','A screen made for one job, such as Critical Power','Its inputs, and how you left it',N,'apps'),
  ('Perspective','A set of tabs for one way of looking','Name, tabs, a filter, and when to switch to it',Y,'sets'),
  ('View','A place on the rail','Its sidebar, and its perspectives',Y,'frame')])],
 [('draws','Activity','one, or all in a period'),('draws','Athlete','load, abilities, weight'),('draws','Model','its curve, beside the facts'),('can ask about','Plan','what is ahead is drawn like what is behind'),('can be shared through','Data','as a file')]),
('Data','d-io','Where it all comes from, where it’s kept, where it goes, and how GC4 behaves.',[
 ('In',[
  ('Account','A service that you’ve signed in to','Who you are there, what it brings and takes, and when it last did',Y,''),
  ('Watched folder','A folder where new files turn up','Where, and what to do with them',Y,''),
  ('Import','One batch that came in','Where from, what was new, what it was matched with, and what went wrong',P_,'data'),
  ('Phone','The companion. It asks, tells and rides, and keeps nothing for good','What it has, and what is waiting to be sent',N,'two')]),
 ('Out',[
  ('Calendar','Your sessions in another calendar, and the other way round','Which one, and what goes each way',Y,''),
  ('Shared thing','A chart, metric, workout, plan or activity, as a file for somebody else','Who made it, and everything it needs to work',P_,'')]),
 ('Kept',[
  ('Athlete folder','Where all of yours is kept, on your own computer','One for each athlete',Y,'files'),
  ('Backup','A copy of the folder','When, and where it is',Y,''),
  ('Kept answers','Anything slow to work out, kept so that it needn’t be done twice. The cache','What it rested on, so GC4 can tell when it’s out of date',Y,''),
  ('Setting','How GC4 behaves','Value, and if it is for you or for this computer',Y,'settings')])],
 [('brings in','Activity','and keeps the original file'),('copies from','Equipment','such as a head unit or a watch'),('brings body measures to','Athlete','from a service, a file or the phone'),('shows the sessions of','Plan','in your other calendar'),('can show when you’re away to','Athlete','if you share a calendar'),('takes and brings','Workout','as files. Plans, courses and charts too')]),
]
LINK={o[0]:o[1] for o in OBJ}
SECT={'Overview':['map','whole','things'],'Athlete':['o-athlete','range','normal','measures','the-week'],'Event':['an-event'],'Plan':['the-plan','the-mix','the-season','a-phase','phase-kinds','a-round','a-camp','a-session'],'Workout':['d-use'],'Activity':['d-rec','o-int','d-num','you-did','a-test'],'Model':['o-model','o-fit'],'Coach':['coach-side'],'Equipment':['o-equip'],'Course':['o-course'],'Chart':['d-look'],'Data':['d-io']}
NAME={'map':'All of it','whole':'How a plan is made','things':'Index','o-athlete':'Athlete','range':'Ability','normal':'Normal','measures':'Body measure','the-week':'Time and week','an-event':'Event','the-plan':'Plan','the-mix':'Approach and mix','the-season':'Season','a-phase':'Phase','phase-kinds':'Kinds of phase','a-round':'Cycle','a-camp':'Camp','a-session':'Session','coach-side':'Coach','d-rec':'Activity','o-int':'Interval','you-did':'Effort and outcome','a-test':'Test and result','o-equip':'Equipment','d-num':'Metric','d-use':'Workout','o-course':'Course','o-fit':'Fitness and load','o-model':'Model','d-look':'Chart','d-io':'Data'}
