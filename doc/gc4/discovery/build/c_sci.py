from lib import *
from c_things import say
K='What is known'
BV='What GC4 believes'
ch('rests',BV,'What each belief rests on','GC4 has opinions. This says which of them come from studies, and which are only ours.')
p('The beliefs are on <a href="#why">the first page</a>. A belief can be a good one without a study behind it. It only has to say so.')
tab(['We believe','It rests on','How sure'],[
['<b>Discipline beats motivation, and talent is luck</b>','Coaches’ experience. That <a href="#sci-respond">people improve at different rates</a>, and partly by inheritance, is well shown','The luck, fairly. The rest is ours'],
['<b>Being ready is more than a set of numbers</b>','Experience. And <a href="#sci-long">what’s left after hours of riding</a> can’t be told from a fresh test','Fairly'],
['<b>How long matters as much as how hard</b>','<a href="#sci-long">Each trains what it trains</a>. Nobody has shown that one can stand in for the other','Fairly. It could be tested better'],
['<b>Easy isn’t lazy</b>','<a href="#sci-mix">The best endurance athletes</a> do most of their training at low intensity. That shows what they do, and not that it’s why they win','Fairly'],
['<b>Rest is where the training pays off</b>','It’s how training is thought to work, and nobody argues with it. <a href="#sci-rest">How much and when</a> is another matter','Very, for the idea. Not at all, for the details'],
['<b>Without tests, you’re guessing</b>','Plain sense','It isn’t that sort of claim'],
['<b>The best test is a race</b>','<a href="#sci-compete">People do go harder</a> against somebody. It’s less good for comparing one with the next, since no two are the same','Fairly, for harder. <i>Best</i> is ours'],
['<b>There are three levers, and no one number for them</b>','<a href="#load-is">Arithmetic</a>','Very, that something is lost. How much it matters is open'],
['<b>Your life comes first</b>','Plain sense. A plan that doesn’t fit isn’t followed','It’s ours'],
['<b>You should be enjoying this</b>','<a href="#sci-coach">People with a real say</a> in their training are better motivated, and happier','Fairly']])
h('Three kinds of page')
tab(['','What it says','If you disagree'],[
['<b>What GC4 believes</b>','Opinions','Say so. Yours go first'],
['<b>What is known</b>','What studies have found, and how sure anybody is','Show us a better study'],
['<b>The information model</b>','What GC4 knows about, and how the pieces join up. No opinions about training','Then something is missing, or joined up wrong']])
p('If a page starts arguing, it’s in the wrong place.')

ch('sci',K,'What is known','The studies behind GC4, what they found, and how far to trust them.')
p('Training science is young. Most studies are short, most have a few dozen people in them, and many of those were beginners. So each line here says how sure anybody can be, and the links go to the studies.')
tab(['The question','The short answer','How sure'],[
['<a href="#sci-mix">Is one mix better than another?</a>','Hardly, if at all','Fairly'],
['<a href="#sci-order">Does the order matter?</a>','Less than people think','Studies disagree'],
['<a href="#sci-long">Is a long ride more than a short hard one?</a>','It does something different','Fairly'],
['<a href="#sci-respond">Do some people just improve more?</a>','Yes. It isn’t fixed, and it isn’t one thing','Fairly'],
['<a href="#sci-compete">Do people go harder against somebody?</a>','Yes, by a few per cent','Fairly'],
['<a href="#sci-rest">How often to rest, what fades, and how little will do?</a>','Mostly custom, with a few good clues','Not very'],
['<a href="#sci-rest">How to get fresh for the day?</a>','About two weeks, half the volume, the same intensity','The best of the lot'],
['<a href="#sci-coach">What makes coaching work?</a>','Trust, and having a real say','Fairly. Mostly from work, and not from sport'],
['<a href="#sci-defaults">What are GC4’s own numbers based on?</a>','Some on studies, and some on habit','It depends. Each one says']])
h('How we use it')
rules([
('It sets where GC4 starts.','Your own record takes over as soon as there’s enough of it.'),
('One study is a clue.','Two that disagree are two clues.'),
('<i>We found nothing</i> is an answer.','It’s written down, and GC4 says <i>nobody knows</i>.'),
('It goes out of date.','Each page should be read again every year or two, by somebody who knows the subject.')])
note('<b>Not a proper review, and not verified yet.</b> Claude, an AI, chose these as questions came up, though many are well known to the team. They were read mostly as an abstract and not the whole paper. <a href="#references">References</a> says how much of each was read. The GoldenCheetah team will verify what’s said here before GC4 leans on any of it.')
p('Some studies are still in the pages that used them first: HRV and resting heart rate in <a href="#normal">What is normal for you</a> and <a href="#measures">Body measures</a>, and marathons in <a href="#take">What will this take?</a> and <a href="#daily">How are you today?</a>')

