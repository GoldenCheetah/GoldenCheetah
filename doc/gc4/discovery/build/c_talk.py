from lib import *
T='The conversations'
ch('rhythm',T,'When you talk','A coach isn’t there all the time. They turn up when it matters, and each time is different.')
note('<b>A first draft.</b> All eleven are here. They say what has to happen, and not what it looks like.')
h('To set out','You have these once, and come back to them when something big changes.')
tab(['','What it is about','Who goes first'],[
['<a href="#meet">Getting to know you</a>','Who you are, and what you’ve done','GC4 reads, you correct'],
['<a href="#take">What will this take?</a>','What it asks, what has to give, and what success looks like','You'],
['<a href="#aims">What are we aiming for?</a>','The events, and the small successes on the way','You'],
['<a href="#road">How shall we go about it?</a>','The phases, and fitting them to your life','GC4, then you negotiate']])
h('Along the way','These keep it rolling.')
tab(['','When','What it is about'],[
['<a href="#daily">How are you today?</a>','Before a session, if there is something to say','Are you up to it?'],
['<a href="#after-session">How did that go?</a>','After a session','Well done, or what happened?'],
['<a href="#weekly">How are we getting on?</a>','Every week','Is it working, and do we change anything?'],
['<a href="#the-day">The day</a>','Weeks before, for the pacing plan. Then the last few days, the day itself, and that evening','How to spend what you’ve got. Then: you’re ready, go and enjoy it'],
['<a href="#learn">What did we learn?</a>','A week or so after','What went well, what didn’t, and what next']])
h('When something isn’t right','Nobody plans these. Something sets them off.')
tab(['','What sets it off'],[
['<a href="#up">What’s up?</a>','You’re run down, or bored, or you’ve stopped turning up'],
['<a href="#goal">Is the goal still right?</a>','A check comes in short, or far better than expected, or life changes']])
p('Many of them happen on your phone, and some need a desk. <a href="#two">Two apps</a> says which.')
h('What they share')
rules([('Short.','Most take a minute, and some take one line.'),('GC4 has done its homework.','It doesn’t ask what it could have looked up.'),('You can say no to any of them.','It carries on with what it knows.'),('Saying nothing is allowed.','If there is nothing worth saying, it doesn’t start one.'),('They need to know what is normal for you.','Not for people like you. <a href="#normal">What is normal for you</a> says how.'),('They add up.','Each one tells GC4 a little more, and you can see <a href="#noticed">what it has noticed</a>.')])

ch('meet',T,'Getting to know you','The first conversation. You bring your activities, GC4 says who it thinks you are, and you put it right.')
h('What sets it off')
p('You’ve just opened GC4 for the first time. Or you’re back after a long time away, and what it knew about you is out of date. Then it is the same conversation, only shorter.')
p('You’re hoping it will be worth the trouble. You have years of training on file somewhere, and no wish to fill in a form.')
h('How it goes')
txt('<ol class="x-steps">'+''.join(f'<li><b>{a}</b><span>{b}</span></li>' for a,b in [
('It asks a question or two','GC4 opens on the app itself, with no setup before it. It asks where your activities are, and what you’re training for. You can skip either.'),
('It gets your activities','The newest come first, so there is soon something to look at. The rest arrive while you look round.'),
('It says who it thinks you are','Your sports, your week, your years, what you seem good at, and your CP or pace through time. What it saw is kept apart from what it worked out.'),
('You put it right','Correcting a description is easier than filling in a form. It asks the few things that no file can show.'),
('You try a few sessions','Enough to fill the gaps in what it knows, and to find out how you get on with a plan.'),
('You look back together','After a few weeks: what it has learned, what you liked, what you skipped, and how to go on from here.')])+'</ol>')
h('What it might say')
txt('<blockquote class="x-say"><p>You’re mostly a cyclist, and you run a bit in winter. You train about 7 hours a week: hard on Wednesday, long on Saturday, and hardly ever on a Sunday. You’ve done this for nine years, with a gap in 2021.</p><p>You look better at long steady efforts than short hard ones, though I haven’t seen many sprints. Your CP is about 255 W, give or take 10.</p><p><b>What have I got wrong?</b></p></blockquote>')
p('It says there is a gap, and doesn’t guess why. That could be an injury, a baby or a bereavement, and it’s yours to tell or not.')
h('What it brings, and what it asks')
tab(['Your activities can show','Only you can say'],[
['Your sports, and how much of each','What you’re training for, and why it matters'],
['<a href="#the-week">The shape of your week</a>: the hours, the days, which is long and which is hard','If that is how you like it, which days are fixed, and which are never'],
['How steady you are, and when you stopped','What stopped you, if you want to say'],
['CP, paces and heart rates through the years, where you went hard enough','Anything to be careful of'],
['What you’re good at, if there are enough all-out efforts','What you enjoy, and what you avoid']])
p('Your activities make for better questions too. <i>How many hours can you train?</i> gets a hopeful answer. <i>You’ve averaged 7 hours. Is that about right for this year?</i> gets a true one.')
h('What has to be true')
h3('Getting your activities in')
rules([
('Point at the top, and it finds them.','In any folder below, under any name. It looks inside the file.'),
('It says what it found before it starts.','How many activities, from when to when, and how many have power.'),
('It brings everything,','unless you say otherwise.'),
('Nothing is left out in silence.','You can see which files didn’t come in, and why.'),
('It keeps watching.','Tomorrow’s arrives by itself.'),
('A folder is enough.','That covers Dropbox, a USB stick or an old copy of GC, with nothing to sign in to. Accounts are there for those who want them.')])
h3('Your numbers')
rules([
('You check numbers. You don’t set them.','It suggests CP, paces and heart rates for each part of your past, and you accept or correct them.'),
('Each activity is judged by the numbers of its day,','and not by one number for your whole life.'),
('It never makes up an answer.','If it doesn’t know your weight, W/kg is empty and says why.'),
('It says how sure it is.','A year with no hard efforts will look like a year of low CP. It says it can’t tell.'),
('It looks for bad data first.','One spike in the power can invent a great year.'),
('A guess says it is a guess,','everywhere it is used, until you’ve agreed it.')])
h3('The questions')
rules([
('One at a time, and you can skip any.','A skipped question isn’t asked again until the answer matters.'),
('Each one earns its place.','The answer changes something you can see. Say what you’re training for, and there it is in your plan.'),
('It never judges.','It says what it saw, and leaves the reasons to you.')])
h('What you decide')
p('Whether it has you right. What you’re training for, if anything. Whether to try the sessions, or carry on as you are.')
h('What it keeps')
p('Your activities. Your numbers with their dates, and where each came from: worked out, tested, or typed by you. What you’re training for, what you like and avoid, which days are off limits, and anything to be careful of. You can see all of it, change it, or remove it.')
h('If you have nothing recorded yet')
p('Then there is nothing to read, and GC4 says so. It asks a little more, starts with the easy sessions, and works you out as you go. You wait longer for the description, and it is clear about what it doesn’t know yet.')
h('It goes wrong if')
rules([('It feels like a form.','Then nobody answers, or they answer anything to get past it.'),('It asks for something you don’t know,','such as your W′, before you’ve seen the app do anything.'),('Your activities don’t come in,','and it doesn’t say so.'),('It is sure of itself, and wrong.','You’ll believe what you know to be true about yourself, and stop trusting the rest.'),('It tells you what you can’t do','before it knows what you want.')])
h('How we’d know it works')
p('<b>From opening GC4 to seeing something true about yourself, without typing a number.</b> We should time it, with real people and their own files.')
now('A window opens before the app does, and asks for your CP, W′, P-max, W′bal tau and heart rates. If you don’t answer, you are 75 kg with a CP of 250 W, and everything you’ve ever done is judged by that CP. It can estimate CP for a date in the past, but only later, in the settings. Cloud Download from Dropbox lists only files named GC’s way, in one folder, and starts with the last month.')
p('It is drawn, and you can try it: <a href="#hello">the first ten minutes</a>.')
h('Still to settle')
rules([('Which sessions to suggest first.','That needs research, and a choice for people who hate tests.'),('How long to wait','before looking back together.'),('When a gap is long enough','to have this conversation again.'),('How much weight and heart rate','is really in people’s files.')])

