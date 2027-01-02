#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Record images and data of every shipped chart, for comparing later.

    python3 unittests/Charts/baseline/baseline.py <athletes> <results> [--only REGEX] [--times | --test]
    python3 unittests/Charts/baseline/baseline.py --compare <old> <new>

--times measures instead, for one chart of each kind: the milliseconds the GUI
thread is busy when a ride or date range is selected, when the chart is drawn
again, and at each mouse move. It draws to memory, so the cost of putting the
result on a real screen is not included.

--test sends mouse events to User Charts and to the tiles of Overviews, and checks that they answer as
doc/agents/CHARTING.md 7.1 says. R pages are resized as well. It also loads every chart and
layout in the repository, and checks that nothing is lost when they are saved.

Charts that the engine draws have a second image, <name>-plot.png, with no legend.

Activities and Trends are recorded twice, the second time with three intervals or
two date ranges being compared. A chart is laid out a pixel or so differently the second
time it is shown, so an image from one is not to be compared with the other.

<athletes> is the folder holding the ChartTest athlete, which is created there
the first time and used again after that. Build GoldenCheetah first, and do not
have ChartTest open. It stops if ChartTest's rides or zones have been edited. The
layouts saved in ChartTest are neither used nor changed, but its metric cache is
refreshed. Your own athletes and preferences are not touched. Nothing appears on the screen, and it
runs at low priority, so you can carry on working. Only tried on macOS.
"""
import argparse, json, os, re, subprocess, sys, tempfile
from pathlib import Path

sys.dont_write_bytecode = True
import fixtures

here = Path(__file__).resolve().parent
repo = here.parents[2]

def build(folder):
    folder.mkdir(parents=True, exist_ok=True)
    subprocess.run(['make', '-C', repo/'src', '-f', here/'baseline.mk', 'chart-baseline', f'OUT={folder}', '-j4'], check=True, stdout=subprocess.DEVNULL)
    return folder/'chart-baseline'

timed = ('activities-0-.*-(Overview|Ride|CP|QA|Power|Scatter|HrPw)$|'
         'activities-4-.*-(Seven_series|Scatter|Stacked_bars|User_Charts_on_Overview|Aerolab|Python_lines|R_lines)$|'
         'trends-0-.*-(Overview|PMC|Power|Workout)$|trends-1-.*-CP$|trends-4-|(activities|trends)-.*-Every_tile$')

def maker(only, athlete=None):
    """the program that makes the athlete, which is another for ^mixed$, ^planned$, ^shipped$ and ^durations$, or when one is asked for"""
    athlete = athlete or {'^mixed$': 'mixed', '^planned$': 'mixed', '^shipped$': 'mixed', '^durations$': 'durations'}.get(only)
    return here/f'{athlete}.py' if athlete else repo/'util/make_charttest_athlete.py'

def check(athletes, temp, only, athlete):
    """the rides and zones must be the ones every other baseline was made from"""
    subprocess.run([sys.executable, maker(only, athlete), temp/'fresh'], check=True, stdout=subprocess.DEVNULL)
    fresh, used = temp/'fresh/ChartTest', athletes/'ChartTest'
    names = lambda d: {str(f.relative_to(d)) for sub in ('activities', 'planned') for f in (d/sub).iterdir()} | {'config/power.zones', 'config/hr.zones'}
    wrong = names(fresh) ^ names(used) or [n for n in names(fresh) if (fresh/n).read_bytes() != (used/n).read_bytes()]
    if wrong: sys.exit(f'ChartTest has changed since it was made, so nothing recorded from it could be compared: {sorted(wrong)[:5]}')

def settings(home):
    """a home folder with nothing of the user's in it, and every question answered"""
    root = home/('Library/GoldenCheetah' if sys.platform == 'darwin' else '.goldencheetah')
    root.mkdir(parents=True)
    (root/'configglobal-general.ini').write_text(
        '[General]\nlang=en\nunit=Metric\ntelemetryAllowed=false\nlastVersionCheckDate=2099-01-01\npassedDialogDefaultIcons=true\nstartupView=3\n')
    system = home/'.config/goldencheetah.org'
    system.mkdir(parents=True)
    # Python and R charts run if GoldenCheetah was built with them, using the Python it was built with
    made = (repo/'src/Makefile').read_text()
    python = re.search(r'-I(\S+)/include/python3', made) if '-DGC_WANT_PYTHON' in made else None
    lines = ['[General]', 'starthttp=false', f"embedR={'true' if '-DGC_WANT_R ' in made else 'false'}", f"embedPython={'true' if python else 'false'}"]
    if python: lines.append(f'pythonhome={python[1]}')
    # some entries must be there, or it looks for settings to migrate
    (system/'GoldenCheetah.ini').write_text('\n'.join(lines) + '\n')

