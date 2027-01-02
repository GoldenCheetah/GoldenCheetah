from paths import *
# what the Library now answers, in the list of everything GC does
import re,json
M={
'See the pedal stroke as bars or a circle':('out','Dropped. It only ever worked with a CompuTrainer. Balance stays, as a number.'),
'Bring in files you download inside a web page':('in','Kept, with the web page, in a tab of its own.'),
'Save a workout or ride you download from a web page':('in','Kept. It comes in by itself.'),
'Show any web page while you ride':('in','Kept, in a tab of its own. Never on a dashboard.'),
'Show a web page as a chart':('in','Kept, in a tab of its own. Never on a dashboard.'),
'Get workouts from TrainerDay':('in','In the Library, under Everyone’s. TrainerDay is one of the places it looks.'),
'Search TrainerDay by words, length and zone':('in','The Library’s own filters are turned into its search. It needs a key in every build.'),
'Get planned workouts from Tredict for chosen dates':('in','In the Library, under Your accounts. They keep their dates, and can go on that day.'),
'Read TrainerDay .erg2 workouts':('in','Any workout file can be brought in, and this is one of them.'),
'Fetch workouts from TrainerDay or Tredict':('in','In the Library, under Everyone’s.'),
'Get workouts from TrainerDay’s full list':('in','No full list. You search, and keep what you like.'),
'Search TrainerDay for a workout and bring it in':('in','Everyone’s, in Workouts. Then Keep it.'),
'Turn your Strava routes into rides':('in','Courses, under Your accounts.'),
'Fetch Strava routes to ride':('in','Courses, under Your accounts.'),
'Get your own Strava routes as rides to do in Train':('in','Courses, under Your accounts.'),
'Share a chart with other GC users':('in','Give it to somebody, in the Library and on the chart’s menu.'),
'Get a chart made by another user':('in','Curated, or Everyone’s, in Charts.'),
'Edit or withdraw a chart you shared':('in','On the chart itself: change it, or take it back.'),
'Check charts that others shared':('in','In place, with one more filter and three buttons, for curators.'),
'Share a chart with others, or fetch one':('in','Both are in the Library.'),
'Manage charts and metrics you have shared':('in','On the thing itself.'),
'Approve what others share, as a curator':('in','Put a tick on it, in the Library.'),
'Get charts other people made':('in','Curated, or Everyone’s, in Charts.'),
'Find a shared chart by word, sport, language, checked or mine':('in','Checked is Curated, mine is Yours, and your language comes first.'),
'Be told a shared chart needs R or Python':('in','It says so before you keep it, and shows you the program.'),
'Share a chart of yours with everyone':('in','Give it to somebody. Your own metrics go with it.'),
'Change or take back a chart you shared':('in','On the chart itself.'),
'Check, fix or delete shared charts and metrics as a curator':('in','In the Library, for curators.'),
'Share a metric with other users, or get theirs':('in','Metrics is a tab of its own.'),
'Edit or withdraw a metric you shared':('in','On the metric itself.'),
'Check metrics that others shared':('in','In place, for curators.'),
'Share a metric of yours with everyone':('in','Give it to somebody.'),
'Change or take back a metric you shared':('in','On the metric itself.'),
'Accept the terms for shared charts and metrics':('in','One line beside Share it. Looking doesn’t ask.'),
'See the state of the sharing service':('in','A line in the Library, only when it’s down.'),
'Agree to the rules of the shared library':('in','One line beside Share it. Looking doesn’t ask.'),
'See if the shared library is working':('in','A line in the Library, only when it’s down.'),
'Describe a plan: name, author, copyright and notes':('in','A name, who it’s from, and one line on what it’s for.')}
p=OUT+'model.js'; s=open(p).read(); n=0
def f(m):
    global n
    a=json.loads(m[0])
    if a[0] not in M: return m[0]
    n+=1; a[4],a[5]=M[a[0]]
    if a[4]=='out': a[3]='goes'; a[4]='in'; a[8]='riding'
    elif 'web page' in a[0]: a[3]='changes'; a[8]='sets'
    else: a[8]='sharing'
    return json.dumps(a,ensure_ascii=False,separators=(',',':'))
s=re.sub(r'\["(?:[^"\\]|\\.)*"(?:,"(?:[^"\\]|\\.)*"){8,9}\]',f,s); open(p,'w').write(s); print('library sweep',n,len(M))