ch('sci-mix',K,'Is one mix better than another?','Pyramid, polarised or threshold. Less has been found than the arguments suggest.')
tab(['Study','What it found'],[
['<a href="https://pmc.ncbi.nlm.nih.gov/articles/PMC11329428">17 studies, 437 people</a>, 2024','Polarised did better for VO2max. Not for time trials, or anything else they measured. In studies over 12 weeks, even the VO2max advantage was gone'],
['<a href="https://lida.sport-iat.de/ta/Record/4091605?lng=de">A review of athletes’ own data</a>, 2025. Seiler was one of its authors','Taken together, no difference between polarised and a pyramid, for VO2max or time trials. But fitter people may gain more VO2max from polarised, and everybody else from a pyramid'],
['<a href="https://pubmed.ncbi.nlm.nih.gov/34792817/">60 trained runners, 16 weeks</a>, 2022','Every way worked. A pyramid first and then polarised worked best'],
['<a href="https://ntnuopen.ntnu.no/ntnu-xmlui/handle/11250/2444540">63 trained cyclists, 12 weeks</a>, 2016','The order of the hard sessions made no real difference']])
p('So any sensible approach works. If you don’t race for a living, a pyramid is a fair place to start. And a good reason to pick one is that you’ll stick to it. The last two don’t quite agree about order. They tested different things, in different sports, and each is one study.')

ch('sci-order',K,'Does the order matter?','Periodisation: doing the right thing at the right time of year. Everybody does it, and it’s hard to show that it helps.')
p('Tudor Bompa wrote <a href="https://us.humankinetics.com/products/periodization-6th-edition">the book most of this goes back to</a>, and Joe Friel made it popular with cyclists. Theirs is coaching knowledge, and not the result of trials. It gives <a href="#a-phase">a phase</a> its kind, and its name.')
h('What Seiler adds','Bompa asks what to do when. Stephen Seiler looked at what the best endurance athletes actually do, and then tested how much the order matters.')
tab(['What was found','What it means here'],[
['<a href="https://pubmed.ncbi.nlm.nih.gov/20861519/">About 80% of their sessions are low intensity</a>, and about 20% are high. They train 10 to 13 times a week','Nearly every phase is mostly low. What changes is <a href="#the-mix">what the rest is made of</a>'],
['<a href="https://ntnuopen.ntnu.no/ntnu-xmlui/handle/11250/2444540">63 trained cyclists</a> did the same hard work for 12 weeks, in three different orders. All three groups gained 5 to 10%, and the order made no real difference','GC4 mustn’t claim that its order is better. Doing it, and keeping on doing it, is what counts']])
p('So Bompa gives a phase its shape, and Seiler says how tightly to hold it. <b>GC4 is firm about keeping most of it low, and relaxed about the order.</b>')
p('Two warnings. The 80% comes from people who train every day and more. Somebody with three sessions a week may need more than one of them to be hard. And the test was about the order of hard sessions over 12 weeks, with the same work in total. It says nothing about rehearsing, resting before the event, or when to learn to eat. Those still have their time.')
p('<b>Another study disagrees.</b> <a href="https://pubmed.ncbi.nlm.nih.gov/34792817/">60 trained runners</a> did best when they changed from a pyramid to polarised halfway through 16 weeks. That was the order of two mixes, and the other was the order of hard sessions, so both may be right.')