def steps(l): txt('<ol class="x-steps">'+''.join(f'<li><b>{a}</b><span>{b}</span></li>' for a,b in l)+'</ol>')
def say(*a): txt('<blockquote class="x-say">'+''.join(f'<p>{x}</p>' for x in a)+'</blockquote>')
ch('take',T,'What will this take?','You say what you want. Together you work out what it asks, what has to give, and what success would look like.')
h('What sets it off')
p('You’ve named something you want to do. It often comes straight out of <a href="#meet">Getting to know you</a>, and it comes back whenever the event, or your life, changes.')
p('You’re excited, and a bit afraid of being told no.')
h('The example')
p('A runner wants to go under four hours in a spring marathon. Their best 10 km is 50 minutes, it is the furthest they have raced, and they have three hours a week.')
tab(['','It asks for','They have'],[
['<b>Speed</b>','5:41 a kilometre','5:00 a kilometre, for 10 km'],
['<b>Lasting</b>','42 km','Nothing beyond 10 km'],
['<b>Time</b>','Four hours, in one go','Three hours, in a whole week'],
['<b>Eating and drinking</b>','Every half hour or so, while running','Never tried it'],
['<b>The weather</b>','Whatever turns up in April','Winter evenings, and a treadmill']])
p('The obvious answer is that they aren’t fast enough. That is wrong. The usual formula turns their 10 km into a marathon of about 3:50. But it is hopeful at this distance: in <a href="https://link.springer.com/article/10.1186/s13102-016-0052-y">a study of recreational runners</a>, half were at least ten minutes slower than it said. And this runner’s three hours are about 28 km a week. <a href="https://link.springer.com/article/10.1186/s40798-024-00717-5">A review of 92 plans</a>, for keener runners than this one, put the lighter ones at about 43.')
h('How it goes')
steps([
('What are you looking forward to?','The joy in it comes first, because it is the reason for everything else.'),
('What does it ask?','Of your legs, and of everything else: the heat, the hours, the eating, the start in the dark.'),
('What do you have?','What you can do, and what you have <b>ever done</b>. From real days, and not from a model alone.'),
('Where is the gap?','Is it one to train, or one to rehearse? And is there time?'),
('Does it fit your life?','The hours you really train, and the days that are off limits.'),
('If not, what gives?','The hours, the date, the time you’re aiming for, or nothing. You choose.'),
('What would success look like?','Agreed now, before any of it has happened.')])
h('Have you ever done it?','Being fit enough is half of it. The other half has to have been done before, and more than once.')
p('Plenty of strong people have a bad day with nothing wrong with their legs. They had never been that hot, or never eaten for that long, or never sat on that saddle for six hours. None of it shows up in CP.')
tab(['The day may ask','Have you ever','How to rehearse it'],[
['<b>To keep eating and drinking</b>','Taken in that much, for that long, at that effort, and kept it down?','On every long one, with what you’ll use on the day. There are only so many gels you can stomach in one sitting, and training is the time to find out how many'],
['<b>Hours</b>','Been out that long? What starts to hurt, and when?','Build up to it. For some events you never go the full way, and you should know that'],
['<b>Heat</b>','Gone hard when it was hot?','Some days in it beforehand, or a warm room. Never for the first time on the day'],
['<b>Cold and wet</b>','Started cold, or eaten with numb hands?','Go out on the bad days, in the clothes you’ll wear'],
['<b>Altitude</b>','Been up that high, and worked?','Go there if you can. If you can’t, plan to go easier, and know that you’re guessing'],
['<b>Long climbs and descents</b>','Climbed for an hour? Come down for half an hour with tired hands?','The nearest hills you have, more than once'],
['<b>The bits in between</b>','Run straight off the bike? Ridden in a big bunch?','Practise the change, and the company'],
['<b>Holding back</b>','Ridden or run to a plan, and let people go by at the start?','A long one, or a smaller event, to the plan you’ll use'],
['<b>Your kit</b>','Worn it, sat on it and carried it, for that long?','All of it, on a long day, weeks before'],
['<b>The morning</b>','Eaten breakfast at five, and then raced?','Once or twice, on a weekend']])
p('So a rehearsal isn’t a test of fitness. It finds out what goes wrong while it still doesn’t matter. Once isn’t enough: the first time tells you, and the next few make it a habit.','Some things can’t be rehearsed. Then GC4 says so, and the plan for the day leaves room for it.')
p('<a href="#an-event">An event</a> has the whole list, with other people, strategy and nerves, and what it gives you back.')
h('What it might say')
say('You have the speed for this. What you don’t have yet is the distance, and three hours a week won’t build it. You’ve also never eaten on a run, and you’d have to do it for four hours. Under four hours this spring looks unlikely to me.','You could find more hours for the last ten weeks. You could run a half this spring, and the marathon later. You could run it to finish, and make four hours the next one. Or go for it anyway: I’ll help you make the best of three hours, and you’ll know the odds.','<b>What matters most to you about it?</b>')
p('That question decides it. If it is for charity, with friends, then the time can go. If it is <i>under four hours before I’m 50</i>, then the date can move and the time can’t.')
h('What success looks like','More than one answer, agreed at the start. Said before the race, 4:30 is a good result. Said after it, it sounds like a consolation.')
tab(['','Success would be'],[
['<b>If everything goes right</b>','Under 4:00'],
['<b>A very good day</b>','Under 4:30'],
['<b>Whatever the clock says</b>','You finished a marathon, and the furthest you’d raced was 10 km'],
['<b>Whatever happens on the day</b>','You kept going for months, you’re fitter than you’ve been in years, and you know what a marathon asks'],
['<b>Next year</b>','You start from here, and not from a 10 km']])
p('Luck matters less as you go down. A headwind or a cold can take the first two away, and not the last two. By the start line, much of the success is already yours.','<b>Don’t judge a year on a single race.</b> This one may be the rehearsal for the next.')
h('What has to be true')
rules([
('It never says you can’t.','It says what it would take, how likely it looks, and what would change that.'),
('What you did beats what a model says.','And where a formula is known to be hopeful, it says so.'),
('It asks about more than fitness.','What have you done before, in what conditions, and for how long? It looks in your files first, and asks about the rest.'),
('Anything the day asks for gets rehearsed,','or is named as something you’ll be doing for the first time.'),
('It names what is missing, and what isn’t.','<i>You have the speed</i> is worth hearing.'),
('Every way out is a real choice.','Going for it anyway is one of them, and it gets proper help.'),
('It asks why, once.','And it remembers, because every later choice leans on the answer.'),
('Success has more than one level,','and at least one doesn’t depend on race day.'),
('Keeping going is not ticking every box.','You missed a week, came back and carried on. That counts.'),
('Weight is yours to bring up.','If you make it a goal, it counts. GC4 doesn’t suggest it or push it, because eating too little for the training does harm.')])
h('What you decide')
p('What you’re going for, what gives, and what you’d call success.')
h('What it keeps')
p('The event, why it matters, what each part of it asks, what you agreed to give, the odds as they looked that day, and your levels of success. <a href="#learn">What did we learn?</a> opens with that list, and not with the finishing time.')
h('It goes wrong if')
rules([('It kills the dream.','People do unlikely things, and they do them for reasons.'),('It is too polite to say.','You find out on the day, and never believe it again.'),('It only thinks about your legs.','And you’re sick at 30 km, with fitness to spare.'),('Everything after is measured by one number.','Then every morning says how far you are from it.'),('It decides what you should want.','A slow marathon on three hours a week may be just the right plan.')])
h('In the design today')
p('<a href="#home">Home</a> measures against one time: <i>16 min found, 10 to go</i>. An <a href="#event">event</a> has one target for each sport. <a href="#ready">Am I ready?</a> is ahead of the rest here: it asks what the day needs besides fitness, such as eating, running off the bike, and a cold, wet start, and says which you’ve shown. But it only looks at the end of the road. It should start from this conversation. There is nowhere to say why it matters, to agree more than one kind of success, or to keep something you want for longer than a season.')
h('Still to settle')
rules([('How to put odds on it honestly.','It needs research, for each sport and distance.'),('What to do when nothing gives','and the risk is to your health, and not only to the result.')])

