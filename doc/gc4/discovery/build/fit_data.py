# use case: sort (do / ask / talk), screen it is on now, fit (F fits, C needs changing, N no home), why, view in shape B
FIT='''
u-who|do|settings|C|A page of settings. It doesn’t ask which sports, or for how long|You
u-like|do||N||You
u-time|do||N|The first ten minutes asks which days to keep free. There’s nowhere to see it or change it afterwards|You
u-kept|do||N||Plan
u-state|talk|phone|C|It’s on the phone. Home has nowhere to say it|Home
u-body|do|settings|F||You
u-reading|talk||N||Home
u-can|ask|critical-power|C|CP only, and only now. No floor, usual or best so far, and none of the other abilities|You
u-done|ask||N||You
u-works|ask||N||You
u-normal|ask||N||You
u-threshold|do|settings|C|It offers a number for today, and none for past years|You
u-zones|do|settings|C|You can’t say how many, or what they’re called|You
u-athletes|do|settings|F||Settings
u-event|do|event|C|A finish time and eight questions. It needs parts, what you’re looking forward to, and the ten demands|Plan
u-aim|do||N||Plan
u-joy|talk||N||Plan
u-take|ask|ready|C|It has what the day asks and what you’ve shown. It needs all ten, each with now, target and forecast|Plan
u-success|do|event|C|One finish time, and no levels|Plan
u-steps|do||N||Plan
u-many|talk||N||Plan
u-daypl|do|pacing|C|Power for the bike, off in Aero. No food, kit or weather, and nothing joins it to the event|Plan
u-moved|do|event|C|You can change the date. It doesn’t say what that does to the plan|Plan
u-howday|talk||N||Plan
u-approach|talk||N||Plan
u-phases|talk|calendar|C|You can draw them. Nothing offers any|Plan
u-purpose|do|calendar|C|A name and two dates|Plan
u-deal|talk||N||Plan
u-week|do|calendar|C|The days are there. Your own week isn’t|Plan
u-session|do|calendar|C|It has a workout, and no job|Plan
u-fix|do|calendar|C|You can drag. It doesn’t offer anything, or warn you|Plan
u-swap|talk|home|F||Home
u-replan|talk|load|C|It works out load again, and nothing else|Plan
u-reuse|do|calendar|C|You can repeat part of a plan. There are no plans in the Library|Plan
u-calendar|do|calendar|F||Plan
u-enough|ask|load|C|It starts from load. The three levers come first now|Plan
u-didit|ask|how|F||Plan
u-find|do|library|F||Train
u-getw|do|library|F||Train
u-write|do|workout-editor|F||Train
u-words|do|workout-editor|C|Watts only, and only for a trainer|Train
u-turn|do||N||Train
u-send|do||N||Train
u-ride|do|train|F||Train
u-screen|do|riding|F||Train
u-easier|ask||N||Train
u-in|do|data|C|It spots a ride you have already. It doesn’t say which session it matched|Activities
u-files|do|data|F||Activities
u-cable|do|data|F||Activities
u-hand|do|data|F||Activities
u-findact|do|sidebar|F||Activities
u-look|ask|chart-ride|F||Activities
u-where|ask|activities|F||Activities
u-compare|ask|activities|F||Activities
u-interval|do|activities|F||Activities
u-found|do|activities|F||Activities
u-test|do|activities|C|There’s no way to say <i>this was a test</i>|Activities
u-blew|do|critical-power|C|CP can be fitted to it. There’s nowhere to mark it|Activities
u-asked|ask|train|C|Only after a ride indoors|Activities
u-joined|do|how|F||Activities
u-comment|talk||N||Activities
u-felt|talk|how|C|How hard it was, in one press. Nothing for company, food or weather|Activities
u-write2|do|activities|F||Activities
u-photo|do||N||Activities
u-best|ask|critical-power|C|There’s the curve. No list by distance or by year|You
u-fact|ask||N||Activities
u-own|do|settings|F||Settings
u-right|do|activity-editor|F||Activities
u-split|do|activity-editor|C|Splitting is drawn. Joining isn’t|Activities
u-batch|do|sidebar|C|Only for fixes|Activities
u-undo|do|sidebar|C|Undo is there. Getting one back a month later isn’t|Activities
u-own2|do||N|<i>Bikes and shoes</i> has a name, and no page|You
u-used|do|activities|C|A word that you type|Activities
u-connect|do|train|F||Train
u-meters|ask||N||You
u-drag|ask|aerolab|F||Activities
u-sim|do|settings|C|One bike, apart from the others you own|You
u-cp|ask|critical-power|F||You
u-fitto|ask|critical-power|F||You
u-load|ask|trends|F||Trends
u-ban|ask||N||You
u-wbal|ask|chart-ride|F||Activities
u-dan|ask||N||You
u-last|ask||N||You
u-fore|ask|load|C|Only for speed, and only from load|Plan
u-meet|talk|hello|C|It doesn’t find your week, or ask about kept time and how you like to train|Home
u-style|talk||N||You
u-today|talk|home|F||Home
u-weekly|talk||N||Home
u-off|talk|home|C|You can say you’re unwell. Nothing starts from GC4’s side|Home
u-goal|talk||N||Home
u-learn|talk||N||Home
u-notice|talk||N||You
u-why|talk|home|F||Home
u-record|talk||N||Home
u-sayso|talk||N||You
u-course|do|library|C|They’re called routes, and no event uses them|Library
u-home|do|train|F||Train
u-seg|ask||N||Library
u-stretch|ask|trends|F||Trends
u-question|ask|library|F||Library
u-change|do|chart-settings|F||Trends
u-code|do|chart-settings|F||Library
u-dash|do|dash|F||Trends
u-pages|do|sets|F||Trends
u-account|do|settings|F||Settings
u-sendto|do|settings|C|It can go by itself. Sending one ride isn’t drawn|Settings
u-export|do||N||Settings
u-cal|do|calendar|C|It goes out. It can’t see when you’re busy|Settings
u-phone|do|phone|F||Phone
u-share|do|library|C|Charts only|Library
u-backup|do|settings|C|Nothing puts one back|Settings
u-saved|do|activity-editor|F||Settings
u-api|do|settings|F||Settings
u-look2|do|settings|F||Settings
u-app|do|settings|F||Settings
'''
D={}
for l in FIT.strip().split('\n'):
    i,s,sc,f,w,v=l.split('|'); D[i]=dict(s=s,sc=sc,f=f,w=w,B=v)
MODEL={'u-can','u-done','u-works','u-normal','u-best','u-cp','u-fitto','u-ban','u-dan','u-last','u-meters'}
for i,d in D.items():
    b=d['B']; d['A']=b; d['C']=b
    if b=='You': d['A']='Trends' if i in MODEL else 'Settings'
    if d['s']=='talk' and i not in('u-state','u-reading','u-swap','u-today','u-why','u-comment','u-felt'): d['A']='Coach'
    if i in('u-drag','u-daypl'): d['A']=d['B']='Aero'
    if i in('u-find','u-getw'): d['A']='Library'
    if b in('Activities','Trends'): d['C']='Training'
    if b=='Library': d['C']={'u-course':'Plan'}.get(i,'Training')