ch('sci-long',K,'Is a long ride more than a short hard one?','It does something different. That much is fairly clear.')
p('What you can do fresh, and what’s left of it after hours of riding, are two separate things. Across studies, CP fell by <a href="https://pubmed.ncbi.nlm.nih.gov/37606604/">anything from 1% to 32%</a> after long or hard riding, depending on the person. And when <a href="https://www.utupub.fi/bitstreams/e59f4569-4768-4306-852f-396dd42a8b2d/download">35 beginners</a> did either a lot of low or a little high, the low group got better at low efforts, and couldn’t make up for the missing intensity with hours. We found no study showing that it works the other way round.')
rules([
('Researchers call it <i>durability</i>.','Most riders would call it endurance. The labs had measured people fresh, and needed a new word when the numbers fell after a few hours.'),
('The narrow meaning is useful.','Endurance is how long you can go. Durability is <b>how much of your power is left</b> when you’ve been going. Two riders with the same CP can be 30 W apart after four hours. We say <i>lasting</i>, for both.'),
('Hard work tires it sooner.','<a href="https://link.springer.com/article/10.1007/s00421-025-05885-0">A review of 21 studies</a> found that efforts above CP cost more power afterwards, for less work done, than lower ones.'),
('It starts sooner than you’d think.','<a href="https://pubmed.ncbi.nlm.nih.gov/31295069/">In one study</a> of riding fairly hard, CP hadn’t changed after 80 minutes, and was 9% lower after two hours.'),
('Eating makes a difference.','<a href="https://researchonline.ljmu.ac.uk/id/eprint/28876/1/Norte%20et%20al.%202026%20Scand%20J%20Med%20Sci%20Exerc%20%28CHO%20and%20durability%29.pdf">After three hours</a>, people who took more carbohydrate lost less of their CP. So fading late may mean too little food, and not too little training.'),
('How to train it isn’t settled.','Long rides are the usual answer. Nobody has compared the ways properly, as far as we’ve found.')])

ch('sci-respond',K,'Do some people just improve more?','Yes. Some guys have all the luck. But there’s more to it.')
p('In the best-known study, <a href="https://pmc.ncbi.nlm.nih.gov/articles/PMC2760930">742 people</a> who didn’t exercise all did the same 20 weeks. Some gained several times as much as others, and some hardly anything. In <a href="https://doi.org/10.1152/jappl.1999.87.3.1003">481 of them</a>, up to about half of the difference ran in families, which means genes and a shared home together. <a href="https://pmc.ncbi.nlm.nih.gov/articles/PMC5407970">Which genes</a>, nobody can say yet. So it’s real. But it isn’t a label to hang on anybody:')
tab(['What is known','What it means here'],[
['<a href="https://pmc.ncbi.nlm.nih.gov/articles/PMC5451738">In one study</a>, everybody who hadn’t improved did, once they trained two hours a week more','Before you’re <i>a slow improver</i>, try more'],
['<a href="https://pmc.ncbi.nlm.nih.gov/articles/PMC8380259">Of 564 people measured on seven things</a> to do with health, only one was high or low on all of them','It is kept for each ability, and never as one mark for you'],
['<a href="https://pmc.ncbi.nlm.nih.gov/articles/PMC9473708">Runners whose load was fitted to their recovery</a> had fewer poor responders than those on a fixed plan','Fitting the plan to you matters as much as your luck'],
['Part of any difference is <a href="https://pmc.ncbi.nlm.nih.gov/articles/PMC6642277">only the wobble in the tests</a>','One good or bad phase proves nothing']])

ch('sci-compete',K,'Do people go harder against somebody?','Yes, a bit. Not that any cyclist needed telling.')
tab(['Study','What it found'],[
['<a href="https://pubmed.ncbi.nlm.nih.gov/21900846/">14 people, 2 km</a>, 2012','About 2% quicker when they thought they were racing somebody. They were really racing their own best ride. The extra came from above CP'],
['<a href="https://eprints.leedsbeckett.ac.uk/id/eprint/1891/9/JSAMS%20article%20JSAMS-D-13-00600R2%20-%20newAS.pdf">15 trained cyclists, 16 km</a>, 2015','27.8 minutes with a rival on the screen, and 28.7 alone'],
['<a href="https://core.ac.uk/download/222790724.pdf">12 active men, 1 km</a>, 2020','No difference. Perhaps there wasn’t time']])
p('So when you race a friend up a hill, the extra may come more from W′ than from CP. It’s still yours. But it’s one reason not to read a new CP from a single effort, however good it was. And these were rivals on a screen. Nobody seems to have studied a real friend, on a real hill.')

