# SPDX-License-Identifier: GPL-2.0-or-later
"""Charts the shipped layouts do not cover: every kind of User Chart, in a chart
window and on an Overview, Aerolab, and Python and R. The shipped layouts have
no R chart, and their Python charts are web pages. baseline.py adds them as one more
perspective in Trends and two in Activities."""
import json
from xml.sax.saxutils import quoteattr

LINE, SCATTER, BAR, PIE, STACK, PERCENT = range(1, 7)
CONTINUOUS, DATE, TIME, CATEGORY = range(4)
VERTICAL = 2
colours = '#ffaa00', '#ff0000', '#008000', '#00cccc', '#808080', '#aa00ff', '#0055ff'

def series(n, name, x, y, program, **extra):
    return dict(name=name, group='', xname=x, yname=y, program=program, line=1, symbol=0, size=2, color=colours[n % 7],
                opacity=100, legend=True, opengl=False, datalabels=False, aggregate=0, fill=False) | extra

def axis(name, kind=CONTINUOUS, orientation=2, align=1, **extra):
    return dict(name=name, type=kind, orientation=orientation, align=align, minx=0, maxx=0, miny=0, maxy=0, smooth=0, groupby=0,
                visible=True, fixed=False, log=False, minorgrid=False, majorgrid=True, labelcolor='#666666', axiscolor='#666666') | extra

def chart(title, kind, all_series, axes, **extra):
    return dict(title=title, description='', type=kind, animate=False, intervalrefresh=False, legendpos=2, stack=False,
                orientation=VERTICAL, bgcolor='#ffffff', scale=1, SERIES=all_series, AXES=axes) | extra

# the ride everything is designed for: 2 hours at 1s, 7 series, each with its own axis
ride = 'POWER', 'HEARTRATE', 'SPEED', 'CADENCE', 'ALTITUDE', 'SLOPE', 'TORQUE'
seven = chart('Seven series', LINE,
    [series(i, s.title(), 'Time', s.title(), '{ x { samples(SECS); } y { samples(%s); } }' % s) for i, s in enumerate(ride)],
    [axis('Time', TIME, 1)] + [axis(s.title(), align=1 if i % 2 == 0 else 2) for i, s in enumerate(ride)])
styles = chart('Line styles', LINE,
    [series(0, 'Filled', 'Time', 'Watts', '{ x { samples(SECS); } y { samples(POWER); } }', fill=True, opacity=40),
     series(1, 'Dashed', 'Time', 'BPM', '{ x { samples(SECS); } y { samples(HEARTRATE); } }', line=2, size=4),
     series(2, 'Marked', 'Time', 'BPM', '{ x { c(600,1800,3000,4200,5400,6600); } y { c(120,150,130,160,140,170); } }', symbol=1, size=12, datalabels=True)],
    [axis('Time', TIME, 1), axis('Watts'), axis('BPM', align=2)], legendpos=3)
smoothed = chart('Smoothed', LINE, [series(0, 'Power', 'Time', 'Watts', '{ x { samples(SECS); } y { samples(POWER); } }')],
    [axis('Time', TIME, 1, smooth=30), axis('Watts')])
scatter = chart('Scatter', SCATTER,
    [series(0, 'Power', 'Power', 'HR', '{ finalise { annotate(lr, solid, "red"); annotate(label, "Samples", length(samples(POWER))); } '
                                       'x { samples(POWER); } y { samples(HEARTRATE); } }'.replace('"', ':qu:'), line=0, symbol=1, size=6, opacity=30),
     series(1, 'Cadence', 'Power', 'HR', '{ x { samples(CADENCE); } y { samples(HEARTRATE); } }', line=0, symbol=2, size=6, opacity=30)],
    [axis('Power', orientation=1), axis('HR')])
# each series in a panel of its own
panels = seven | dict(title='Stacked panels', stack=True, SERIES=seven['SERIES'][:3], AXES=seven['AXES'][:4])
def bars(title, kind):
    return chart(title, kind,
        [series(i, name, 'Zone', 'Minutes', '{ x { c("Z1","Z2","Z3","Z4"); } y { c(%s); } }'.replace('"', ':qu:') % y)
         for i, (name, y) in enumerate((('Plan', '30,50,25,10'), ('Actual', '35,42,28,14'), ('Easy', '20,10,0,5')))],
        [axis('Zone', CATEGORY, 1), axis('Minutes')])