ch('aims',T,'What are we aiming for?','Your events, which of them is really the point, and small successes on the way. You lead, and GC4 asks.')
h('What sets it off')
p('You know <a href="#take">what it will take</a>, and you want to do it. Or a new season is starting, or a friend has just talked you into something.')
h('Three layers')
steps([
('What you’re really after','It can outlast a year. <i>A marathon under four hours, one day.</i>'),
('The events','One is the point, and the others support it.'),
('The next step','One at a time. <i>15 km by the end of January.</i>')])
p('Under four hours in April is frightening on a wet Tuesday. 15 km by the end of January isn’t.')
h('Small successes','A year is too long to wait for one result. You should taste success often, and well before race day.')
p('Each one has a job. Without a job, it is one more thing to fail.')
tab(['Its job','For example','What it does for you'],[
['<b>To find out</b>','A half marathon six weeks before','Tells you if the goal still looks right, while you can change your mind'],
['<b>To build</b>','Your first 15 km, then 20, then 25','Shows the thing you were missing, growing'],
['<b>To rehearse</b>','Three long runs, eating every half hour','Turns something you’ve never done into something you just do'],
['<b>To keep going</b>','500 km since January, or 40 runs','Counts turning up, on the days when nothing else feels good'],
['<b>For its own sake</b>','A parkrun with your daughter, or a view from the top','Reminds you why you do this']])
h3('What has to be true')
rules([
('There is always one within reach.','A few weeks away, and no more.'),
('Most of them should come off.','They are there to be reached. The big one can be a stretch.'),
('GC4 suggests, and you choose.','It starts from what is missing, and what you enjoy. You can make up your own.'),
('Finding out can’t be failed.','A slow half in March isn’t a failure. It is news, and it starts a conversation.'),
('A count never goes back to nought.','If you’re ill for a week, 31 runs are still 31 runs. A streak would punish you for resting.'),
('It says well done, plainly,','and says what you did and why it matters. No badges and no fireworks.'),
('It notices the ones you didn’t set.','Your longest run ever deserves a word, even if nobody planned it.')])
h('More than one event')
p('Say there is a marathon in April, and a half with friends at the end of May. Five weeks is long enough to recover, and not to build again. So it is one peak and not two, and GC4 says so. Then it asks which one is really the point, because the biggest race isn’t always the one that matters most.')
tab(['','The marathon','The half with friends'],[
['<b>The marathon matters most</b>','Train for it, and give it everything','Rest, run easily for a while, and enjoy the day'],
['<b>The half matters most</b>','Run it steadily to finish, or leave it for another year','Race it, with what the marathon leaves you'],
['<b>Both, flat out</b>','You can','It probably costs you here. GC4 says so, and then helps']])
p('A smaller event can be training, too. It is a hard day that you’d never manage alone, it shows how you go when it counts, and it breaks up the weeks. You don’t rest up for it, and you don’t judge it by the result.')
p('A marathon in April and a half in September is another matter. There is time to come down, and to build again.')
h('Which event would you be sorry to get wrong?')
say('These two are five weeks apart, so you’ll be at your best for one of them. The marathon is the harder one. But you’ve talked more about the day with your friends.','<b>So which one is it?</b>')
h('What you decide')
p('All of it. What you’re after, which event is the point, and which small goals you’d enjoy reaching.')
h('What it keeps')
p('What you’re after, the events and which one leads, and the next step. <a href="#road">How shall we go about it?</a> starts from these.')
h('It goes wrong if')
rules([('The small goals become homework.','Too many at once, and it is a list of ways to fall short.'),('It only celebrates numbers.','The best day of the year may have been slow.'),('It treats every event as a race.','Some are a day out.'),('GC4 does the choosing.','They are your goals. It can ask, and say what is hard to fit together.')])
h('In the design today')
p('An <a href="#event">event</a> has a priority and a target, and Home has a line for the next check. Nothing holds what you want beyond this season, small goals have nowhere to live, and nothing notices that two events are too close together.')
h('Still to settle')
rules([('How close is too close.','It depends on the distance, the sport and the person. <a href="#the-season">Season</a> has a first guess.'),('How far apart small successes should be,','and how many are too many.')])

ch('road',T,'How shall we go about it?','GC4 says what it would do, and why. Then you negotiate, because it has to fit your life.')
h('What sets it off')
p('You’ve agreed <a href="#aims">what you’re aiming for</a>. Now it is months away, and you’d like somebody to tell you what to do.')
p('This isn’t like the conversations before it. There, you led and GC4 asked. Here GC4 goes first, with a prescription. It is an opening offer, and not an order.')
h('How it goes')
steps([
('GC4 says what it would do','The phases up to your event, what each is for, and roughly how much each week.'),
('It says how sure it is','Which parts matter, and which are a matter of taste.'),
('You push back','Holidays, work, family, a week you can’t face, or a kind of training you can’t stand.'),
('It works it out again','And says what that costs, if it costs anything.'),
('You shake on it','That is the deal, until something changes.')])
h('How sure is anyone?','Coaches have opinions, and so does GC4. An honest one says how much rides on it.')
tab(['If you are','Then'],[
['<b>New to it, or coming back</b>','Almost any sensible training will work, in almost any order. Turning up is most of it'],
['<b>Well trained</b>','Gains are small and slow, whatever you do. It takes patience, and a close eye on what works for you'],
['<b>Anywhere between</b>','Keep going, do some of it hard and most of it not, and rest. <a href="#a-phase">The order matters less than people say</a>']])
p('So most of it is to keep rolling. A plan you can live with for six months beats a better one you drop in March. If a choice doesn’t matter much, GC4 says so, and you do the one you’ll enjoy.','That is a relief as well. If the order isn’t sacred, you can move things about. A missed week does cost something, but it isn’t the end. <a href="#daily">How are you today?</a> says what to do about it.')
h('What each phase is for','GC4 plans in phases, and fills in the sessions as they get near.')
p('It finds them by working <a href="#the-season">back from the event, and forward from today</a>.')
p('A phase doesn’t have to look like the race. It can be there to set up the next one. So <a href="#a-phase">each phase</a> has a focus and a job, and says what it hands on. For a long day in the mountains in July, one way to do it is:')
tab(['When','What it is for','What it hands on'],[
['<b>Winter</b>','Short, hard work, to raise the top end','More to work with'],
['<b>Spring</b>','Turn that into power you can hold','A higher CP'],
['<b>Early summer</b>','Make it last, on long hills','Something very like the day'],
['<b>The last weeks</b>','Rest, and stay sharp','Fresh legs']])
p('Somebody training for mountains, and doing sprints in January, will wonder why. <i>This isn’t for July. It’s for March, and March is for July.</i> Without that they lose faith, or swap the sprints for a long ride because it feels more like the event.','Another good plan would start with long, easy work, and add the hard work later. <a href="https://link.springer.com/article/10.1186/s40798-022-00445-8">A review of 11 studies</a> found that putting the hard work first was no better than the usual orders. So the person decides it: what you enjoy, what is weakest, what worked last time, and even the weather. Short, hard work suits a turbo in January.')
say('I’d start with the short, hard work. You enjoy it, it suits dark evenings, and your top end is where you’ve slipped most since last year.','Starting with long, easy work would be fine too. I don’t think it makes much difference, so choose the one you’ll keep doing.','<b>Which sounds more like you?</b>')
h('How far ahead to plan')
tab(['','What you see'],[
['<b>This week</b>','Sessions, on days'],
['<b>The next month</b>','What it is for, and roughly how much'],
['<b>After that</b>','Phases, and the events']])
p('The plan is always wrong, so a Thursday four months away is made up. Writing it down only gives you something to miss.')
h('What a week looks like','<a href="#the-week">Your week</a> has a shape, and keeps it. Hard on Wednesday, long on Saturday, family on Sunday.')
p('You know what today is without looking it up, and it fits round the rest of your life. How long and how hard it is moves on from week to week. The kind of day doesn’t.','It does something else as well. Do the same sort of session on the same sort of day, and GC4 soon knows <a href="#up">what is normal for you</a>.')
rules([
('Two or three things matter each week.','GC4 says which. Get those done, and the rest can move, shrink or go.'),
('A few weeks on, and one easy.','Three and one is common. Some people need the easy one sooner.'),
('Now and then, break it.','A camp, a race, or a week of something else. The same week for ever gets dull, and your body gets used to it.')])
h('What each session is for','A session makes you better, or tells you something, or rehearses something. The best ones do all three.')
p('<a href="#a-session">Session</a> says how GC4 gets from one to the other.')
p('Because GC4 knows what each is for, it can tell you what you’d give up. Then you choose, and it helps you do that well.')
tab(['You want to','GC4 says'],[
['Skip an easy hour','Fine. It costs you next to nothing'],
['Swap intervals for a hilly group ride','A good swap. It is most of the same work, and you’ll enjoy it more'],
['Swap a weekend in the Alps for hill repeats at home','Your legs will get most of it. You still won’t know how you go after four hours, or up high, or if you can eat on a climb'],
['Skip the last long run before the marathon','This is the one I’d fight for, and here is why']])
p('The first answer matters as much as the last. If everything is important, nobody believes you when something is.')
h('What you aim at','Effort often makes a better target than watts.')
p('Ask for 300 W, and on a good day you hold back, and on a bad one you’re broken by the third. Ask for <i>all you have for the last 2 km of the climb</i>, and the power is what comes out. Then it tells you how you’re getting on.','Watts still have their place: on a turbo, for holding back on an easy day, and for practising the pace of an event.')
p('<b>A session can end with a <a href="#a-phase">progress check</a>.</b> One hard effort as its closing piece, when it suits the day. It’s done on tired legs, so it is compared with others done the same way. Then finding out is part of training, and there are fewer real tests. Those need fresh legs, and a place of their own in the week. It is one way, and not the only one: a race, a known climb or a proper test all have their place.')
p('Much of this comes from <a href="http://markliversedge.blogspot.com/2016/12/elite-coaches-interviews.html">interviews with coaches of Olympic and professional cyclists</a>. Their riders do it for a living, so GC4 takes the ideas, and not the hours.')
h('What you can negotiate','Nearly everything. It asks for what it can’t know, and best of all before it starts.')
tab(['You say','GC4 might say'],[
['We’re away for two weeks in February','I’ll put the easy weeks there. You’d need some anyway'],
['Work is awful until the end of March','Then we keep you rolling until March, with two short sessions a week, and build after that. You’ll have less time to build, so the long hills start later'],
['Sundays belong to the family','No long rides on Sunday, then. Would a Friday morning work, now and then?'],
['I hate intervals','There are other ways to go hard. Hills, a fast group ride, or a race'],
['I’ve got more time than you think','Good. Let’s add it slowly, and see how you are after three weeks'],
['I don’t need easy weeks','This is the one I’d argue about. Try the first one, and see how you feel after it']])
p('Time off isn’t a hole in the plan. If GC4 knows about it, it is part of the plan, and often it is the rest you needed. That is why nothing was missed.')
p('Some things it gives up easily, and some it argues for. It argues for rest, for building up slowly, and for the few sessions that really count. The last word is still yours.')
h('What has to be true')
rules([
('It has an opinion, and says how strong it is.','<i>I’d do this</i> is not the same as <i>this matters</i>.'),
('Every phase and session says what it is for,','in a line, in plain words.'),
('A phase is loose inside, and firm at the edges.','Swap the workouts as you like. <a href="#a-phase">Moving its start or end</a> is a change to the deal, so you agree it first.'),
('It explains by what you’ll be able to do,','and not by what your muscles are made of. You can see P-max go up by February.'),
('It says what you lose, once.','It can make its case, and make it well. Then it drops the subject. No sulking.'),
('It doesn’t take the credit.','If you’re new, nearly anything would have worked. It says you’re better, and not that the plan was clever.'),
('It doesn’t promise.','If you’re well trained, it says that a good year may be a few watts.'),
('You can turn the whole thing down.','Some people only want to ride for a while. GC4 lets them, and still notices a good day.'),
('It is worked out again, not patched,','when enough has changed. You see what is different before you agree to it.')])
h('What you decide')
p('Whether to take the offer, change it, or do without. After that, what to skip or swap on any day.')
h('What it keeps')
p('Your phases and what each is for, what you negotiated and why, and which days and weeks are off limits. <a href="#learn">What did we learn?</a> will want to know what you changed, and whether it did any harm.')
h('It goes wrong if')
rules([('It feels like an order.','You’ll break it, and then you’ll feel that you failed.'),('It has nothing to say.','Asking what you’d like to do is no help to somebody who came for an answer.'),('It sounds surer than it is.','People find out, and then stop listening to the parts that are true.'),('The honest part takes the heart out of it.','<i>It doesn’t matter much</i> has to sound like freedom, and not like a shrug.'),('It gives way on everything.','Then it isn’t a negotiation, and you may as well not have asked.')])
h('In the design today')
p('Phases have names and dates, and don’t say what they are for. <a href="#load">Load</a> sees only load, so a weekend in the Alps and enough hill repeats could look the same to it. <a href="#ready">Am I ready?</a> does know the difference, because it says <i>Not known</i> about what you haven’t shown yet. The two need to talk to each other.','There is nowhere yet to say you’ll be away, busy or ill, and have the plan make room for it. It is on the list of <a href="#gaps">what is missing</a>, and this conversation can’t happen without it.')
h('Still to settle')
rules([('What GC4 suggests first, and for whom.','It needs a proper look at the evidence, by people who know it.'),('How to say how strong an opinion is,','in a word or two, the same way everywhere.'),('How much has to change','before it is worked out again.')])

