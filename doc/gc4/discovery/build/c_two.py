from lib import *
T='The whole app'
ch('two',T,'Two apps','GC4 is a desktop app and a companion app on your phone. One knows you, and the other goes with you.')
p('Most training happens away from a computer, and so do most of the <a href="#rhythm">conversations</a>. You wake up tired, you get home and remember how it felt, your Thursday falls apart at work. If GC4 only lives on a desk, it misses nearly all of it.')
tab(['','On your computer','On your phone'],[
['<b>What it is for</b>','Thinking, planning, looking into things, and riding indoors','Saying how you are, and being told what’s next'],
['<b>How long you’re there</b>','Ten minutes, or an evening','Ten seconds, or two minutes'],
['<b>What it holds</b>','All of it: every year, every second','This week, your event, and what you’ve said since they last met'],
['<b>What it looks like</b>','Everything in this document','A question, or one thing to know. No charts to study']])
p('<b>It isn’t a small GC4.</b> Trends, Critical Power, Aero and the calendar don’t go on the phone. If you’d want a bigger screen for it, it stays on the desktop. <a href="#phone">The phone</a> is drawn, and you can try it.')
h('Which conversation happens where')
tab(['','Computer','Phone'],[
['<a href="#meet">Getting to know you</a>','Yes','Joins up at the end'],
['<a href="#take">What will this take?</a>','Yes',''],
['<a href="#aims">What are we aiming for?</a>','Yes','<i>A friend has just talked me into something</i>'],
['<a href="#road">How shall we go about it?</a>','Yes',''],
['<a href="#daily">How are you today?</a>','Before an indoor ride','<b>Mostly here.</b> As you wake up, or when you don’t fancy it'],
['<a href="#after-session">How did that go?</a>','After an indoor ride','<b>Mostly here.</b> As you get home'],
['<a href="#weekly">How are we getting on?</a>','Yes','A short one, if you’re away'],
['<a href="#the-day">The day</a>','The pacing plan','<b>Here.</b> What to remember, when to eat, and that evening, well done'],
['<a href="#learn">What did we learn?</a>','Yes',''],
['<a href="#up">What’s up?</a>','Yes','<b>Often here.</b> <i>I’m ill. I’m away. Can we move Thursday?</i>'],
['<a href="#goal">Is the goal still right?</a>','Yes','']])
h('What goes between them')
tab(['From your computer','From your phone'],[
['This week, and what each session is for','How tired you are (ROF), how hard it was (RPE), and what you said'],
['Your event, and the short version of your pacing plan','A <a href="#measures">heart rate and HRV reading</a>, if you took one'],
['A question it would like answered','What changed: ill, away, busy'],
['What is normal for you, so that it can answer there and then','Nothing else from your phone']])
h('What has to be true')
rules([
('GC4 is whole without it.','The phone is extra. Nobody needs one to use GC4.'),
('It works with no signal.','Halfway up a mountain it still has your plan, and keeps what you say until later.'),
('What you say once is known in both.','Change Thursday on your phone, and it has changed when you sit down.'),
('The computer does the thinking.','The phone passes on what you said. If it isn’t sure what that means for the plan, it says <i>I’ll look at it when you’re next at your computer</i>.'),
('It doesn’t pester.','No reminders unless you ask for them, no streaks, and nothing red.'),
('Your training stays yours.','It goes from one to the other, and nobody in between can read it.'),
('They’re plainly the same thing.','The same words, the same look, and the same voice.')])
h('How they talk')
p('<b>Straight across your own Wi-Fi.</b> Nothing goes through anybody else’s computer, and there’s nothing to sign up for.')
rules([('You join them once,','by scanning a code on the big screen. After that they find each other.'),('It happens when both are at home and GC4 is open.','There’s no button. The phone says when it last did.'),('The phone carries a fortnight of your plan,','so it’s some use in a hotel. What you say there waits, and goes across when you’re back.'),('If both changed the same thing, the later one wins,','and the other is one Undo away.'),('What that costs:','away from home, the two can be a few days apart. The phone says so, and the big one doesn’t guess.')])
h('It goes wrong if')
rules([('It grows.','Every app on a phone wants to become the whole thing. This one should stay small enough to explain in a sentence.'),('They disagree.','Once is enough to stop trusting both.'),('It becomes another thing to keep up with.','It should save you opening something, and not add one.')])
h('Still to settle')
rules([
('Who builds it, and looks after it.','It’s for iPhone and Android, from one code base. Qt can do that, and GC’s people know it. The question on the lock screen has to be written for each of them.'),
('Watches.','Later, if at all.')])
ch('hello',T,'The first ten minutes','Somebody opens GC4 for the first time. Drawn from scratch, and it works, so try it.')
board('Onboard','Press the buttons. There are four ways in, and each of them goes somewhere. The athlete and every number are made up.','Meeting GC4 for the first time')
h('The idea')
p('Every mark is something you did. You’ve never seen them all at once. First they’re a pile, and then they’re your years, your week, and your CP. It is the same marks each time, so you can see where each answer comes from.','It doesn’t ask who you are. <b>It shows you, and asks if it’s right.</b>')
h('Ways to try it')
tab(['Start with','To see'],[
['<b>A folder</b>','The whole thing'],
['<b>GoldenCheetah</b>','The same, and then what happens to somebody who has been on 250 W since the day they were born'],
['<b>Nowhere yet</b>','How it goes with nothing to read'],
['<b>Not quite</b>, <b>It’s about to change</b>, or <b>Too high</b>','Putting it right'],
['<b>Change</b>, at the end','Going back to one answer, and coming straight back']])
h('What it does')
rules([
('There is no window before it.','And no athlete to set up. The app opens on one question.'),
('It says what it found before it starts,','and what it couldn’t use.'),
('The newest comes first,','so you’re talking while the rest arrive.'),
('You never type a number.','Not one, from the start to the end.'),
('It says where each thing came from:','recorded, worked out, you said, or a guess.'),
('It finds your week,','and asks if that’s how you like it. Then it asks if anything is coming up that it should keep clear, and how you like to train. Each can be skipped.'),
('It doesn’t guess at why.','It sees five months missing in 2021, and asks. <i>I’d rather not say</i> is an answer.'),
('It says what it doesn’t know.','Your weight is missing, so W/kg is empty.'),
('It has all of it ready, and you say when you’ve had enough.','Five things here, and there could be more. <i>Go straight to the app</i> is there at every one. What you didn’t get to is in <a href="#v-you">You</a>, for another day.'),
('It ends somewhere useful.','Home, with one easy thing to do today, and your years underneath.')])
h('What is only for show')
rules([
('The reading is quick.','Real files would take minutes. That is why the newest come first.'),
('The code to scan is a picture.','See <a href="#two">two apps</a>.'),
('CP as low as 231 and as high as 284','comes from made-up rides. GC can already work out the real thing.'),
('It knows one athlete.','A swimmer, somebody with no power meter, or somebody with only four months would each need their own sentences.')])
h('What it asks about you')
p('Three questions near the end, and each can be skipped.')
rules([
('Is that how you like it?','It shows the week it found, with your hard day and your long one, and you say which never move.'),
('Is anything coming up?','A holiday, or anything else in the next month that it should keep clear.'),
('How do you like to train?','It shows your usual <a href="#the-mix">mix</a>, and asks if you’d like to go on the same way. You can change it in <a href="#the-deal">the plan</a>.')])
h('Still to settle')
rules([
('What if it has the person wrong altogether?','Two athletes in one folder, or a borrowed bike.'),
('Should you be able to see this again?','It would be a lovely thing to open every New Year.')])