pie = chart('Pie', PIE, [series(0, 'Zones', 'Zone', 'Minutes', '{ x { c("Z1","Z2","Z3","Z4"); } y { c(30,50,25,10); } }'.replace('"', ':qu:'))],
            [axis('Zone', CATEGORY, 1), axis('Minutes')])
weekly = chart('Weekly', LINE,
    [series(0, 'Distance', 'Date', 'km', '{ x { metrics(date); } y { metrics(Distance); } }', symbol=1, size=4),
     series(1, 'Average Power', 'Date', 'watts', '{ x { metrics(date); } y { metrics(Average_Power); } }', aggregate=1)],
    [axis('Date', DATE, 1, groupby=2), axis('km'), axis('watts', align=2)])

rides = chart('Rides', SCATTER, # that a click on a point can go to
    [series(0, 'Rides', 'Distance', 'Watts', '{ f { filename(); } x { metrics(Distance); } y { metrics(Average_Power); } }', line=0, symbol=1, size=10)],
    [axis('Distance', orientation=1), axis('Watts')])

# everything else annotate() can draw
annotated = chart('Annotated', SCATTER,
    [series(0, 'Power', 'Power', 'HR', ('{ finalise { annotate(hline, "Threshold", dash, 160); annotate(vline, "CP", dot, 250); '
                                        'annotate(voronoi, c(120,200,280,350,130,150,165,180)); annotate(lr, dash, "blue"); annotate(label, "A", "B"); } '
                                        'x { samples(POWER); } y { samples(HEARTRATE); } }').replace('"', ':qu:'), line=0, symbol=1, size=6, opacity=30),
     series(1, 'Cadence', 'Power', 'HR', '{ finalise { annotate(lr, solid, "red"); } x { samples(CADENCE); } y { samples(HEARTRATE); } }'.replace('"', ':qu:'),
            line=3, symbol=0, size=2)],
    [axis('Power', orientation=1), axis('HR')], legendpos=1)
marked = chart('Marked times', LINE,
    [series(0, 'Power', 'Time', 'Watts', '{ finalise { annotate(vline, "Half way", solid, 3600); annotate(hline, "CP", dash, 250); annotate(lr, dot, "red"); } '
                                         'x { samples(SECS); } y { samples(POWER); } }'.replace('"', ':qu:')),
     # nothing is fitted to a line that is not there, or drawn after that
     series(1, 'Points', 'Time', 'Watts', '{ finalise { annotate(hline, "Before", dash, 100); annotate(lr, solid, "red"); annotate(hline, "After", dash, 300); } '
                                          'x { c(600,1800,3000,4200); } y { c(120,150,130,160); } }'.replace('"', ':qu:'), line=0, symbol=2, size=5, datalabels=True)],
    [axis('Time', TIME, 1), axis('Watts')], legendpos=0, scale=1.5)

# What functions make of the dates, the filters and the ride they are given. One bar for each, so a change can be seen
functions = {
    'start': 'daterange(start)', 'stop': 'daterange(stop)',
    'start inside': 'daterange("2026/09/01", "2026/09/30", daterange(start))', 'stop inside': 'daterange("2026/09/01", "2026/09/30", daterange(stop))',
    'metrics': 'length(metrics(Distance))', 'metrics inside': 'daterange("2026/09/01", "2026/09/30", length(metrics(Distance)))',
    'metrics between': 'length(metrics(Distance, "2026/09/01", "2026/09/30"))', 'metrics since': 'length(metrics(Distance, "2026/09/01"))',
    'aggregate': 'aggmetrics(Distance)', 'as string': 'sum(asaggstring(Distance, Average_Power))',
    'activities': 'activities("Distance > 50", length(metrics(Distance)))',
    'filename': 'length(filename())', 'linked': 'length(linked())', 'metadata': 'length(metadata("Sport"))',
    'intervals': 'length(intervals(start))', 'measures': 'length(measures("Body", "WEIGHTKG"))',
    'bests': 'sum(bests(POWER, 60))', 'meanmax': 'sum(meanmax(POWER))', 'meanmax between': 'sum(meanmax(POWER, "2026/09/01", "2026/09/30"))',
    'zone inside': 'sum(daterange("2026/09/01", "2026/09/30", mid(zones(power, percent), 0, 1)))',
    'tests': 'tests()', 'user tests': 'length(tests(user, duration))', 'best tests': 'length(tests(bests, power))',
    'pmc': 'sum(pmc(TSS, lts))', 'estimates': 'length(estimates(cp3, cp))', 'cp': 'config(cp)', 'current': 'Current', 'date': 'Date',
}
def program(title, x, y, **extra):
    return chart(title, BAR, [series(0, title, 'What', 'Value', '{ x { %s; } y { %s; } }'.replace('"', ':qu:') % (x.replace('"', ':qu:'), y.replace('"', ':qu:')))],
                 [axis('What', CATEGORY, 1), axis('Value')], **extra)