ch('daily',T,'How are you today?','The shortest conversation, and the one you have most. It is where people keep rolling, or stop.')
h('What sets it off')
p('It’s today. Most days there is nothing to discuss: here is the session, here is why, off you go. GC4 doesn’t ask how you are every morning.','If you’d like to tell it, there is one tap for how tired you are. If you’ve a strap on, two minutes sitting still gives your <a href="#measures">resting heart rate and HRV</a> as well. Professionals often answer a few questions every day, and it is useful. But they’re paid to. If you miss it, nobody chases you.','The conversation starts when you say you’d rather not, when you’ve been away, or when something looks wrong.')
h('You don’t fancy it','A good coach listens first. What comes next depends on why.')
tab(['Why','What a coach does'],[
['<b>You’re ill or hurt</b>','Fair enough. Stop, and don’t start until you’re better'],
['<b>You’re worn out</b>','Fair enough, and that one is the coach’s fault. The plan pushed too hard, so the plan changes'],
['<b>Life has got in the way</b>','Fair enough. Go and be with them. The training will wait'],
['<b>None of those</b>','Then come on. Get your kit on. You might be surprised how good it feels']])
p('That last one is a push, and it is part of the job. People who train themselves have nobody to do it. So GC4 pushes once, and means it.')
say('Nothing’s wrong, then. You just don’t fancy it.','You’ve said that six times since October. You went out on five of them, and called four of those a good one.','<b>Give it ten minutes. If it’s still awful, come home, and we’ll call it a rest day.</b>')
p('A coach may be a bit put out, because they care how you do. GC4 can’t be let down, and shouldn’t pretend to be. It has two better arguments: what you told it you wanted, and what happened the last few times.','Ten minutes is a fair offer. If you carry on, good. If you turn back, you probably needed the rest.')
h('You’ve missed a week','The same week gets a different answer, depending on when it was.')
tab(['When','What GC4 says'],[
['<b>Months to go</b>','There is time. Do something, anything: walk, swim, ride easily. Just keep rolling'],
['<b>In the weeks that count</b>','This one hurts, and I’d be lying if I said it didn’t. So what do we want this event to be now?'],
['<b>The last fortnight</b>','You were due to rest anyway. Don’t try to make it up']])
p('If the event is in doubt, there are three honest ways on. Go for it, knowing the odds. Go and enjoy it, with no expectations. Or leave this one, and pick another. None of them is a failure, because <a href="#take">success had more than one level</a> from the start.')
p('<a href="https://pmc.ncbi.nlm.nih.gov/articles/PMC9871827">A large study of recreational marathon runners</a> found that a gap of a week or more went with a slower finish. It was about 5% for people quicker than four hours, and nearer 3% for the rest. Around four hours, that’s somewhere between 6 and 13 minutes. Later gaps cost a little more than early ones. It can’t say how much was the gap, and how much was whatever caused it. So GC4 doesn’t say that it’s nothing, and doesn’t say that it’s over.')
say('You’ve missed nine days, and there are eleven weeks to go. It will have cost you a little. It isn’t the end.','We won’t try to catch up. That week has gone.','<b>Forty easy minutes tomorrow, just to get going again?</b>')
h('What has to be true')
rules([
('It asks before it pushes.','One tap is enough: ill, worn out, life, or just not in the mood.'),
('It never pushes when you’re ill, hurt or worn out.','Something is better than nothing, except then.'),
('It believes you.','If you say you’re worn out, you are, whatever the numbers say.'),
('It pushes once, and with a reason.','Your words and your record, and never guilt.'),
('It takes the blame for its own mistakes.','If the plan wore you out, it says so, and eases off.'),
('It never asks you to catch up.','Squeezing a missed week into the next one is how people get hurt.'),
('Coming back is a success.','The first session after a gap is one you can finish, and it gets a word.'),
('No is an answer.','You leave it, and tomorrow starts clean.'),
('It notices a pattern.','Once is a bad day. Three times in a fortnight is another conversation: <a href="#up">What’s up?</a>')])
h('What you decide')
p('Whether to go. What to do instead. After a gap, what the event is for now.')
h('What it keeps')
p('What you said, what you did, and how it felt afterwards. That is what makes the next push a fair one. Days off are kept with their reason, if you gave one.')
h('It goes wrong if')
rules([('It nags.','Then you stop opening it.'),('It always lets you off.','Kind words are no use to somebody who needed a push.'),('It pushes somebody who is ill.','That is the worst mistake it could make here.'),('It insists on an answer every day.','It becomes a form.'),('You learn which button gets you off.','That is all right. You’re only fooling yourself, and it is your training.')])
h('In the design today')
p('<a href="#home">Today</a> has <i>I’m not up to it</i> and <i>I’m unwell</i>, and it was right to give them different answers. But the first one says <i>That’s all right. Any of these is a good answer</i>, whatever the reason. It never pushes, and it never says what happened the last few times. Coming back after a gap isn’t drawn.')
h('Still to settle')
rules([('How hard to push, and who says so.','Some people want it blunt, and some don’t want it at all. You could tell it which.'),('What to do before there is a record.','The first few times, it has only your own words to go on.'),('How it knows a gap matters.','It depends on the event, and on what was missed.')])

