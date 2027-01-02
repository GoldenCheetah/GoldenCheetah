from lib import *
from c_app import view,A
W='The whole app'
view('v-you','You','Everything GC4 knows about you, and what it only thinks. It’s the circle at the top of the rail.')
pic('you-can','Your own pages, with a list as every view has')
rules([('You.','<a href="#you-week">Your week</a>, what you like and have to be careful of, the basics, and weight and heart.'),('What you can do.','<a href="#abilities">Abilities, bests, what works for you, and what’s normal</a>.'),('The coach.','<a href="#coached">How you’re coached</a>, and how often it’s been right.'),('What you use.','<a href="#kit">Bikes, shoes and sensors</a>, and aero setups.'),('How you train, and your data.','Zones, finding intervals, and fitness and fatigue. Then accounts, backup, and taking it with you.')])
now('The athlete settings: eight pages of boxes, most of which nobody opens twice.')
p('<b>Settings</b>, at the foot of the rail, is about the app. This is about you, so it goes where you go.')

ch('you-week',A,'Your week, and what you like','Your life comes first, so this is where the plan starts.','drawn')
pic('you-week','Each day has a room, a kind, and how firm it is')
now('Nothing. The plan doesn’t know you have a job.')
rules([('You don’t fill it in.','It finds your week in what you’ve done, and asks if that’s how you like it.'),('Three ways a day can be:','<i>Fixed</i>, so the week is built round it. <i>Moves</i>, so it can go anywhere. <i>Never</i>, so it’s left alone.'),('Time you keep','is taken out of the plan, and nothing in it counts as missed.'),('Press a day to change it.','The coach asks what’s changed, and the plan changes with it.')])
h('Likes, beliefs, and care')
pic('you-like','Four short lists. If one of them disagrees with GC4, you win')
rules([('What you like','is what it offers first.'),('What you’d rather not','gets something else in its place.'),('What you believe about training','is planned for, and it says if it isn’t sure.'),('What to be careful of','stops a session from being offered at all. It isn’t a diagnosis, and it sends you to somebody who can give you one.')])
uses('DayCard','PropertyList','Coach')

ch('abilities',A,'What you can do','Four pages: abilities, bests, what works for you, and what’s normal.','research')
h('Abilities')
pic('you-can','Now, against your own floor, usual and best so far')
rules([('Your own history is the scale.','There’s no centile, and nobody else’s numbers.'),('The doubt is drawn.','The pale blue is how sure it is, and it’s as easy to see as the number.'),('Lasting is second,','right after what you can hold, because most days are decided by it.'),('One race gives you the rest.','Equal times and training paces, from <a href="#o-model">VDOT</a> [[daniels]]. It warns you that it’s hopeful for a marathon.')])
now('CP, and a chart of your CP. Running paces are in a calculator, in the Tools menu.')
h('Bests')
pic('you-bests','By length of time, by distance, or by year')
rules([('Strike out a glitch here,','and it’s out of everything that uses your bests.'),('The most you’ve ever done','is the other half: the longest, the hottest, the most eaten. It answers <i>have I ever done this?</i>, and an <a href="#event">event</a> looks here first.')])
h('What works for you')
pic('you-works','What each kind of training gave you, and for how many hours')
rules([('Only your own tests count,','before a phase and after it.'),('It says how sure it is,','and why not: “your hours went up as well”.'),('What a hard week does','is drawn once, from your own tests: tired first, better later. It tells you when the last useful one is.'),('What it has noticed','can be wrong, and you can say so.')])
h('What’s normal')
pic('you-normal','Where this week sits, in the band you usually make')
p('It’s what lets the coach see that you’re off. It’s a band and not a number, and it leaves out the days you were ill. <a href="#normal">How it’s learned</a>.')
uses('YourRange','Table','Segmented','RowActions')

ch('coached',A,'How you’re coached','How it talks to you, what it can do by itself, and how often it’s been right.','drawn')
pic('you-style','Change how it talks, and the example changes')
rules([('Tell me, or ask me.','Some people want to be told. Others want to be asked. It’s the same advice.'),('Hardly anything, when it matters, or a lot.','The example shows what you’ll get.'),('What it can do without asking','starts small: move an easy day, and shorten a session when you’re tired. It always says so, and you can undo it.'),('How often it’s been right.','What it said, and what happened, with the misses. If you’re going to take advice, you should be able to check it.')])
now('Nothing like it.')
uses('Segmented','Switch','Table')

ch('kit',A,'Bikes, shoes and sensors','One list of what you own, as far as it makes a difference to the numbers.','drawn')
pic('you-kit','It filled itself in, from the files')
rules([('You don’t type it in.','Files say which meter, and which watch. The distances add up by themselves.'),('The bike you ride hills on indoors','is one of your bikes, and not another one with its own weight.'),('Do your power meters agree?','It compares them on the rides that had both. So going indoors doesn’t look like losing fitness.'),('It isn’t a workshop.','It says what’s due, and leaves the rest to you.')])
now('A word you type on each ride, and a simulated bike with its own settings.')
uses('PropertyList','Switch','ScatterChart')