programs = [chart('Functions', BAR, [series(i, name, 'What', 'Value', ('{ x { c("%s"); } y { c(%s); } }' % (name, f)).replace('"', ':qu:'))
                                     for i, (name, f) in enumerate(functions.items())], [axis('What', CATEGORY, 1), axis('Value')], legendpos=1),
            program('Power zones', 'zones(power, name)', 'zones(power, percent)'), program('Heart rate zones', 'zones(hr, name)', 'zones(hr, percent)'),
            chart('Each activity', LINE, [series(0, 'Distance', 'Date', 'km',
                                                 '{ init { xx<-0; yy<-0; n<-0; } activity { xx[n]<-Date; yy[n]<-Distance; n<-n+1; } x { xx; } y { yy; } }', symbol=1)],
                  [axis('Date', DATE, 1), axis('km')])]

# To compare. Two series on one axis and one on another, with marks, dates by the day, week and month, and what can't be overlaid
def rq(p): return p.replace('"', ':qu:')
two = chart('Two axes', LINE,
    [series(0, 'Power', 'Time', 'Value', rq('{ finalise { annotate(vline, "Mark", dash, 600); annotate(hline, "Mean", dot, mean(samples(POWER))); } x { samples(SECS); } y { samples(POWER); } }')),
     series(1, 'HR', 'Time', 'Value', '{ x { samples(SECS); } y { samples(HEARTRATE); } }'),
     series(2, 'Speed', 'Time', 'kph', '{ x { samples(SECS); } y { samples(SPEED); } }')], [axis('Time', TIME, 1), axis('Value'), axis('kph', align=2)])
# what one keeps with store() is not for another to find
kept = chart('Two kept', LINE,
    [series(0, 'Power', 'Time', 'Watts', rq('{ x { samples(SECS); } y { store("kept", mean(samples(POWER))); samples(POWER); } }')),
     series(1, 'Kept', 'Time', 'Watts', rq('{ x { c(0,60); } y { c(fetch("kept"),fetch("kept")); } }'))], [axis('Time', TIME, 1), axis('Watts')])
own = chart('Bests', LINE, [series(0, 'Best', 'Seconds', 'Watts', '{ x { seq(0, length(meanmax(POWER))-1, 1); } y { meanmax(POWER); } }')], [axis('Seconds', orientation=1), axis('Watts')])
metrics = chart('Metrics', BAR, [series(0, 'Value', 'Metric', 'Value', rq('{ x { c("Distance","Power"); } y { c(round(Distance*10)/10, round(Average_Power)); } }'))],
                [axis('Metric', CATEGORY, 1), axis('Value')])
days = chart('Days', LINE,
    [series(0, 'Distance', 'Date', 'Value', rq('{ finalise { annotate(vline, "Mark", dash, daterange(start) + 7); } x { metrics(date); } y { metrics(Distance); } }'), symbol=1),
     series(1, 'Power', 'Date', 'Value', '{ x { metrics(date); } y { metrics(Average_Power); } }')], [axis('Date', DATE, 1), axis('Value')])
def dated(title, kind, groupby):
    return chart(title, kind, [series(0, 'Distance', 'Date', 'Value', '{ x { metrics(date); } y { metrics(Distance); } }'),
                               series(1, 'Power', 'Date', 'Value', '{ x { metrics(date); } y { metrics(Average_Power); } }', aggregate=1)], [axis('Date', DATE, 1, groupby=groupby), axis('Value')])