ch('after-session',T,'How did that go?','A coach looks at what you did, and leaves a comment. This is that comment.')
h('What sets it off')
p('A session comes in. You’re still in your kit, and this is when you’ll remember how it was. So it asks on <a href="#two">your phone</a>, if you’ve been outside.')
h('How it goes')
steps([
('How did it feel?','One tap, before any numbers: RPE, or reps in reserve (RIR) in the gym. Once you’ve seen that you were 8 W short, you’ll say it felt bad.'),
('What GC4 saw','One or two lines, on the activity, where a coach would write them.'),
('A question, if there is one','Only when the answer would change something.')])
h('What it might say')
tab(['What happened','What GC4 says'],[
['You did what you set out to do','All five, and the last was as quick as the first. In November you faded on the fourth'],
['You gave it everything','312 W for the last 2 km. That is the best you’ve done at the end of a ride since August'],
['You had a number to hold, and came up short','The last two were well down. Was it the legs, the heat, or the number?'],
['You cut it short','You stopped after 40 minutes. Everything all right?'],
['You held back when it was hard to','You kept that easy all the way, even on the climb. That is what makes Thursday possible'],
['You went hard on an easy day','That was meant to be easy, and it wasn’t. It will come out of Thursday’s session. If you feel that good, tell me first, and we’ll swap the two'],
['You did something else','That wasn’t the plan, and it looked like more fun. Most of the work was there too'],
['Nothing much','<i>Nothing. Not every ride needs a remark</i>']])
p('When the target was effort, you can’t come up short. You did it, and the power says how you’re getting on. When it was a number, coming up short is a question, and not a verdict. The number may have been wrong. And going too hard on an easy day isn’t beating the target. Many keen people need telling that.')
h('Better than a coach, and not as good','Most coaches do this from far away, in a line or two, a day later.')
tab(['GC4 can','GC4 can’t'],[
['Answer while you’re still in your kit','Be pleased for you'],
['See every second of it, and every time you’ve done it before','Hear in your voice that something is wrong'],
['Do it after every session, and never be too busy','Know what you didn’t say']])
p('So it leans on what it is good at. <i>Well done</i> from a computer isn’t worth much. <i>The last was as quick as the first, and in November you faded</i> is worth a lot.')
h('What has to be true')
rules([
('How it felt comes first,','and it can be skipped.'),
('Praise is for something you did.','It names the thing, or it says nothing.'),
('It compares you with you.','The same session, last time.'),
('It asks why before it says why.','It can’t tell a bad night from a bad target.'),
('It judges by what the session was for.','An easy ride went well if it was easy, and that deserves a word as much as a record does.'),
('What you answer is used.','If you say it was the heat, it doesn’t count against you.')])
h('What you decide')
p('What really happened. Whether the target should change.')
h('What it keeps')
p('How it felt, what you said about it, and its own comment, all with the activity. You can write back, as you would to a coach.')
h('It goes wrong if')
rules([('It praises everything.','Then it praises nothing.'),('It marks your homework.','A grade on every ride takes the fun out of all of them.'),('It treats the target as the truth.','It was a guess, too.')])
h('In the design today')
p('<a href="#how">How it went</a> has the one tap for how hard it felt, shows what is usual for that session, and asks what happened when one was missed. But the tap can come after you’ve seen the numbers, there is no comment on the activity, and nothing notices an easy day ridden hard.')
h('Still to settle')
rules([('How often it should have something to say.','Every time is too often.')])

ch('weekly',T,'How are we getting on?','A few minutes every week. How was it, where are we in this phase, and do we change anything?')
h('What sets it off')
p('The end of the week, on a day you choose. If you don’t turn up, it waits, and doesn’t pile up.')
h('How it goes')
steps([
('How was the week?','Did it fit? Are you tired? Still enjoying it? You go first.'),
('What did we do?','What you did, beside what we said. A sentence, and not a score.'),
('Where are we in this phase?','What it is for, and how far along that is.'),
('Same again, or change?','Most weeks, same again.'),
('What matters next week?','Two or three things. And is there anything coming up at work or at home?')])
h('Longer, shorter, or move on','Most weeks the dates stay as they are. Changing them is a bigger thing than changing a workout, so GC4 has to have a reason.')
tab(['What you see','What GC4 might suggest'],[
['The job is done early','Keep the dates and go a bit further, or agree to start the next one sooner'],
['It is coming along, and needs longer','Two more weeks here. They come out of the next phase, and here is what that costs'],
['It isn’t moving, and you’re tired','Take the easy week now, then look again. That is often all it needs'],
['It isn’t moving, and you’re fresh','Do more of it, or try another way. You’ve given it long enough to know'],
['You’ve gone off it','Change it. A phase you dread is a phase you’ll skip']])
p('The event doesn’t move, so a week added here is a week taken from somewhere. GC4 always shows both halves. And the easy weeks before the event aren’t there to be raided.')
h('Adjust, or start again?')
tab(['What happened','What to do'],[
['<b>You missed a few sessions</b>','Find out why, and adjust. Change how much or how hard. The shape of the plan stays'],
['<b>You were ill or hurt, for more than a few days</b>','Make a new plan, from where you are now. And ask if <a href="#goal">the goal is still right</a>']])
p('Most weeks it is the first. A plan that is torn up every Sunday isn’t a plan.')
h('Is it working?','You’ll want to know every week. Most weeks, nobody can say.')
p('Fitness changes over weeks, and the numbers wobble by more than a week can add. CP is only known to within about 11 W either way for the rider in this book. A verdict every Sunday would mostly be noise, good and bad.','So GC4 has three answers, and the last one is normal: <b>yes, and here is the evidence</b>; <b>no, and here is what I’d change</b>; <b>too soon to tell, and here is when we’ll know</b>.')
tab(['How long','What it can tell you'],[
['<b>In a week</b>','If you did it, how you feel, and if it fits your life'],
['<b>In a few weeks</b>','If the same session has got easier, or quicker'],
['<b>At a check</b>','If you’re really better: a race, a test, a climb you know, or the hard effort that ends a session']])
h('What it might say')
say('You did four of five, and swapped one for a ride with friends. You said Thursday felt harder than usual, and so did last Thursday.','This phase is for raising your top end. Your one-minute power is up a little, and I can’t tell yet if that is real. The test on the 24th will say.','<b>I’d take the easy week now, and leave out Tuesday’s hard one. The dates stay as they are. All right with you?</b>')
h('What has to be true')
rules([
('You speak before the numbers do.','How the week was is the first thing, and it can end the conversation.'),
('It says how sure it is,','and <i>too soon to tell</i> comes with a date.'),
('It never changes a phase without you.','It suggests, shows what moves, and you agree.'),
('It changes one thing at a time.','Otherwise nobody knows what worked.'),
('It doesn’t panic.','One bad week isn’t a trend, and nor is one good one.'),
('It keeps an eye on more than fitness.','Health, enjoyment and belief can end a season quicker than a poor test.')])
h('What you decide')
p('Same again, or change. How long this phase runs. What next week can hold.')
h('What it keeps')
p('What you said, what you both agreed, and why. Next week starts from there.')
h('It goes wrong if')
rules([('It is a report.','You’ll read two of them.'),('It fiddles.','A plan that changes every week isn’t a plan.'),('It keeps going because the plan says so.','That is the other way to be wrong.'),('It says yes to keep you happy.','You’ll find out on the day.')])
h('In the design today')
p('The pieces are there: <a href="#how">How it went</a> for the week, <a href="#trends">Trends</a> for the evidence, and the <a href="#calendar">Calendar</a> for dragging a phase longer. Nothing brings them together into five minutes on a Sunday. A phase doesn’t know its job, so nothing can say if it is done. And when one phase is dragged into the next, nothing shows what gives way.')
h('Still to settle')
rules([('How to tell that a phase has done its job.','Each kind of phase needs its own evidence, and that needs research.'),('How long to give something before calling it.','<a href="#sci-defaults">Six weeks</a> is where it starts. Sooner, and a small gain can’t be told from nothing.'),('What to say to people who hardly change.','For somebody well trained, holding steady may be the success.')])