# and User Charts when comparing, which are on a page of their own (see compare.h)
tested = "(activities|trends)-compared|activities-4-.*-(Seven_series|Line_styles|Scatter|Bars|Stacked_panels|Stacked_bars|Pie|Python_lines|R_lines|User_Charts_on_Overview|R_(base|text|raster|grid))$|activities-5-.*-(Annotated|Marked_times|Python_dates|More_tiles)$|trends-4-.*-(Weekly|Rides|User_Charts_on_Overview)$|-(Overview|Every_tile)$"

def record(athletes, results, only, times, test=False, made=None, part=False, athlete=None, ride=None):
    if results.exists() and any(results.iterdir()): sys.exit(f'{results} is not empty')
    results.mkdir(parents=True, exist_ok=True)
    athletes = athletes.resolve()
    if not (athletes/'ChartTest').exists():
        subprocess.run([sys.executable, maker(only, athlete), athletes], check=True)
    with tempfile.TemporaryDirectory(prefix='gc-baseline-') as temp:
        temp = Path(temp).resolve()
        if only != '^history$': check(athletes, temp, only, athlete) # which only takes times, also of the athlete of long.py
        program = build(made.resolve() if made else temp)
        home = temp/'home'
        settings(home)
        layouts = temp/'layouts'
        layouts.mkdir()
        for view in 'home', 'analysis', 'plan':
            shipped = (repo/f'src/Resources/xml/{view}-perspectives.xml').read_text()
            (layouts/f'{view}-perspectives.xml').write_text(shipped.replace('</layouts>', fixtures.extra.get(view, '') + '</layouts>'))

        # a screen that is not there, as sharp as a real one. Windows on it ignore its pixel ratio, so scale instead
        dpi = 72 if sys.platform == 'darwin' else 96
        screen = temp/'screen.json'
        screen.write_text(json.dumps(dict(screens=[dict(name='baseline', x=0, y=0, width=3840, height=2400, logicalDpi=dpi, logicalBaseDpi=dpi, dpr=1)])))

        env = {k: v for k, v in os.environ.items() if not k.startswith(('QT_', 'XDG_', 'GC_'))}
        env.update(HOME=str(home), CFFIXED_USER_HOME=str(home), TZ='Europe/London', LANG='en_GB.UTF-8', QT_HASH_SEED='0', QT_SCALE_FACTOR='2', QT_QPA_PLATFORM=f'offscreen:configfile={screen}',
                   QTWEBENGINE_CHROMIUM_FLAGS='--disable-gpu', # or web pages come out blank
                  
                   GC_BASELINE_OUT=str(results.resolve()), GC_BASELINE_LAYOUTS=str(layouts), GC_BASELINE_ONLY=only or (tested if test else timed if times else ''))
        if times: env['GC_BASELINE_TIMES'] = '1'
        if ride: env['GC_BASELINE_RIDE'] = ride
        if part: env['GC_BASELINE_PART'] = '1'
        if test: env.update(GC_BASELINE_TEST='1', GC_BASELINE_REPO=str(repo))
        cache = athletes/'ChartTest/cache/rideDB.json'
        # LTM was recorded with metrics that had just been worked out. They are rounded when they are read back, which is more than is allowed for
        afresh = test and only and any(re.search(only, name) for name in ('trend', 'ltm'))
        if afresh: cache.unlink(missing_ok=True)
        before = cache.read_bytes() if cache.exists() else b''
        # not from the home folder: finding Library/GoldenCheetah there, it would run as if from a USB stick
        with open(results/'log.txt', 'w') as log:
            try: code = subprocess.run([*([] if times else ['nice', '-n', '10']), program, '--debug', athletes, 'ChartTest'], cwd=layouts, env=env, stderr=log, stdout=log, timeout=600).returncode
            except subprocess.TimeoutExpired: code = 'a timeout'
        if code: sys.exit(f'failed with {code}, see {results}/log.txt')
    if not afresh and cache.read_bytes() != before:
        print('The metrics were calculated again. They are rounded when read back, so run this again before comparing it with another.', file=sys.stderr)
    if test:
        checks = [l for l in (results/'log.txt').read_text(errors='replace').splitlines() if l.startswith(('pass\t', 'FAIL\t'))]
        print('\n'.join(checks))
        failed = sum(l.startswith('FAIL') for l in checks)
        sys.exit(f'{failed} of {len(checks)} checks failed' if failed or not checks else None)
    lines = (results/'index.tsv').read_text().splitlines()
    if times: print('\n'.join(['chart\tclass\tdata\tselect\tredraw\thover\t(of which waiting for the GPU)\tzoom the page'] + lines))
    else: print(len(lines), 'charts recorded in', results)

