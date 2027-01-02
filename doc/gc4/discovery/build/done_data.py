# use case: chapter that answers it, and how. One line for each of the 116
T='''
u-who|v-you|About you. It asks which sports, and for how long, once
u-like|you-week|Likes, beliefs, and care. It goes before anything GC4 thinks
u-time|you-week|Your week. It’s found in what you’ve done, and you put it right
u-kept|you-week|Keep some time back. The plan clears those days, and no chart calls them missed
u-state|home|Tired, sore and keen, along the foot of Home and on the phone
u-body|v-you|Weight and heart
u-reading|home|Take a reading. A minute, sitting still, from the strap you’ve got on
u-normal|abilities|What’s normal: at work, at rest, and in your habits
u-can|abilities|Abilities. Now, floor, usual and best so far, for six of them
u-last|abilities|Abilities, second line: what’s left after three hours
u-done|abilities|Bests: the most you’ve ever done
u-best|abilities|Bests, by time, distance and year. Press <i>That’s a glitch</i> to strike one out
u-works|abilities|What works for you: what each phase gave, and for how many hours
u-notice|abilities|What it has noticed. Press <i>That’s wrong</i>, and it stops using it
u-threshold|settings|Zones. It offers the number, and can fill in the years that have none
u-zones|settings|Zones. How many, and what they’re called
u-cp|critical-power|As drawn
u-fitto|critical-power|As drawn
u-ban|abilities|How you respond: what a hard week costs, and what it gives back
u-dan|abilities|Equal times, and paces to train at, from one race
u-style|coached|Tell me or ask me, and how much
u-sayso|coached|Five things it might do by itself. Two are on to begin with
u-record|coached|What it said, beside what happened
u-own2|kit|Bikes, shoes and sensors. It fills itself in
u-sim|kit|One switch, on the bike
u-meters|kit|Pedals beside the turbo, on the rides with both
u-aim|the-deal|Add an aim. It has no day
u-event|event|Before. The day, who with, its parts, and ten demands
u-joy|event|The first box on the page
u-success|event|Four good days, each with how likely it is
u-take|event|All ten demands: what it asks, what you’ve shown, and where you’ll be
u-steps|event|Small successes on the way, each with a job
u-many|the-deal|Put this first. It says what that costs the other
u-moved|event|Move it, or drop it. The coach says what it does before you agree
u-goal|coach-talk|Is the goal still right?
u-daypl|event|The day: times, power, food, weather, kit, and what to do if it goes wrong
u-howday|event|Afterwards: if you enjoyed it, what you’d said, and each demand
u-learn|coach-talk|What did we learn?
u-approach|the-deal|How you like to train. Five ways, and what each is like to live with
u-phases|the-deal|The phases, along a line. Press one
u-purpose|the-deal|What it’s for, its mix, and how you’ll know it worked
u-deal|the-deal|The whole page is the deal. Push back, agree, and see the older ones
u-week|the-deal|An ordinary week in it: your days, with this phase’s work
u-session|calendar|<i>What it’s for</i> is a line of its own, above the workout
u-fix|calendar|Drag it. If that puts three hard days together, the coach says so and offers a way out
u-replan|the-deal|Work it out again
u-enough|the-deal|Is it enough? How often, how long and how hard, before load
u-fore|event|By the day: a range for each demand
u-reuse|library|Plans. Fitted round your week before you take it
u-calendar|calendar|As drawn
u-didit|how|As drawn
u-weekly|coach-talk|Talk over the week
u-off|coach-talk|Something isn’t right
u-meet|hello|It now asks about your week, time you keep, and how you like to train
u-today|home|As drawn
u-why|home|As drawn
u-swap|home|As drawn
u-words|train|Outside. A range, a feeling, and words you can change
u-turn|train|Outside. The same job, with what you lose and gain
u-send|train|On the head unit, the watch or the phone
u-easier|train|Every time you’ve done it, side by side
u-in|happened|What came in. Two copies are one ride, and it says what it matched
u-asked|happened|Each step asked, beside what you did
u-felt|happened|One press. Who with and what you ate, only after a long or a hard one
u-comment|happened|A line or two, at the top
u-used|happened|The usual ones, and one press for something else
u-test|happened|This was a test
u-blew|happened|I blew up
u-fact|happened|Press a number
u-photo|happened|Drop them on
u-split|happened|Joining is with the other things you can do to several
u-batch|happened|Choose several
u-undo|happened|Deleted, last 30 days
u-sendto|happened|Send it to somebody
u-course|library|Courses. One list, for events, pacing and riding at home
u-seg|library|Every time you’ve been up it
u-share|sharing|Give it to somebody, as a file or to everyone, with everything it needs
u-backup|settings|Backup, and put one back
u-cal|settings|Accounts. Your sessions go out, and when you’re busy comes in
u-export|settings|Take it with you
u-drag|aerolab|As drawn
'''
DONE={l.split('|')[0]:l.split('|')[1:] for l in T.strip().split('\n')}
# work that somebody has to do before it can be built
NEED=[('The ranges for what you’ll be able to do by the day','<a href="#event">Event</a>, <a href="#the-deal">The plan</a>','A way to forecast, tested on real histories. Until then, show the last three values and no range'),
('What each kind of training has given you','<a href="#abilities">What works for you</a>','How many phases it takes before the answer means anything. Most people will have two or three'),
('How well you last','<a href="#abilities">Abilities</a>','Enough hard efforts late in long rides. Many people have none, and it has to say so'),
('What’s normal for you','<a href="#abilities">What’s normal</a>','How wide the band is, and how long it takes to learn'),
('How likely each good day is','<a href="#event">Event</a>','Words only, until somebody has checked them against results'),
('What a change costs: “about 4 minutes”','<a href="#coach-talk">The coach</a>','It rests on the forecast. Without one, it says which way and not how much'),
('When to ease off, and by how much','<a href="#train">Train</a>','Rules, tried on people'),
('Finding your week in your history','<a href="#you-week">Your week</a>','Looks easy, and hasn’t been tried')]