ch('the-day',T,'The day','A plan for how to spend what you’ve got, then reassurance, and then, whatever happens, a celebration.')
h('What sets it off')
p('First, a few weeks out, when it’s time to work out how to ride or run it. Then again in the last few days. You feel flat, your knee has started to ache, and you’re sure that you haven’t done enough. That is normal, and nearly everybody has it.')
h('Weeks before: a pacing plan','Being ready means knowing how you’ll spend what you’ve got. This part is new. GC has nothing like it.')
p('It brings everything together: the course, the wind, your CP and W′, and for a rider, how fast your position is. <a href="#aerolab">Aerolab</a> measures the position, and <a href="#pacing">Pacing</a> uses it.')
steps([
('Make it early','Six weeks before, say, while there is time to try it. It gives you a time that adds up, and not a hope.'),
('See what helps most','More power, a better position, or the same legs spent better. A lower CdA is speed without any more fitness.'),
('Rehearse it','Ride part of it, or a road like it. The position only counts if you can hold it for that long, and eat in it.'),
('Make it small','A few numbers that you can remember when you’re tired.'),
('Check it, the week before','With your numbers as they are now, and again when you know the wind.')])
say('At 183 W on the flat, and no more than 210 on the climbs, I get 2:46 for the bike, and legs left to run on.','You’ve held that position for an hour, and never for longer. The plan needs nearly three.','<b>Shall we put it into the long ride on Saturday, and see?</b>')
p('Runners need one just as much. It is simpler, and harder to stick to: the first few kilometres should feel too slow.','It is a plan, so it is wrong. It says what to do if you feel better than expected, or worse, and it never knows more than you do on the day.')
h('The last few days')
p('A coach’s job here is to calm you down, and to stop you doing anything silly. No tests, no last hard session, and nothing new.')
say('You’ve done the work. Forty-one runs since January. The longest was 32 km, and you ran home. You’ve practised eating, and you’ve run in the rain.','Feeling flat this week means nothing. So does feeling great.','<b>There is nothing left to do but get there.</b>')
p('It reassures you with what you did, and not with a forecast. You can’t argue with 41 runs.')
h('What to expect')
p('The levels of success you agreed at the start come back now. If things have changed, it says so before the day, and not after it.')
say('It’s going to be 24 degrees, so I’d let go of four hours. Start at 5:55 a kilometre, and see how you are at 30.','A finish in that heat, on three hours a week, is something to be proud of.')
h('On the day')
p('Your computer is at home, and you aren’t. So <a href="#two">your phone</a> has something small enough to remember: how to start, when to eat, what to do if it goes wrong, and why you wanted this. On paper, or on your watch.','That morning it has nothing new to tell you.')
h('That evening')
p('You did it, whatever it was. GC4 says so first, with the level you reached, and says what was good about it. No splits, and no <i>but</i>.')
tab(['What happened','What it says'],[
['You went under four hours','You did it. All of it'],
['You finished in 4:22','A marathon, in 24 degrees. In January you hadn’t run past 10 km'],
['You walked the last hour','You could have stopped, and you didn’t'],
['You didn’t finish, or didn’t start','I’m sorry. That is a hard day. It doesn’t undo the six months']])
p('What went wrong can wait. Nobody judges a race fairly while their legs still hurt. <a href="#learn">What did we learn?</a> comes a week or so later, when you’re ready.')
h('What has to be true')
rules([
('The pacing plan is tried before it is trusted.','And it is small enough to remember.'),
('There is one plan for the day.','The event, the pacing, and what you carry all say the same.'),
('It reassures with facts.','Things you did, that you’ll recognise.'),
('It never brings new worry.','In the last few days, it says only what you can still act on.'),
('Expectations change before the day.','The weather, a cold, a poor week: it says so, and moves you to another level.'),
('It is honest if you shouldn’t start.','If you’re ill or hurt, it says so plainly.'),
('The first words afterwards are kind.','And they name something real.'),
('A hard day isn’t dressed up.','Some days are just bad, and it says that too.')])
h('What you decide')
p('Whether to start. Which level you’re going for. When you’re ready to talk about it.')
h('What it keeps')
p('What you expected, what you did, and what you said that evening. It is worth having a week later, when you remember it differently.')
h('It goes wrong if')
rules([('It gives you homework.','A page of numbers the night before is no comfort.'),('It congratulates you on a day you hated.','Ask first.'),('It starts on the splits.','Not tonight.')])
h('In the design today')
p('Home already knows that this week is different: <i>Less now, and that’s right</i>, and <i>Feeling flat this week means nothing</i>. It shows the numbers for the day. It doesn’t remind you what you’ve done, bring back what you’d call success, or say anything that evening beyond <i>done</i>. A <a href="#pacing">Pacing</a> plan is drawn, and is one of the best things here, but <i>Keep this plan</i> has nowhere to go: the <a href="#event">event</a> has watts of its own, typed in, and the two can disagree. It is only for riding, so far. A short version to carry is in the <a href="#cases">use cases</a>, and isn’t drawn.')
h('Still to settle')
rules([('How right the pacing is.','Nothing in it has been compared with a real ride yet, and that comes before anybody races on it.'),('A pacing plan for running,','and for a triathlon as a whole. What you spend on the bike, you don’t have for the run.'),('How it asks about a day that went badly,','without assuming that it did.'),('What to say about the weather,','and how many days before it is worth saying.')])

ch('learn',T,'What did we learn?','The wash-up, a week or so after. What went well, what didn’t, why, and what we do now.')
h('What sets it off')
p('Your legs have stopped hurting, and you’ve told the story a few times. If you’re not ready, it waits.')
h('How it goes')
steps([
('How do you feel about it now?','You go first. What you wrote that evening is there to compare.'),
('What did we say success would be?','It opens your list from <a href="#take">What will this take?</a>, and not the finishing time.'),
('What went well?','Always first, and always something. It is as useful as what went wrong.'),
('What didn’t, and why?','Looking for the reason, and not for somebody to blame.'),
('What did we learn about you?','That is the part that lasts.'),
('What now?','Time to recover and reset, first of all.')])
h('Getting to the real reason','People blame the weather, or they blame themselves. It is often neither.')
p('So it goes through what could explain it, in order, before it asks you to.')
tab(['Was it','What it looks at'],[
['<b>The day?</b>','Temperature, altitude, wind'],
['<b>How you paced it?</b>','What you did against your pacing plan, part by part, and the start most of all'],
['<b>Running out?</b>','What you ate and drank. It mostly has to ask'],
['<b>Your body?</b>','HR against power or pace, RPE, how tired you were before you started, HRV, sleep'],
['<b>The build-up?</b>','What was missed, what was too much, and if you rested'],
['<b>The target?</b>','What we agreed, and what it rested on. That one is on GC4'],
['<b>None of those?</b>','<i>I can’t see it from here. What happened?</i>']])
p('The last one is a real question. Perhaps you didn’t fancy the hurt that day, perhaps something at home was on your mind, or perhaps GC4 just can’t see it. It is fine to say <i>I don’t know</i>.','More than one can be true. Heat and a fast start make each other worse.')
h('What it might say')
say('You wanted under four hours, or under 4:30. You ran 4:22, so that’s a very good day by your own list.','You held your pace to 28 km, and lost most of the time after 32. It was 24 degrees, and you’d never run in more than 16. You’d practised eating every half hour, and you say you stopped at 25 km.','I think the eating cost you most, and the heat some of it. I can’t split the two. The speed was there.','<b>Does that sound right to you?</b>')
h('What to do with it')
tab(['What we learned','What it changes'],[
['Something you can train','It goes into next year’s phases'],
['Something you can practise','Eating, pacing, starting in the cold: a small goal, with a date'],
['Something nobody could help','Let it go. Some days are just hot'],
['Something about you','It goes with <a href="#noticed">what GC4 has noticed</a>, if you agree'],
['Something about the plan','GC4 does it differently']])
p('Then you recover, and reset. That is a phase with a job, like any other: a few weeks with no plan to speak of, doing what you like, until you want to train again. Skipping it is how people arrive at the next season already tired. When you’re ready, it starts again with <a href="#take">What will this take?</a>, and you aren’t starting from nothing.')
h('What has to be true')
rules([
('It uses your list,','and not the clock.'),
('It looks before it asks.','And it says what it looked at.'),
('It says how sure it is.','One race can’t prove much. <i>Probably</i> is an honest word.'),
('It owns its part.','If the target was too high, or the build too steep, it says so.'),
('What went well gets the same care.','You want to be able to do it again.'),
('You have the last word on why.','You were there.'),
('It ends with one or two things,','and not a list of nine.')])
h('What you decide')
p('What really happened. What is worth keeping. When to think about the next one, if there is one.')
h('What it keeps')
p('The result, what it was like, the reasons you agreed on, and the one or two things to do about them. Next time you enter something like it, they come back.')
h('It goes wrong if')
rules([('It comes too soon.','Nobody is fair on the Sunday night.'),('It finds a reason for everything.','Some days have none.'),('It turns into blame.','Yours or anybody’s.'),('Nothing comes of it.','Then it was only a report.')])
h('In the design today')
p('An <a href="#event">event</a> stops at the start line. It has no result, no reasons and nothing learned, and nothing carries over to the next one. The evidence is mostly there: temperature, altitude, HR and power are in the recording, and <a href="#activities">Compare</a> can put two days side by side.')
h('Still to settle')
rules([('How much of a bad day each reason can explain.','Heat and altitude have been studied. The rest is harder.'),('How to ask about food and drink','without making it a diary.')])

