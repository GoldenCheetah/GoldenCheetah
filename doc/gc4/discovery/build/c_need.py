from lib import *
T='What the app needs'
E_,C_,N_='Existing','Changing','New'
A=[
('Opening the app',[
('Open on the app, with nothing to fill in first','Makes you choose or make an athlete in a window, before the app opens','Not drawn',C_),
('Ask where your activities are','An empty view says <i>No files? Let’s start with some data</i>, with buttons for files, cloud and device','Home asks what you’re training for. It doesn’t ask where your activities are',C_),
('Ask for a detail only when something needs it','Asks for everything at the start, and never again','Described, and not drawn',N_)]),
('Getting your activities in',[
('Read any kind of file, whatever it is called','Yes, from disk. About any format there is','Kept',E_),
('Take a whole zip, such as an export from Strava','It opens a zip and reads what is inside. Not tried with a full export','Not mentioned',E_),
('Choose a folder, and look in the folders below it','You pick files. A folder that you drop isn’t taken. A watched folder is read, but not the ones inside it','Files only',C_),
('Say what it found, before it starts','Lists every file in a table, with no summary','A table, skipped when all is clear. No summary',C_),
('Newest first','In the order the files come','Not mentioned',N_),
('Carry on behind, while you look round','A window on top until it’s done. Watched folders can come in quietly','Yes',C_),
('Say what was left out, and why','Yes for files. Files from Dropbox are skipped without a word if they aren’t named GC’s way','Yes',C_),
('Know when it has the same activity twice','If both start at the same second','Partly. Not for a watch and Strava both sending it',C_),
('Keep watching','<b>Yes, already:</b> watched folders. They’re deep in the settings, and looked at only when the athlete is opened','<a href="#settings">Watched folders</a>, in the settings',C_),
('Bring it in from an account','Many services. It starts with the last month','<a href="#settings">Accounts</a>. How far back isn’t said',C_)]),
('Your numbers',[
('Work out your CP through the years','<b>Yes, already.</b> Every week since your first power, for each sport, from the six weeks before it','Only the latest is used',E_),
('Turn that into a short history','You can ask for one date at a time, deep in the settings','Missing',N_),
('Show it, and let you accept or correct it','A button says that estimates have changed, and only looks at today','An offer for today, with the efforts behind it, on a page that already draws the history',C_),
('The same for heart rates and paces','No','Missing',N_),
('Judge each activity by the numbers of its day','Yes','Kept',E_),
('Say how sure it is','No','In Critical Power, and not in the offer',N_),
('Remember where each number came from','No','Missing',N_),
('Never make one up','CP is 250 W, weight is 75 kg, and nothing says so','Noted as a fault, with no rule for the rest of the app',C_),
('Take your weight from your files','Yes, when a file has it. The same part of the file has room for more, and GC leaves it','Not mentioned',E_),
('Catch bad data before it counts','It can fix spikes as files come in, if you have turned that on','Yes, one file at a time. Not a look over everything first',C_)]),
('Saying who it thinks you are',[
('Your sports, hours, days and gaps','All the facts are there','On charts, and not in words',E_),
('What you’re good at','It can set your curve against a table of other riders','<a href="#critical-power">Critical Power</a> has it',E_),
('Put it in words','No','Missing',N_),
('Keep what it saw apart from what it worked out','No','Missing',N_),
('Let you put it right','No','Missing',N_)]),
('The questions',[
('What you’re training for','An event has a name, a date and a priority','Drawn: three short questions on Home, and you can skip them',C_),
('What you like, what you avoid, which days are off limits, and what to be careful of','No','Missing',N_),
('Keep all of it in one place that you can read and change','No','Missing. It is the same place as <a href="#noticed">what GC4 has noticed</a>',N_)]),
('A few sessions, and looking back',[
('Sessions to start with','A library of workouts, and you choose','The Library can be filtered by what a workout is for',C_),
('Suggest them, from what it doesn’t know yet','No','Missing',N_),
('Look back together after a few weeks','No','Missing. It could be the first <a href="#weekly">weekly chat</a>, and a longer one',N_)])]
n={E_:0,C_:0,N_:0}
for _,r in A:
    for x in r: n[x[3]]+=1
tot=sum(n.values()); print('needs',n,tot)
ch('need-meet',T,'For Getting to know you','Everything that conversation needs, what GC does now, and what would have to change.')
note('<b>A first one, to try out the format.</b> The other ten conversations would follow it. GC was checked in its code, and not by running it.')
p(f'<a href="#meet">Getting to know you</a> needs {tot} things. <b>{n[E_]} exist</b>, <b>{n[C_]} are there and need changing</b>, and <b>{n[N_]} are new</b>.')
h('What stands out')
rules([
('Your CP history is already there.','GC works it out for every week you’ve ever ridden with power, and keeps quiet about it. The hard part is done. What’s missing is offering it to you.'),
('Getting files in is mostly rearranging.','Reading them, unzipping them and watching a folder all work today. They’re in the wrong places, and they don’t look in folders.'),
('Never making up a number is harder than it sounds.','Everything that uses CP or weight expects there to be one. Each has to learn to say <i>I don’t know yet</i>.'),
('There is nowhere to put what you say.','GC keeps numbers and dates. It has no place for <i>Fridays are the kids</i>. Nearly every conversation needs that place, so it comes early.'),
('Our own first screen is wrong for a first day.','It’s drawn for somebody who already has a plan, and hasn’t picked an event.')])
for a,r in A:
    h(a); tab(['It needs to','GC today','Our design','So it is'],[[x[0],x[1],x[2],f'<b>{x[3]}</b>'] for x in r],'x-need')
h('The smallest version worth having','If we could only do a little, it would be this.')
steps=[('No window before the app','Just the app, and <i>Where are your activities?</i>'),('One folder, and everything below it','With what it found, before it starts.'),('Your CP through the years, as a picture','Accept it, or change what’s wrong.'),('Blank in place of made up','For CP and weight.')]
txt('<ol class="x-steps">'+''.join(f'<li><b>{a}</b><span>{b}</span></li>' for a,b in steps)+'</ol>')
p('None of these four needs the new look. They could go into GC before GC4, and would help anybody who starts tomorrow.')
h('To talk about')
rules([
('How many steps make a history?','A CP for every week is too many. Ours might be: a new one when it has moved by more than the doubt, and held for a few weeks. Ten years might be fifteen steps, and not five hundred.'),
('What happens before you’ve agreed it?','Ours: use the suggestion straight away, and mark everything that rests on it as a guess. Waiting for you would leave the app empty.'),
('What about people who already use GC?','Some have had 250 W since the day they were born, without knowing. GC4 could spot that, and offer to work it out again.'),
('What do you show somebody without a power meter?','Heart rate and pace have no history today. Until they do, they get half a welcome.')])