zones = chart('Zones', PIE, [series(0, 'Zones', 'Zone', 'Percent', '{ x { zones(power, name); } y { zones(power, percent); } }')], [axis('Zone', CATEGORY, 1), axis('Percent')])

def window(type_, title, **properties):
    out = f'\t<chart id="{type_}" name="" title={quoteattr(title)} >\n'
    base = dict(title=title, subtitle='', widthFactor=2.0, heightFactor=2.0, style=0, resizable=False)
    for name, value in (base | properties).items():
        t = {str: 'QString', bool: 'bool', int: 'int', float: 'double'}[type(value)]
        out += f'\t\t<property name="{name}" type="{t}" value={quoteattr(str(int(value) if t == "bool" else value), {chr(34): "&quot;"})} />\n'
    return out + '\t</chart>\n'

def user(type_, c): return window(type_, c['title'], settings=json.dumps(c))

# drawn by GoldenCheetah, through GC.setChart
python_lines = '''
GC.setChart(title="Python lines", type=GC.CHART_LINE, legpos=2)
secs = GC.series(GC.SERIES_SECS)
GC.addCurve(name="Power", x=secs, y=GC.series(GC.SERIES_WATTS), xaxis="Time", yaxis="Watts", color="#ffaa00", symbol=0, size=2)
GC.addCurve(name="HR", x=secs, y=GC.series(GC.SERIES_HR), xaxis="Time", yaxis="BPM", color="#ff0000", symbol=0, size=2, line=2, opacity=100)
GC.setAxis("Time", type=GC.AXIS_TIME, align=0)
GC.setAxis("BPM", align=3, min=40, max=220)
GC.annotate(type="label", series="Power", label="Annotation")
'''
# axes set in part, or not at all, or that a script is unlikely to mean
python_axes = '''
x = list(range(0, 7200, 60))
GC.setChart(title="Python axes", type=GC.CHART_LINE, legpos=4)
GC.addCurve(name="Log", x=x, y=[1 + i * i for i in range(120)], xaxis="time", yaxis="Log", color="#ffaa00", symbol=0, size=2, opacity=100)
GC.addCurve(name="From", x=x, y=[100 + i for i in range(120)], xaxis="time", yaxis="From", color="#ff0000", symbol=1, size=1, opacity=50)
GC.addCurve(name="To", x=x, y=[i - 60 for i in range(120)], xaxis="time", yaxis="To", color="#008000", symbol=0, size=2, line=3, opacity=100)
GC.addCurve(name="Unset", x=x, y=[100 + i % 7 for i in range(120)], xaxis="time", yaxis="Unset", color="#00cccc", symbol=0, size=2, opacity=100)
GC.addCurve(name="Duration", x=x, y=[3600 + i for i in range(120)], xaxis="time", yaxis="Duration", color="#aa00ff", symbol=0, size=2, opacity=100)
GC.setAxis("Log", log=True)
GC.setAxis("From", min=50, align=3)
GC.setAxis("To", max=80, align=1)
GC.setAxis("Duration", type=GC.AXIS_TIME)
'''
# an axis known only by its name, one of dates, and one with a panel of its own
python_dates = '''
GC.setChart(title="Python dates", type=GC.CHART_SCATTER, legpos=1)
days = list(range(46100, 46200, 5))
GC.addCurve(name="First", x=days, y=[1] * 20, xaxis="Day", yaxis="y", color="#ffaa00", symbol=1, size=8, opacity=100)
GC.addCurve(name="Second", x=days, y=[i % 5 for i in range(20)], xaxis="Day", yaxis="y", color="#ff0000", symbol=2, size=8, line=1, opacity=100)
GC.addCurve(name="Other", x=[1, 2, 3], y=[4, 0, 6], xaxis="x", yaxis="y", color="#008000", symbol=1, size=8, opacity=100)
GC.setAxis("Day", type=GC.AXIS_DATE, min=46090, max=46210)
'''
# which names must not be, though nothing stops a script. The last one wins
python_same = '''
GC.setChart(title="Python same name", type=GC.CHART_LINE, legpos=2)
GC.addCurve(name="Same", x=[0, 1, 2], y=[1, 2, 3], xaxis="X", yaxis="Y", color="#ffaa00", symbol=1, size=2, opacity=100)
GC.addCurve(name="Same", x=[0, 1, 2], y=[3, 1, 2], xaxis="X", yaxis="Y", color="#ff0000", symbol=1, size=2, opacity=100)
'''
python_bars = '''
zones = ["Z1", "Z2", "Z3", "Z4"]
GC.setChart(title="Python bars", type=GC.CHART_BAR, legpos=3)
GC.addCurve(name="Plan", x=[0, 1, 2, 3], y=[30, 50, 25, 10], xaxis="Zone", yaxis="Minutes", color="#ffaa00", opacity=100)
GC.addCurve(name="Actual", x=[0, 1, 2, 3], y=[35, 42, 28, 14], xaxis="Zone", yaxis="Minutes", color="#008000", opacity=100)
GC.setAxis("Zone", type=GC.AXIS_CATEGORY, align=0, categories=zones)
'''
r_lines = '''
d <- GC.activity()
secs <- seq_along(d$power) - 1
GC.setChart(title="R lines", type=GC.CHART.LINE, legpos=2)
GC.addCurve(name="Power", xseries=secs, yseries=d$power, xname="Time", yname="Watts", color="#ffaa00", symbol=0, size=2)
GC.addCurve(name="HR", xseries=secs, yseries=d$heart.rate, xname="Time", yname="BPM", color="#ff0000", symbol=0, size=2, line=GC.LINE.DASH)
GC.setAxis("Time", type=GC.AXIS.TIME, align=GC.ALIGN.BOTTOM)
GC.setAxis("BPM", align=GC.ALIGN.RIGHT, min=40, max=220)
'''
# what a script is given when activities are compared, or the one selected if not
python_compare = '''
GC.setChart(title="Python compare", type=GC.CHART_LINE, legpos=2)
for i, (metrics, color) in enumerate(GC.activityMetrics(compare=True)):
    GC.addCurve(name="Power %d" % i, x=GC.series(GC.SERIES_SECS, compareindex=i), y=GC.series(GC.SERIES_WATTS, compareindex=i), xaxis="Time", yaxis="Watts", color=color, symbol=0, size=2, opacity=100)
'''
r_compare = '''
GC.setChart(title="R compare", type=GC.CHART.LINE, legpos=2)
compared <- GC.activity(compare=TRUE)
for (i in seq_along(compared)) {
d <- compared[[i]]$activity
GC.addCurve(name=paste("Power", i), xseries=seq_along(d$power)-1, yseries=d$power, xname="Time", yname="Watts", color=compared[[i]]$color, symbol=0, size=2)
}
'''
# drawn by R on GoldenCheetah's graphics device. Run them in R itself to see how they should look
r_base = '''
par(mfrow=c(1,2))
set.seed(1); x <- rnorm(300, 200, 50); y <- 0.3*x + rnorm(300, 90, 8)
plot(x, y, pch=20, col="#0000ff80", xlab="Watts", ylab="Heart rate", main="Points, fit and legend", las=1)
abline(lm(y ~ x), col="red", lwd=3, lty=2)
legend("topleft", c("Samples","Fit"), col=c("blue","red"), pch=c(20,NA), lty=c(NA,2), bty="n")
hist(x, breaks=25, col="orange", main="Histogram", xlab="Watts")
'''
r_text = '''
plot(0:10, 0:10, type="n", xlab="x label", ylab="y label", main="Text: alignment, rotation, clip")
for (i in 0:4) { points(5, i+1, pch=3, col="red"); text(5, i+1, paste("adj", i/4), adj=i/4) }
for (r in seq(0, 315, 45)) text(2.5, 7.5, paste0("   rot", r), srt=r, adj=0)
points(2.5, 7.5, pch=3, col="red")
text(7.5, 8, "Bold", font=2, cex=2); text(7.5, 7, "Italic", font=3, cex=2); text(7.5,6,expression(alpha^2+beta[i]),cex=2)
abline(a=-20, b=5, col="blue", lwd=4)
lines(seq(0,10,.05), 9+sin(seq(0,10,.05)*3)*3, lty=2, lwd=3, col="darkgreen")
mtext("right margin", side=4)
'''
r_raster = '''
par(mfrow=c(1,2))
image(volcano, col=hcl.colors(50), useRaster=TRUE, main="Raster")
plot(0:1,0:1,type="n",main="Path with a hole, and line types")
polypath(c(.1,.1,.6,.6,NA,.2,.2,.5,.5), c(.4,.9,.9,.4,NA,.5,.8,.8,.5), col="orange", rule="evenodd")
for (i in 1:6) lines(c(0,1), rep(i*.05,2), lty=i, lwd=i)
'''
r_grid = '''
print(lattice::xyplot(mpg ~ wt | factor(cyl), data=mtcars, type=c("p","r"), auto.key=TRUE, main="Lattice (grid graphics)"))
'''
def r(title, script, native):
    return window(38, title, script=script.strip().replace('\n', '\\n'), state='', showConsole=False, plotOnChart=native)