ch('the-deal',A,'The plan','Everything you’ve agreed, on one page: what for, round what life, how, and when.','drawn')
pic('plan-deal','1 to 4: what it’s for, your life, how we work together, and how you like to train')
pic('plan-deal2','5 and 6: the phases, and whether it’s enough')
now('Seasons and phases have a name and two dates. Nothing says what they’re for.')
rules([('It’s a deal, and not a prescription.','<i>Push back</i> and the coach asks what you don’t like, says what changing it costs, and shows you. Nothing changes until you agree.'),('Every version is kept,','with why it changed.'),('An aim doesn’t need a day.','<i>Ride up the big hill without stopping</i> sits beside the events.'),('Put another event first,','and it says what that costs the one you moved.'),('Five ways to train,','each with what it’s like to live with and how sure anybody is. There’s no right one.'),('Press a phase','and you see what it’s for, its mix, how you’ll know it worked, and your own week with its work in it.'),('Is it enough?','starts with how often, how long and how hard, beside what you’ve held before. <a href="#load">Load</a> is one press further.')])
pic('plan-push','Pushing back. The new one is on the page, and it isn’t agreed yet')
uses('PropertyList','Coach','PhaseAndEvent','Table')

ch('happened',A,'What happened','One activity, with the coach’s two lines, what was asked beside what you did, and how it felt.','drawn')
pic('act-what','The second tab in Activities')
now('The details are a form. What you were meant to do is in another view.')
rules([('The coach says something,','as one would underneath it. It’s short, and mostly kind.'),('It says when easy wasn’t easy.','It’s <a href="#the-mix">the commonest mistake there is</a>, and it feels like progress. So it gets a line, and no telling off.'),('What was asked, and what you did,','step by step. Indoors or out.'),('Press a number','and it says what it rests on: counted, leaning on your threshold, or an estimate.'),('How it felt','is one press. It only asks who you were with and what you ate after a long or a hard one.'),('What you used','is filled in with the usual, and one press changes it.'),('This was a test. I blew up.','Two marks. A race is marked already, because <a href="#why">it’s the best test there is</a>. The first joins the test in the plan, and the second helps to fit your W′.'),('Pictures','are dropped on, and they’re shown here.')])
h('Lots at once')
pics(('many','Choose several','Tick them, do it once, and undo it once. Joining a ride in pieces is here too'),('came','What came in','Two copies of a ride are one ride. It says which session each one was, and you can say that’s wrong'))
p('All three are on the <b>+</b> at the top of the list: what came in, choose several, and what you’ve deleted in the last 30 days.')
uses('Coach','EffortField','Table','Segmented','TickBox','FileField')

ch('coach-talk',W,'The coach, in the app','Where you find it, what you can talk about, and what it can do.','research')
pic('load-coach','Beside you in Load. It moves the same weeks that you would')
rules([('It’s always in the same place:','at the foot of the list. Press <i>Talk</i>, and it takes the list’s place. On Home it has a button, as there’s no list.'),('It talks about what’s on the screen.','In Load it knows your target. In Aero it knows which lap doesn’t fit.'),('It can do things, and not only say them.','It clears days, moves a session, fills the weeks. Each can be put back.'),('You answer by pressing.','So it never misunderstands, and you never stare at an empty box.'),('Don’t talk to me','leaves one small line. Everything still works by hand.')])
h('What you can talk about')
tab(['Conversation','Where it starts','What it can do'],[
['<a href="#meet">Getting to know you</a>','<a href="#hello">The first ten minutes</a>','Fills in your week, your numbers and what to be careful of'],
['<a href="#take">What will this take?</a>','<a href="#event">Event</a>','Sets each demand beside what you’ve shown'],
['<a href="#aims">Small steps</a>','<a href="#event">Event</a>, <a href="#the-deal">The plan</a>','Adds a test, a smaller event or a first'],
['<a href="#road">How shall we go about it?</a>','<a href="#the-deal">The plan</a>, <a href="#load">Load</a>','Offers a change, and says what it costs'],
['<a href="#daily">How are you today?</a>','<a href="#home">Home</a>, and the phone','Makes today easier, or clears it'],
['<a href="#after-session">How did that go?</a>','<a href="#activities">Activities</a>','Keeps how it felt, and says if that’s usual for you'],
['<a href="#weekly">How are we getting on?</a>','<a href="#home">Home</a>, on the day you chose','Makes next week lighter, or leaves it'],
['<a href="#the-day">The day</a>','<a href="#event">Event</a>, <a href="#pacing">Pacing</a>','Writes the page you take with you'],
['<a href="#learn">What did we learn?</a>','<a href="#event">Event</a>, afterwards, and <a href="#home">Home</a>','Keeps what you learned, in your own pages'],
['<a href="#up">What’s up?</a>','<a href="#home">Home</a>','Clears the days, and adds what to be careful of. For a chest or a fever it says to see a doctor'],
['<a href="#goal">Is the goal still right?</a>','<a href="#home">Home</a>','Puts another goal on the plan, for you to agree'],
['<a href="#noticed">What has it noticed?</a>','<a href="#abilities">What works for you</a>','Stops using something, if you say it’s wrong']])
pics(('b-talk','Talking over the week','It asks first, and then it says'),('aero-coach','In Aero','It won’t let you trust a result with a bad lap in it'))
h('Still to be worked out')
rules([('Your own words.','In the first release you can only press. It’s never misunderstood, and it needs no AI. Typing or talking would be warmer, and can come after a trial.'),('What it says when it isn’t sure.','Most of the lines here are written for one made-up athlete.'),('How often it speaks first.','The rule so far: one line at a time, and never twice about the same thing.')])