ch('up',T,'What’s up?','Something isn’t right. Sometimes you know, and sometimes the signs are there before you do.')
h('What sets it off')
p('You’ve skipped a few. Or sessions that used to be easy aren’t. Or you’ve said <i>I don’t fancy it</i> three times in a fortnight. Or you just press it, because you’d like to talk about it.')
h('First, what is normal for you?','None of this works without it.')
p('GC4 learns your usual at rest, at work, and in yourself. <a href="#normal">What is normal for you</a> says how.')
p('A resting heart rate of 58 is high for one person and low for another. An RPE of 7 for that session might be just as it always is. So GC4 compares you with you, in the same sort of conditions, and it has to know how good that comparison is.')
tab(['','For example','What it can say'],[
['<b>It knows your normal</b>','Your Tuesday intervals, done thirty times','<i>That felt harder than it usually does</i>'],
['<b>It has something near</b>','You’ve ridden at 28 degrees, and today it is 33','<i>Higher than I’d expect, but I’m guessing a bit</i>'],
['<b>It has never seen this</b>','Your first ride in the Alps, or 40 degrees in Majorca','<i>I don’t know what’s normal for you here. Go by feel, and we’ll know more tonight</i>']])
p('A first time isn’t a warning. It is how normal gets made. GC4 can say what usually happens to people at 2,000 m or in that heat, with plenty of doubt, and it says that this is from other people and not from you.','Normal moves, too. As you get fitter, your HR drops for the same power, and that isn’t a warning either. And if you were worn out for months, then that wasn’t normal, however usual it had become.')
h('The same easy effort, every week')
p('The quickest way to know your normal is to do one thing the same way, often. Ten minutes at the same steady power, as your usual warm-up, will do. It isn’t hard, so it costs nothing. If your HR or how it feels drifts away from usual, that shows here before it shows anywhere else.')
h('What the signs say','One on its own says little. It is when they disagree that you learn something.')
tab(['What it sees','What it may mean'],[
['HR lower than usual for the power, and it felt <b>easier</b>','You’re getting fitter'],
['HR lower than usual for the power, and it felt <b>harder</b>','You’re tired. Going by HR alone, you’d have it backwards'],
['HR higher than usual, and it felt harder','Heat, not enough to drink, or something coming'],
['Everything normal, and you feel awful','Believe you. Ask about sleep, work and home'],
['You do every session, and enjoy none of them','Doing too much, or the wrong thing. Don’t wait for a missed one'],
['Tired before you start, day after day','You aren’t recovering, whatever each session looked like'],
['Form (TSB) a long way below nought','You may have added load too soon. Look at the other signs']])
p('How hard a session felt (RPE [[borg]]) and how tired you are now (ROF, a rating of fatigue [[micklewright]]) are two different things, and both are worth a tap. In the gym, reps in reserve (RIR) does the same job. <a href="https://pmc.ncbi.nlm.nih.gov/articles/PMC4789708">A review of 56 studies</a> found that what athletes said tracked their training better than the usual measurements did, and that the two often didn’t match. So what you say counts for most, and the measurements help.')
h('Before you know it yourself','Sometimes the signs come first.')
p('But they’re easy to read too much into. <a href="https://link.springer.com/article/10.1007/s40279-016-0484-2">One review</a> found that resting HRV went up a little when people got fitter, and up a little when they were overdoing it as well. So one odd morning means nothing. A few signs together, over a few days, are worth a word.')
say('Three things have been a bit off since Tuesday. Your resting heart rate is up, you’ve slept less, and both rides felt harder than usual.','It may be nothing.','<b>How are you feeling?</b>')
p('It asks. It never says that you’re ill, or going to be.')
h('Then what?')
tab(['If it is','Then'],[
['<b>Tiredness</b>','Rest now, properly, and look at why. The plan may be too much'],
['<b>Illness or injury</b>','Stop. GC4 doesn’t diagnose. It says when to see somebody who can'],
['<b>Boredom</b>','Change something: the route, the company, the sport, the phase'],
['<b>Life</b>','Do less, and don’t count it. Come back when you can'],
['<b>Doubt</b>','Look back at what you’ve done. You may have forgotten how far you’ve come'],
['<b>You’ve stopped wanting it</b>','That is allowed. <a href="#goal">Is the goal still right?</a>'],
['<b>More than training</b>','That is bigger than an app. Talk to somebody you trust, or a doctor']])
h('What has to be true')
rules([
('It compares you with you,','in conditions like these, and says when it has nothing to compare with.'),
('It needs more than one sign,','over more than one day, before it speaks first.'),
('How you feel outranks the numbers.','In both directions, unless you’re hiding it from yourself. Then it says what it sees, once.'),
('It works with what you give it.','Nobody has to wear a watch in bed. Less to go on means more doubt, and it says so.'),
('It never frightens you.','No red, no alarm, and no score for the morning.'),
('It is never a diagnosis.','It has some signs, and you have a doctor.')])
h('What you decide')
p('Whether it’s on to something. What it is, if you know. What to do about it.')
h('What it keeps')
p('What the signs were, what you said, and what it turned out to be. That is how it learns which signs mean something for you.')
h('It goes wrong if')
rules([('It cries wolf.','Twice, and you’ll never listen again.'),('It makes you anxious.','Some people sleep worse for being told how they slept.'),('It takes a first time for a warning.','You’re not ill. You’re in Majorca.'),('It uses somebody else’s normal.','Then it is wrong about nearly everyone.')])
h('In the design today')
p('GC4 has more of this than you’d think. <a href="#how">How it went</a> marks what is usual for each session, and Home reads <i>harder than usual</i> as a sign of being run down. RPE, HRV and temperature are in GC now, and sleep can come from Garmin. What is missing: how tired you are (ROF), reps in reserve, anything about food and drink, <i>usual</i> for the conditions and not only for the session, and saying plainly <i>I haven’t seen this before</i>.')
h('Still to settle')
rules([('How many times make a normal.','And how near is near enough, for heat or height.'),('Which signs together are worth a word.','It needs real data, and people who know it.'),('How to ask for more taps','without it turning into a form.')])