ch('sci-rest',K,'Resting, keeping and getting fresh','How often to ease off, what fades, how little will hold you, and the last two weeks.')
h('How often to have an easy week')
p('Coaches agree on it, and it makes sense. In lifting, <a href="https://pubmed.ncbi.nlm.nih.gov/36619355/">five to seven days every four to six weeks</a> is usual, and <a href="https://doi.org/10.1186/s40798-024-00691-y">a survey of 246 lifters</a> found much the same. Most of them trained as often as ever, and did less each time. But there are few good trials, and we found none that shows three and one beating two and one for cyclists. In <a href="https://pmc.ncbi.nlm.nih.gov/articles/PMC10809978/">one trial of lifters</a>, a week of nothing in the middle gained them nothing, and cost a little strength. That is a reason to keep training in an easy week, and not to stop.')
p('The more useful finding is about timing. <a href="https://pmc.ncbi.nlm.nih.gov/articles/PMC9473708">In a study of runners</a>, changing the load to suit how recovered each of them was seemed to work better than a fixed plan. So the beat is where you start, and your body can change it.')
h('What fades')
p('What fades is the other reason for an order. A <a href="https://academy.sportlyzer.com/wiki/residual-training-effect">much-quoted table</a> by Vladimir Issurin has endurance and strength lasting about a month without work, hard efforts under three weeks, and top speed about five days. It is a rule of thumb, and people differ. But it says what to build early and top up, and what to leave until late.')
h('How little will hold you')
p('It takes much less than getting there did. <a href="https://pubmed.ncbi.nlm.nih.gov/33629972">A review of the studies</a> found that endurance can be held for up to 15 weeks on two sessions a week, or on a third to two thirds less time, <b>as long as the hard part stays as hard</b>. Strength needs one session a week.','That was for ordinary active people, and mostly over short efforts. Somebody well trained probably needs more, and very long rides fade sooner. So keep an occasional long one.')
h('Getting fresh for the day')
p('<a href="https://pubmed.ncbi.nlm.nih.gov/17762369/">27 studies of racing athletes</a>, put together in 2007, favoured two weeks, with the volume cut by 41 to 60%, and no change to how hard or how often. <a href="https://pubmed.ncbi.nlm.nih.gov/37163550/">A newer review of endurance athletes</a> found that easing off helped as well.')
p('This is the firmest thing in the whole section. Even so, it comes from people who train a lot. On a few hours a week, a shorter one may do.')

ch('sci-coach',K,'What makes coaching work?','Coaching happens in business, medicine, teaching and therapy as well. They’ve found much the same things.')
tab(['','What was found','What we take from it'],[
['<b>The relationship</b>','<a href="https://fis.leuphana.de/en/publications/the-relationship-between-working-alliance-and-client-outcomes-in-/">27 samples of coaching</a>, mostly at work. The better the two worked together, the better it went. The coach’s expertise and the number of sessions made no difference to that','Agree the goal, agree the work, and be trusted. The plan comes after'],
['<b>Having a say</b>','<a href="https://selfdeterminationtheory.org/wp-content/uploads/2022/02/InPress_MossmanSlempEtAl_Autonomy.pdf">131 samples in sport and exercise</a>. Coaches who gave reasons and real choices had athletes who were better motivated, and happier','Say why. Offer two or three. Mean it'],
['<b>Being controlled</b>','<a href="https://ueaeprints.uea.ac.uk/97851/1/closer_coach_athlete_bond.pdf">179 volleyball players</a>. A warm, close coach didn’t make up for a controlling one, and may have made it worse','Never use friendliness as a lever. No guilt'],
['<b>Asking, or telling</b>','In medicine, drawing people out <a href="https://bjgp.org/content/55/513/305">beat giving advice</a> in an early review. For getting people active, <a href="https://pubmed.ncbi.nlm.nih.gov/38986547/">a newer one</a>, of 97 trials, found that it helped as part of something bigger, and faded within a year. Where it could be tested by itself, it made no difference','Ask first. Don’t expect it to be enough'],
['<b>Matching</b>','Sport has <a href="https://repository.lboro.ac.uk/articles/The_impact_of_congruence_between_perceived_and_preferred_leadership_on_satisfaction_among_college_student-athletes_in_Singapore/9626459/files/17275169.pdf">tested for years</a> if people do better with the kind of coach they say they like. Sometimes, and mostly in how much support they get','Worth doing. Not worth a personality test'],
['<b>A machine</b>','<a href="https://pmc.ncbi.nlm.nih.gov/articles/PMC9212136">One pair of trials over ten months</a> had a simple chatbot do as well as people at helping with goals. <a href="https://centaur.reading.ac.uk/124422/1/jwam-02-2025-0032en.pdf">Another study</a> had 63 people try one or the other, once. They rated the human higher on all six things they were asked about','It can help. It isn’t the same']])
p('Most of this shows what goes together, and not what causes what. Nobody has tested it on people who train themselves with an app.')