def missing(results, write):
    """what checks.tsv has more of than was run, as a check that is skipped says nothing"""
    listed, ran = here/'checks.tsv', {}
    for log in (l for r in results for l in r.glob('**/log.txt')):
        for line in log.read_text(errors='replace').splitlines():
            if line.startswith(('pass\t', 'FAIL\t')): ran.setdefault(line.split('\t')[1], set()).add(line.split('\t')[2])
    if write: listed.write_text(''.join(f'{c}\t{len(w)}\n' for c, w in sorted(ran.items())))
    wanted = {c: int(n) for c, n in (l.split('\t') for l in listed.read_text().splitlines())}
    fewer = [f'{c}: {len(ran.get(c, ()))} checks, and not {n}' for c, n in wanted.items() if len(ran.get(c, ())) < n]
    more = [f'{c}: {len(w)} checks, and only {wanted.get(c, 0)} are listed, see --write' for c, w in sorted(ran.items()) if len(w) > wanted.get(c, 0)]
    fewer += more
    print('\n'.join(fewer + [f'{sum(map(len, ran.values()))} different checks of {len(ran)} charts, {len(fewer)} with checks missing or not listed']))
    return fewer

def compare(old, new):
    names = lambda d: {l.split('\t')[0]: l.split('\t') for l in (d/'index.tsv').read_text().splitlines()}
    a, b = names(old), names(new)
    failed = 0
    for name in sorted(a.keys() | b.keys()):
        if name not in a or name not in b: result = 'only in ' + str(old if name in a else new)
        else:
            same = lambda ext: (old/(name+ext)).read_bytes() == (new/(name+ext)).read_bytes()
            kinds = [('data differs', '.txt'), ('image differs', '.png')]
            # older recordings do not have what is on the tiles, or in a panel of results
            for what in 'tiles', 'panel':
                if all((d/f'{name}-{what}.txt').exists() for d in (old, new)): kinds.append((f'{what} differ{"s" if what == "panel" else ""}', f'-{what}.txt'))
            if all((d/f'{name}-plot.png').exists() for d in (old, new)): kinds.append(('plot differs', '-plot.png')) # without its legend
            result = ', '.join(w for w, ext in kinds if not same(ext))
        if result: failed += 1; print(f'{name}: {result}')
    print(f'{len(a.keys() & b.keys())} charts compared, {failed} different')
    return failed

p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
p.add_argument('athletes', type=Path, nargs='?')
p.add_argument('results', type=Path, nargs='?')
p.add_argument('--only', help='record charts whose name matches this')
p.add_argument('--times', action='store_true', help='measure, instead of recording')
p.add_argument('--test', action='store_true', help='check how charts answer the mouse, instead of recording')
p.add_argument('--build', type=Path, help='keep the program that does this here, and use it again. Several runs at once can share it once it is made')
p.add_argument('--athlete', choices=('mixed', 'durations'), help='make the athlete with this program instead, see each of them')
p.add_argument('--ride', metavar='2026_12_20_09_00_00', help='the activity to select')
p.add_argument('--part', action='store_true', help='with --test, leave out the checks that are not of one chart, when several runs share the work')
p.add_argument('--compare', type=Path, nargs=2, metavar=('OLD', 'NEW'))
p.add_argument('--missing', type=Path, nargs='+', metavar='RESULTS', help='of every check there is, in several results, those that were not run')
p.add_argument('--write', action='store_true', help='with --missing, take these as all there are, after adding some')
args = p.parse_args()
if args.missing: sys.exit(1 if missing(args.missing, args.write) else 0)
if args.compare: sys.exit(1 if compare(*args.compare) else 0)
if not args.results: p.error('say where to put the results')
if args.test and not args.part and (args.only or '').strip('^$') in ('zones', 'ltm', 'mixed', 'planned', 'durations', 'history', 'linked', 'activity', 'scripts', 'shipped', 'saved'): p.error(f'{args.only} is only checked with --part, as it changes the athlete, or needs one of its own')
if args.test and args.part and args.only and sum(bool(re.search(args.only, part)) for part in ('zones', 'ltm', 'trend')) > 1: p.error('run zones, ltm and trend apart, as the first two change the athlete that the others compare with LTM')
record(args.athletes, args.results, args.only, args.times, args.test, args.build, args.part, args.athlete, args.ride)