ch('goal',T,'Is the goal still right?','Something has changed. So the deal is made again, before the day and not after it.')
h('What sets it off')
p('A check came in well short, or far better than anybody expected. You’ve lost three weeks to illness. The job has changed. Or you’ve gone off the idea, and haven’t said so.')
p('It isn’t always bad news. A goal can be too small as well.')
h('How it goes')
steps([
('What has changed?','Said plainly, with what it rests on.'),
('Is it a blip?','One poor check may only be a poor day. If so, wait for another, and say when.'),
('What does it mean for the day?','The odds now, beside the odds when you agreed.'),
('Why did you want it?','You told GC4 at the start. Is that still true?'),
('So what do we want it to be now?','You choose, and it helps with whichever you choose.')])
h('The ways on')
tab(['','What it means'],[
['<b>Keep it</b>','You know the odds, and you want to try. Then we go for it properly'],
['<b>Move down a level</b>','To one that you wrote yourself, before any of this'],
['<b>Go and enjoy it</b>','No target. Run with a friend, or ride it for the view'],
['<b>Move the date</b>','The same goal, with more time'],
['<b>Leave it</b>','And pick something you’d like better'],
['<b>Aim higher</b>','You’re ahead. There is no need to, but you could']])
h('What it might say')
say('The half came in at 2:04. For under four hours I’d hoped for about 1:52, and it was a cool, flat day, so I don’t think that was bad luck.','Four hours is a long way off now. Under 4:30 is still a good day out, and it was on your list from the start.','You said this was for the charity, with your friends, and not for the time.','<b>Shall we go for 4:30, and enjoy it?</b>')
h('What has to be true')
rules([
('It says so in time.','While there is still something to be done about it.'),
('One bad day isn’t enough.','And three in a row is.'),
('It is honest about the odds,','and leaves the choice to you.'),
('It never lowers a goal by itself,','or lets one slide without a word.'),
('It comes back to why.','The reason often survives when the time doesn’t.'),
('Changing your mind isn’t failing.','The plan changes to suit you, and so does the goal.')])
h('What you decide')
p('All of it.')
h('What it keeps')
p('What it was, what it is now, and why you changed it. <a href="#learn">What did we learn?</a> judges you by the new one, and remembers the old one.')
h('It goes wrong if')
rules([('It says nothing.','And you find out at 30 km.'),('It gives up before you do.','If you want to try, it is on your side.'),('It keeps on asking.','You’ve answered. It’s settled until something else changes.'),('It makes the smaller goal sound small.','It’s still a marathon.')])
h('In the design today')
p('<a href="#load">Load</a> says when a target can’t be met inside your limits, and offers <i>Aim for what fits</i>. That is this conversation, held by a calculator. It goes by load alone, it knows only one target, and it doesn’t know why you wanted it.')
h('Still to settle')
rules([('How short is too short.','It depends on the check, and on how much time is left.'),('How often it can bring it up.','Once for each thing that changes, perhaps.')])

ch('noticed',T,'What GC4 has noticed about you','A coach is always making a quiet assessment. GC4 does as well, and you can read it.')
h('What a coach is watching','This isn’t a conversation. It is what builds up under all of them, and it is why the advice gets better.')
tab(['A coach watches','GC4 can only see what it leaves behind','What it changes'],[
['<b>Talent</b>','How much you improve, how fast, and from what','What it suggests, and how soon to expect anything'],
['<b>Motivation</b>','If you turn up, what you choose when you have a choice, and if you’re still enjoying it','When to offer something fun, and when to ask what’s up'],
['<b>Discipline</b>','If you do what you agreed, and if you hold back when you should','How much to plan, and how firm to be']])
h('Discipline is the one that matters','Motivation is about today. Discipline is about the deal.')
p('Motivation isn’t always on your side. It is what makes you go hard on an easy day because you feel good, and spoil the hard day it was for. It is what stops you resting when you should. People who care this much burn out by doing too much, and not by doing too little.')
tab(['Discipline is','For example'],[
['<b>Going when you don’t feel like it</b>','The wet Tuesday'],
['<b>Holding back when you do</b>','The easy day that stays easy, and the day off you didn’t want'],
['<b>Changing the deal out loud</b>','<i>I feel great. Can we swap these two?</i>']])
p('The plan is always wrong, so discipline can’t mean obeying it. It means that you don’t break the deal without saying so. Somebody who never misses a session, and rides every easy day hard, is the one to worry about.')
h('How it keeps track','By what happened to each thing you agreed, and by how keen you were. In counts and words, and never as a score.')
tab(['Discipline','What GC4 looks at','For example'],[
['<b>You went</b>','Sessions done, out of those agreed','22 of 26, in eight weeks'],
['<b>You held back</b>','Easy days that stayed easy, and rest days that were rest','6 easy days of 11 stayed easy'],
['<b>You changed it out loud</b>','Swaps you agreed first, against ones that just happened','3 agreed, and 1 that wasn’t'],
['<b>You came back</b>','How long after a gap','Two days after the last one']])
tab(['Motivation','What GC4 looks at','Which way it can go wrong'],[
['<b>How keen you say you are</b>','One tap, if you feel like it','Falling for weeks'],
['<b>What you choose</b>','The harder or the easier, when you’re offered both','Always the easier. Or always the harder'],
['<b>Extras</b>','Things you did that nobody asked for','None at all, when you used to. Or far too many'],
['<b>Putting it off</b>','How often a session slips to later in the day, or to tomorrow','More than is usual for you'],
['<b>What you say</b>','<i>I don’t fancy it</i>, how much you write, and if you’ve stopped','Gone quiet']])
p('Discipline can be counted, because there is an agreement to count against. That is one more reason for a session to say what it is for, and for a change to be written down.','Motivation can’t be seen. All of these are hints, and GC4 treats them as hints. So it compares them with <a href="#normal">what is normal for you</a>, and it asks.')
say('Eight weeks ago you were adding rides. This month you’ve taken the easier one every time, and put off four sessions until the next day. You still did them all.','<b>Are you tired, or is it getting dull?</b>')
p('That one matters. Somebody with good discipline can keep going long after the pleasure has gone, and every session still shows as done. Losing interest is also one of the early signs of doing too much. So when motivation drops and discipline holds, GC4 doesn’t say well done. It asks <a href="#up">what’s up</a>.')
tab(['','Discipline holds','Discipline slips'],[
['<b>Motivation is high</b>','Good. Leave well alone','You’re doing too much, and ignoring the easy days. Hold you back'],
['<b>Motivation is low</b>','The one to worry about. Ask','Is it the plan, life, or the wrong goal? Look at those before you']])
h('The blue line','Fitness, on the Performance Management Chart. A good signpost, and a bad thing to chase.')
p('The blue line has earned its place. When you train steadily and it goes up, you’re usually getting fitter as well. And when Form (TSB) goes a long way below nought, you’ve often added load too soon. A coach looks at both.','The trap is to chase it, and plenty of people who train themselves do. It goes up when you do more, and down when you rest. So if the line is the goal, a rest week looks like a loss, and there is always a reason to do a bit more.')
tab(['As a signpost','As a goal'],[
['It is climbing steadily. Good, keep going','It must go up every week'],
['It is climbing fast, and Form is very low. Ease off before you’re made to','I can take it. One more week'],
['It drops before an event. That is what easing off looks like','I’m losing fitness'],
['It is as high as last year, and you’re no quicker. Try something else','It needs to be higher']])
p('So GC4 shows it, uses it to warn you, and never makes it the thing to reach. And it is careful what it praises.')
tab(['It makes no fuss of','It does notice'],[
['Fitness going up, for its own sake','The same session getting easier'],
['More hours or more load than last week','The week you agreed, done'],
['Days in a row','Coming back after a gap'],
['A record on an easy day','An easy day that stayed easy'],
['Being tired','Resting when it was hard to']])
h('What you’d read')
say('You nearly always do your long rides, and often skip Fridays.','Your easy rides are too hard about half the time, mostly when you ride with others.','You’ve got better from long, steady work, two years running. The short, hard block in spring didn’t show much, and you were ill for part of it.','You say you’re fine when you’re tired. Twice last year you said so in the week before you got ill.')
p('It says what happened, and what each line rests on. It doesn’t say what sort of person you are. <i>You often skip Fridays</i> is useful, and may only mean that Friday is a bad day for it. <i>You lack discipline</i> is a verdict, and may well be wrong.')
h('What has to be true')
rules([
('It blames the plan first.','If you skip a third of it, the plan probably doesn’t fit.'),
('It is never a secret.','It doesn’t bring it up, and it is always there to read.'),
('You can put it right, or remove it.','<i>Fridays are the kids</i> is worth more than the pattern.'),
('It has no scores.','Nobody gets six out of ten for motivation.'),
('It never leaves your computer','unless you send it.'),
('It can change its mind.','People do. What you were like three years ago counts for less.'),
('It says how sure it is.','Twice is a coincidence.'),
('It is kind about talent.','It says what has worked for you, and never what you haven’t got.')])
h('What it is for')
p('It makes the prescription fit, the push fair, and the odds honest. And next year starts from here. What you learned about one race is soon out of date. What you learned about yourself isn’t.')
h('It goes wrong if')
rules([('It feels like being watched.','Then you’ll stop telling it the truth.'),('It decides who you are.','And then only sees what fits.'),('It turns into a school report.','Nobody asked for one.')])
h('In the design today')
p('There is no such page. Home already has no streaks, no badges and no readiness score, and Fitness is never a target or a headline. <a href="#load">Load</a> warns when it climbs too fast. But it still answers every gap with more load, and nothing anywhere has a good word for holding back. <a href="#how">How it went</a> matches what you did with what was planned, and that is most of what discipline needs. Nothing looks at motivation at all.')
h('Still to settle')
rules([('How much it needs to see','before it says anything.'),('What happens when you share your training with a real coach.','They may want to read this, and that has to be up to you.')])