def python(title, script):
    return window(43, title, script=script.strip().replace('\n', '\\n'), state='', showConsole=False, asWeb=False)

def overview(type_, title, charts):
    tiles = [dict(type=113, span=5, deep=34, column=5 * (i % 2), order=i // 2, settings=json.dumps(c), datafilter='', name=c['title'])
             for i, c in enumerate(charts)]
    return window(type_, title, config=json.dumps(dict(version='2.0', widths=[1200] * 10, CHARTS=tiles)))

# every kind of tile there is, with what they need to have something to show
def tiles(type_, title, columns, more=()):
    placed = [dict(dict(span=1, deep=12, datafilter=''), **t, column=c, order=o) for c, column in enumerate(columns) for o, t in enumerate(column)]
    return window(type_, title, config=json.dumps(dict(version='2.0', widths=[1200] * 10, CHARTS=placed + list(more))))

def table(name, **parts):
    return dict(type=112, name=name, deep=20, span=2, sortcolumn=-1, sortorder=0, program=rq('{ ' + ' '.join('%s { %s; }' % p for p in parts.items()) + ' }'))

both = [dict(type=103, name='Power zones', series=10, polarized=0), dict(type=103, name='Heart rate polarized', series=3, polarized=1),
        dict(type=107, name='Goal', program='{ round(Distance); }', units='km', istime=0, start=0, stop=100, deep=9), dict(type=101, name='Work', symbol='total_work', deep=7),
        dict(type=101, name='Power', symbol='average_power', deep=12)]
kinds = {
    'analysis': [
        [dict(type=100, name='RPE', deep=12), dict(type=105, symbol='coggan_tss', name='', deep=16), dict(type=106, name='Route')], both,
        [table('Intervals', names='c("Name","Duration","Power")', units='c("","","watts")', values='c(intervalstrings(name), intervalstrings(Duration), intervalstrings(Average_Power))',
               i='intervalstrings(name)', heat='c(normalize(0,0,intervals(Duration)), normalize(0,0,intervals(Duration)), normalize(0,300,intervals(Average_Power)))'),
         dict(type=104, name='Efforts', xsymbol='elapsed_time', ysymbol='average_power', zsymbol='workout_time', deep=20, span=2)],
        [],
        [table('Totals', names='metricname(Duration, Distance, Work)', units='metricunit(Duration, Distance, Work)', values='asstring(Duration, Distance, Work)') | dict(span=1, deep=10),
         dict(type=102, name='Workout', symbol='Workout Code', deep=8), dict(type=102, name='Notes', symbol='Notes', deep=8)]],
    'home': [
        [dict(type=108, name='Best power', symbol='average_power', deep=20), dict(type=109, name='Workouts', symbol='ride_count', meta='Workout Code', deep=16)], both,
        [table('Rides', names='c("Date","Distance","Power")', units='c("","km","watts")', values='c(metricstrings(date), metricstrings(Distance), metricstrings(Average_Power))', f='filename()'),
         dict(type=110, name='Activities', xsymbol='activity_date', ysymbol='average_power', zsymbol='coggan_tss', deep=20, span=2)]],
}
every = { view: tiles(type_, 'Every tile', kinds[view]) for view, type_ in (('analysis', 42), ('home', 47)) }

# all of them on one page, with a User Chart, some of them small, and one with a filter of its own
def compared_tiles(view, type_, chart):
    small = dict(type=101, span=1, deep=5, symbol='ride_count' if view == 'home' else 'average_hr', datafilter='')
    more = [dict(type=113, span=2, deep=24, column=3, order=0, settings=json.dumps(chart), datafilter='', name=chart['title']), small | dict(name='Small', column=3, order=1)]
    if view == 'home': more.append(small | dict(name='Long', column=3, order=2, datafilter='filter:Distance > 50'))
    return tiles(type_, 'Every tile compared', kinds[view], more)

def perspective(kind, charts, name='Baseline', expression=''):
    return f'<layout name="{name}" style="0" type="{kind}" expression={quoteattr(expression)} trainswitch="0">\n' + ''.join(charts) + '</layout>\n'

# distance as bars with power as a line over them, by week
def weeks(metric): return rq('{ x { trend(date, week); } y { trend(%s, week); } }' % metric)
mixed = chart('Bars and line', LINE, [series(0, 'Distance', 'Date', 'km', weeks('Distance'), draw=BAR), series(1, 'Power', 'Date', 'Watts', weeks('Average_Power'), size=3, symbol=1)],
              [axis('Date', DATE, 1), axis('km'), axis('Watts', align=2)])
stacked, percent = bars('Stacked bars', STACK), bars('Percent bars', PERCENT)
extra = {
    'analysis': perspective(2, [user(46, c) for c in (seven, styles, scatter, bars('Bars', BAR), panels,
                                                      stacked, percent, pie, smoothed)]
                               + [overview(42, 'User Charts on Overview', [seven, scatter, stacked, pie]), window(1, 'Aerolab'),
                                  python('Python lines', python_lines), python('Python bars', python_bars),
                                  r('R lines', r_lines, True), r('R base', r_base, False),
                                  r('R text', r_text, False), r('R raster', r_raster, False), r('R grid', r_grid, False),
                                  python('Python compare', python_compare), r('R compare', r_compare, True)])
    # apart from the rest, as those are laid out a little differently when there is another tab
                + perspective(2, [user(46, annotated), user(46, marked), user(46, pie | dict(title='Large pie', scale=1.5)),
                                  python('Python axes', python_axes), python('Python dates', python_dates), python('Python same name', python_same),
                                  overview(42, 'More tiles', [panels | dict(rows=30), marked, styles, annotated])], 'Details')
                + perspective(2, [user(46, c) for c in programs[:3]], 'Programs')
                + perspective(2, [user(46, c) for c in (two, own, metrics, scatter, panels, bars('Bars', BAR), stacked, percent, pie, kept)] + [window(1, 'Ignores'), compared_tiles('analysis', 42, two), window(10, 'Was PfPv'), window(15, 'Was Scatter', xseries=0, yseries=2, trendLine=1), window(20, 'Was HrPw', shadeZones=False), window(6, 'Was Histogram', series=0, bin=10.0, zeroes=False, shade=True)], 'Compared') # becomes a User Chart
                + perspective(2, [every['analysis']], 'Tiles'),
    'home': perspective(8, [user(45, weekly), overview(47, 'User Charts on Overview', [weekly, pie, rides]), user(45, rides)])
                # the same three times: as it is, with a filter on the perspective, and with something typed in the search box (see baseline.cpp)
                + ''.join(perspective(8, [user(45, c) for c in programs], name, filter)
                          for name, filter in (('Programs', ''), ('Programs filtered', 'Distance > 50'), ('Programs searched', '')))
                + perspective(8, [user(45, c) for c in (days, weekly, dated('Months', LINE, 3), rides, dated('Weekly bars', BAR, 2), dated('Monthly stack', STACK, 3), dated('Days percent', PERCENT, 0),
                                                        program('Power zones', 'zones(power, name)', 'zones(power, percent)'), zones)] + [window(18, 'Gone'), window(30, 'Ignores'), compared_tiles('home', 47, weekly), # a TreeMap, which opens as nothing
                                     window(34, 'Was Distribution', series=0, bin=10.0, percent=0, zeroes=False, shade=True, filter='filter:Distance > 30', dataMode=True, useSelected=0),
                                     window(34, 'Was Distribution of a metric', bin=10.0, distmetric='average_power', totalmetric='workout_time', plotColor='#a040c0', dataMode=False, useSelected=0)], 'Compared') # become User Charts
                + perspective(8, [every['home']], 'Tiles') + perspective(8, [user(45, mixed)], 'Mixed'),
}