ask=[[1,1,1,1,1,1,0],[1,1,0,1,1,1,0],[1,0,0,1,1,0,1],[0,1,0,1,0,0,1],[0,1,0,0,0,0,1],[0,1,0,0,0,1,0],[0,0,0,1,0,0,0],[0,1,0,0,0,0,1]]
sq=''.join(f'<rect x="{150+d*44}" y="{30+w*34}" width="36" height="26" rx="6" class="{"d" if v else "u"}"/>' for w,r in enumerate(ask) for d,v in enumerate(r))
STR=f'''<figure class="x-fig x-range" style="max-width:640px"><svg viewBox="0 0 470 306" role="img" aria-label="Eight weeks. It asks on six days in the first week, and on one or two by the seventh and eighth">{"".join(f'<text x="{168+i*44}" y="18" class="a">{d}</text>' for i,d in enumerate('MTWTFSS'))}{"".join(f'<text x="130" y="{49+w*34}" class="a" style="text-anchor:end">Week {w+1}</text>' for w in range(8))}{sq}</svg><figcaption>The days it asks anything at all, for somebody whose answers are mostly <i>as usual</i>. An example</figcaption></figure>'''
ch('phone',T,'The phone','Questionnaires wear people out. So this one is built to ask as little as it can.')
board('Phone','Pick a moment on the left, and press the phone. It counts your taps.','GC4 on your phone, in six moments')
h('Why people stop','Filling in the same five scales every morning is useful to a coach, and dull for everybody else.')
p('It is the same questions every day, most of the answers are the same as yesterday’s, and nothing seems to come of them. So we took it from the other end: <b>what is the least it could ask?</b>')
h('How it stays small')
rules([
('Most days it asks nothing.','It asks when your answer could change what you do. On an easy day it can’t, so it doesn’t.'),
('One question, on the lock screen.','You don’t open the app, and you don’t go looking for it.'),
('Three answers, and always the same three:','less than usual, as usual, more than usual. There is no scale to think about.'),
('It works out what it can.','Sleep from your watch, the ride from your ride. It never asks for something it could look up.'),
('A second question has to be earned.','Only when something isn’t as usual, and only if it leads somewhere different.'),
('It does something, and says what.','Straight away. That is what makes the next one worth answering.'),
('It makes the change, and you can say no.','You don’t press <i>thank you</i>.'),
('It learns when to leave you alone.','Nine <i>as usuals</i> in a row, and it stops asking for a while.')])
h('It asks less as it gets to know you')
raw(STR)
h('What the app is, if you open it','One screen: what’s next, what it’s for, and one button that says <i>Something’s changed</i>.')
p('There are no tabs, no history, no charts and no settings to speak of. If you’re looking for more, it’s on your computer.')
h('And if you ignore it?')
p('Then nothing happens. It doesn’t ask twice, it doesn’t count what you missed, and nothing turns red. Three times in a row, and it stops asking that question, and mentions it once in the <a href="#weekly">weekly chat</a>: <i>I’ve stopped asking in the mornings. Say if you’d like it back.</i>','GC4 knows a bit less, and is a bit less sure. That’s the whole price.')
h('What we give up')
rules([
('<i>As usual</i> isn’t a number.','The scales for <a href="#measures">RPE and ROF</a> run from nothing to ten, and were tested that way. Ours only says which side of usual you are. GC4 knows your usual number, so it can work from there, but it’s rougher. Anybody who’d rather give a number can.'),
('The first week has no usual.','So for the first few it has to ask in words: <i>easy, hard, or very hard?</i>'),
('Fewer answers means more doubt.','A short answer most weeks is worth more than a full one that stops in February.'),
('A reading takes longer than a tap.','Heart rate and HRV need <a href="#measures">two minutes</a>, so the phone never asks for them. It’s there if you go looking, and a watch does it while you sleep.')])
h('How we’d know it works')
p('<b>Are people still answering in week twelve?</b> It’s a hard test for anything that asks you questions. Nothing else about the phone matters as much.')
h('Still to settle')
rules([
('Is <i>usual</i> too easy to press?','If everybody says it every time, it tells us nothing. We’d check it against how their sessions go.'),
('Can you just say it?','<i>I’m in Leeds until Thursday and my knee’s playing up.</i> That would be quickest of all. It should be understood on the phone itself, and not sent anywhere.'),
('What can be done from a lock screen.','It isn’t the same on every phone. At worst it is one press to open it, and one to answer.')])