ch('sci-defaults',K,'Where each default comes from','GC4 has to start somewhere. These are its numbers before it knows you, what each one rests on, and how sure anybody is.')
p('A default is only for the first few weeks. Your own record takes over, and you can change any of them on the day you start.')
tab(['It starts with','It rests on','How sure'],[
['<b>An easy week is a half to two thirds of the time,</b> on the same days','Habit. We found no study of it in cyclists or runners. The nearest thing is <a href="#sci-rest">getting fresh for an event</a>, where cutting 41 to 60% did best','Not very'],
['<b>One run is at most a tenth longer</b> than your longest in the last 30 days','<a href="https://doi.org/10.1136/bjsports-2024-109380">5,205 runners, for 18 months</a>. Going over by 10 to 30% went with 64% more injuries, and doubling it with more than twice as many','Fairly, for running. We found nothing for riding'],
['<b>Load goes up by 8% a week at most</b>','Habit. In the same study, how much the <i>week</i> went up wasn’t linked with injuries','Not very. It’s there to keep a plan sensible, and not to keep you safe'],
['<b>Two hard days a week, or three</b>','After a hard session, <a href="https://doi.org/10.1007/s40279-013-0083-4">your heart’s own rhythm</a> can take two days or more to settle. After an easy one it is under a day. <a href="https://doi.org/10.1007/s40279-021-01457-2">29 studies of intervals</a> suggest that going far past the least that works adds little','Fairly'],
['<b>Most of it low, even on a few hours a week</b>','<a href="#sci-mix">Little between the mixes</a>, mostly in people who train a lot. <a href="https://doi.org/10.1123/ijspp.2012-0350">One study of 30 ordinary runners</a> leaned the same way, but not by enough to rule out chance. <a href="https://doi.org/10.1007/s40279-024-02149-3">The newest review</a> leans to a pyramid for people who aren’t competitive, and that is mostly low as well','Not very, under about five hours'],
['<b>Six weeks before it judges a change</b>','In those 29 studies, more weeks gave more. Trained people gained about 2% and others up to 6%, so a small gain takes time to show','Fairly'],
['<b>60 g of carbohydrate an hour on a long day,</b> and practise before asking for more','30 to 90 g is the usual advice, and the high end is for over three hours. <a href="https://doi.org/10.1007/s40279-023-01841-0">Eight small studies of practising</a>: two weeks of it settled the stomach in some, and did nothing in others','Fairly, for the amount. Less, for the practice'],
['<b>Two weeks of heat,</b> and then a warm ride every few days until the event','<a href="https://doi.org/10.1007/s40279-017-0808-x">Twelve studies</a>. Five days is enough to start the change, and about 2.5% of it goes with each day you’re out of the heat. It comes back much faster than it went','Fairly. Mostly young men'],
['<b>After a camp, one easy day for every two,</b> and no test for two weeks','We found no study of camps. In <a href="https://doi.org/10.1249/MSS.0000000000000301">one study of triathletes</a>, three very hard weeks left about half of them slower. Those who were tired and not slower gained the most afterwards, and the best came within about two weeks','Not very'],
['<b>After a cold, ten easy minutes</b> once it has all but gone, and see how you are the next day','<a href="https://doi.org/10.1136/bjsports-2022-105759">The Olympic committee’s advice on coughs and colds</a>, which says itself that there is little research behind it. It wants a doctor first for a fever, or for anything in your chest','Experts agree. Few studies']])
h('What we learned from looking')
rules([
('The heat was wrong.','<a href="#the-season">Season</a> stopped it two weeks before the day. About a third would have gone by then. Now it’s topped up.'),
('We were watching the wrong thing.','For a runner, the one long run matters more than the week’s total. So that is what GC4 speaks up about.'),
('More tired isn’t better.','A camp should leave you tired, and not slower. If you’re slower, it may have been too much. That is from one study.')])
h('What is still missing')
rules([
('How long each kind of phase takes.','The <a href="#phase-kinds">usual lengths</a> come from books. A few coaches should go through them.'),
('What moves what.','Which session is best for lasting, or for the bad hour. Hardly anybody has compared them.'),
('Anybody like you.','Most of these studies are of young men who train a lot. Older athletes, women, and people with four hours a week are hardly in them.')])
note('<b>How much of each was read</b> is in <a href="#references">References</a>. Four of these are only the abstract: the heart’s rhythm, the intervals, the 30 runners and the triathletes. None of it is advice from a doctor. Somebody qualified should go through this page before GC4 uses it.')
