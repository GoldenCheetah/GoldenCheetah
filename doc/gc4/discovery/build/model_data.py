import json,re,collections as C
from paths import INV as O
# id, name, kind, what it is, home, who owns it, new in the model?, grid position
OB=[
('athlete','Athlete','y','You. Your sports, how you train, and everything below.','Home, and your pages behind the initials','You are the owner',0),
('period','Period','y','A stretch of time: a season, a phase, a week, or any dates. Some you keep, and some only pass by.','Plan makes it. Trends looks at it','Plan',0),
('timeoff','Time off','y','Illness, injury, a holiday or a work trip, with a start and an end.','Plan','Plan',1),
('event','Event','y','What you are getting ready for: the day, the course, what you want from it, what it asks of you, and how it went.','Plan','Plan',0),
('session','Planned session','y','One thing you mean to do on a day. Later it is matched with what you did.','Plan','Plan',0),
('ride','The ride','y','A session as it happens in Train. It ends as an activity.','Train','Train',1),
('activity','Activity','y','Something you did: the recording, its details and its marks.','Activities','Activities',0),
('interval','Interval','y','A stretch of one activity. You marked it, or it was found. It can be a test.','Activities','Activities',0),
('setup','Setup','y','A way of riding: position and kit, with its CdA and Crr. It is your aero profile.','Aero','Aero',0),
('raceplan','Race plan','y','How to ride a course: power for each part, with these legs, this setup and this wind.','Aero, in Pacing','Aero',0),
('kit','Kit','y','A bike, wheels, tyres or shoes, with a start date and a distance that adds up.','Your pages, as Bikes and shoes','The athlete',1),
('measure','Measure','y','A dated fact about your body: weight, HRV, sleep, how you feel.','Your pages, as Weight and heart','The athlete',0),
('threshold','Thresholds','y','Your dated numbers for each sport: CP, W′, critical pace, heart rate. Zones are shares of them.','Your pages, as Zones','The athlete',0),
('workout','Workout','r','A session written down, step by step.','Library, and Train','The Library',0),
('course','Course','r','A road, with its hills. It may have a map, and a film to ride along with.','Library','The Library',0),
('segment','Segment','r','A piece of road that is looked for in every activity.','Library, beside courses','The Library',0),
('plantemplate','Plan','r','A block of sessions to put on your calendar, from last winter or from somebody else.','Library','The Library',0),
('chart','Chart','r','A question, asked of an activity or a period.','Library','The Library',0),
('dashboard','Dashboard','r','A page of tiles.','Library, beside charts','The Library',1),
('perspective','Perspective','r','A set of tabs for one way of looking.','Library, beside charts','The Library',0),
('metric','Metric','r','A number worked out for an activity. Built in, or your own.','Settings','Settings',0),
('field','Detail','r','A thing you write about an activity, such as shoes or how it felt.','Settings','Settings',0),
('filter','Saved filter','r','A search you kept.','Behind the filter button','Where you search',0),
('fix','Fix','r','A way to put a recording right. Built in, or your own in Python.','Activity editor','Settings',1),
('account','Account','c','A place your data comes from or goes to: a service, a folder, or a head unit.','Your pages, as Accounts','The athlete',0),
('sensor','Sensor','c','A trainer, a meter or a strap.','Settings, and Train','The computer',0),
('load','Load and fitness','w','Load, Fitness, Fatigue and Form, from the metric you choose.','Plan, and Trends','Nobody types it',0),
('best','Best','w','The most you have done for a time or a distance.','Trends','Nobody types it',0),
('estimate','Estimate','w','CP, W′ and the rest, worked out from your bests by a model.','Critical Power','Nobody types it',0),
('readiness','Readiness','w','How far you are from what an event asks.','Home','Nobody types it',0)]
# a, b, a to b, b to a, status: now (GC does it), design (in the design), add
RE=[
('athlete','period','has','belongs to','now'),('athlete','measure','has','is about','now'),('athlete','threshold','has','belong to','now'),('athlete','kit','owns','belongs to','add'),('athlete','account','signs in to','belongs to','now'),
('period','event','holds, by its date,','falls in','design'),('period','session','holds, by its date,','falls in','now'),('period','activity','holds, by its date,','falls in','now'),('period','timeoff','holds, by its date,','falls in','add'),
('event','course','is on','is where you ride','design'),('event','raceplan','is ridden to','is made for','add'),('event','activity','ends in','is the result of','add'),('event','readiness','is what you need','is for','design'),('event','setup','is ridden with','is chosen for','add'),
('session','workout','uses','is used by','now'),('session','activity','is matched with','is matched with','now'),('session','ride','becomes','comes from','now'),('session','plantemplate','can come from','puts on your calendar','now'),
('ride','workout','follows','is ridden in','now'),('ride','course','follows','is ridden in','now'),('ride','activity','ends as','can come from','now'),('ride','sensor','reads','feeds','now'),
('activity','interval','has','is part of','now'),('activity','workout','remembers','has a list of every','add'),('activity','course','followed','has a list of every','add'),('activity','setup','was ridden with','was used in','add'),('activity','kit','used','adds up the distance of','add'),('activity','field','is described by','describes','now'),('activity','metric','is measured by','is worked out for','now'),('activity','load','adds to','adds up','now'),('activity','threshold','is judged by','are used for each','now'),('activity','account','came from','brings in','add'),('activity','fix','is put right by','changes','now'),('activity','measure','can give','can come from','now'),
('interval','segment','can match','is found as an','now'),('interval','best','can be','comes from an','now'),('interval','threshold','can be a test for','can come from a test','design'),
('best','estimate','feeds','is worked out from','now'),('estimate','threshold','suggests new','can be suggested by','now'),('threshold','workout','set the watts of','is written against','now'),('threshold','raceplan','limit','is worked out from','design'),
('setup','raceplan','goes into','uses','design'),('course','raceplan','goes into','is for','design'),('raceplan','workout','can become','can come from','design'),('setup','kit','is made of','is part of','add'),('activity','setup','measures, in Aerolab,','is measured by','now'),
('segment','course','is on','can have','add'),('chart','metric','draws','is drawn by','now'),('chart','period','asks about','is asked about by','now'),('chart','activity','asks about','is asked about by','now'),('perspective','chart','holds','sits in','now'),('perspective','dashboard','holds','sits in','now'),('dashboard','metric','shows','is shown on','now'),('perspective','filter','can be for','can choose','now'),('metric','field','can use','can be used in','now'),('measure','account','can come from','can bring in','now'),('threshold','session','set the load of','follows','now'),('load','period','runs through','is where to read','now'),('load','event','is steered towards','has a target for','design')]
VB=[('find','Find'),('add','Add'),('see','See'),('change','Change'),('remove','Remove'),('relate','Join up'),('analyse','Look into'),('share','Send out'),('batch','Many at once'),('automate','By itself')]
def load():
    F=[]
    for n in 'activities planning train analysis shell services'.split(): F+=[dict(f,src=n) for f in json.load(open(O+n+'.json'))['functions']]
    raw=len(F)
    drop={'shell':['Choose which data fixes run on import or save','Choose how far back a watched folder looks, and if it asks','Save every changed activity in one go','Turn off the question about unsaved activities on exit','Fill gaps from smart recording, and how long a gap','Write, change or delete a Python fix','Export every metric of every activity to a CSV file','Choose what intervals are found by themselves','Set how many lines of text an activity has in the list','Add, change, order and remove details fields','Choose which fields show in the calendar text','Drop activity files on the window to import them','Drop workout files on Train to add them','Choose the first day of the week','Show or hide sections of the sidebar','Join steps at the same power','Connect devices by itself in Train','Allow more than one device at once','Add or remove a training device','Play a sound before each new lap','Work out indoor speed from power','Describe the bike\'s parts for indoor speed','Write, change or delete your own metric','Get VDOT, training paces and race times for a run','Remove an account'],
    'services':['Choose how far back to look in a watched folder','Read a Joule','Read an O-Synce Macro','Watch a folder and bring in new files from it','Send a season or phase to your online calendar','Send an event to your online calendar','Find your calendars and pick the one to use','Replace workouts you already have when getting more','Get your planned workouts from Tredict','Fetch Strava routes to ride','Let other programs read your training over a local web address','Hear about a new version','Report a bug, read the guide, or ask the forum'],
    'analysis':['Write, change or delete your own Python fix','Save every metric of every activity as CSV','Make a heat map of where you rode','Drop workout files on the window to import them']}
    seen=set(); G=[]
    for f in F:
        if f['n'] in drop.get(f['src'],[]): continue
        k=(f['n'].lower(),f['object']); 
        if k in seen: continue
        seen.add(k); o=f['object']; o={'NEW:ride in progress':'ride','NEW:film':'course','NEW:workout tag':'workout','NEW:dashboard':'dashboard','NEW:fix':'fix'}.get(o,o); 
        if o.startswith('NEW:'): o=[x[0] for x in OB if x[0] in o.lower()][:1]; o=o[0] if o else 'app'
        G.append(dict(f,object=o))
    return raw,G
def cases():
    K=[];g={}; opp=[]
    for n in('cases-plan','cases-do'):
        d=json.load(open(O+n+'.json')); K+=d['cases']; opp+=d['opps']
        for c in d['grid']: g[(c['object'],c['verb'])]=c
    return K,g,opp
if __name__=='__main__':
    r,G=load(); K,g,o=cases(); print(r,len(G),C.Counter(f['call'] for f in G),C.Counter(f['design'] for f in G)); print(len(K),sum(len(c['reqs']) for c in K),C.Counter(q['status'] for c in K for q in c['reqs'])); print(len(g),C.Counter(c['design'] for c in g.values())); print({f['object'] for f in G}-{x[0] for x in OB}); print([x[0] for x in OB if not any(k[0]==x[0] for k in g)])
    ids={x[0] for x in OB}; assert all(a in ids and b in ids for a,b,*_ in RE)
    for (ob,v),c in list(g.items())[:12]: print(ob,v,c['design'],c['say'])
