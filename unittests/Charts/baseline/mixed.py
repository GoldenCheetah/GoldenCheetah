#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Create a ChartTest that has more kinds of activity than the one of util/make_charttest_athlete.py, for the checks
that compare what is worked out for a range of dates.

    python3 unittests/Charts/baseline/mixed.py <folder>

It has the same rides, and a winter before them: runs, swims and rides by turns, with two on some days, samples that are
1, 2 or 5 seconds apart, one that goes past midnight on New Year's Eve and one just after it, ratings and notes on some
and not on others, a CP that changes on New Year's Day, activities that are planned, one of them done as planned, and measures with
days left out. The same every time.
"""
import json, math, random, subprocess, sys
from datetime import datetime, timedelta, timezone
from pathlib import Path
from zoneinfo import ZoneInfo

if len(sys.argv) != 2: sys.exit(__doc__)
repo = Path(__file__).resolve().parents[3]
subprocess.run([sys.executable, repo/'util/make_charttest_athlete.py', sys.argv[1]], check=True, stdout=subprocess.DEVNULL)
athlete, London = Path(sys.argv[1])/'ChartTest', ZoneInfo('Europe/London')
random.seed(7)

def activity(start, sport, minutes, every=1, planned=False, tags={}, overrides={}):
    """one of steady work with a harder part in the middle. A planned one has no samples, only what it is to be"""
    local = start.replace(tzinfo=London)
    base = {'Bike': 190, 'Run': 230, 'Swim': 0}[sport] + random.uniform(-20, 20)
    speed = {'Bike': 31, 'Run': 12, 'Swim': 3.1}[sport] * random.uniform(.95, 1.05)
    samples, km, hr = [], 0, 90
    for t in range(0, 0 if planned else minutes*60 + 1, every):
        hard = 1.25 if minutes*20 <= t < minutes*30 else 1
        watts = max(0, base*hard + random.gauss(0, 15)) if base > 50 else 0
        v = speed * (1 + (hard-1)/3) + random.gauss(0, .1)
        km += v/3600 * every
        hr += (1 - math.exp(-every/60)) * (120*hard + 15 - hr)
        s = {'SECS': t, 'KM': round(km, 5), 'KPH': round(v, 2), 'HR': round(hr)}
        if watts: s['WATTS'] = round(watts)
        s['CAD'] = round({'Bike': 88, 'Run': 86, 'Swim': 28}[sport] + random.gauss(0, 2))
        samples.append(s)
    ride = {'STARTTIME': local.astimezone(timezone.utc).strftime('%Y/%m/%d %H:%M:%S UTC '), 'RECINTSECS': every, 'DEVICETYPE': 'Synthetic ', 'IDENTIFIER': ' '}
    if overrides: ride['OVERRIDES'] = [{k: {'value': str(v)}} for k, v in overrides.items()]
    ride['TAGS'] = {k: f'{v} ' for k, v in {'Sport': sport, **tags}.items()}
    if samples:
        ride['INTERVALS'] = [{'NAME': 'Hard ', 'START': minutes*20, 'STOP': minutes*30, 'COLOR': '#ff8800', 'PTEST': 'false'}]
        ride['SAMPLES'] = samples
    (athlete/('planned' if planned else 'activities')/(start.strftime('%Y_%m_%d_%H_%M_%S') + '.json')).write_text(json.dumps({'RIDE': ride}, indent=1))

linked = datetime(2026, 1, 5) # what was done that morning is what was planned for it, by the same file name
day, count = datetime(2025, 11, 3), 0
while day < datetime(2026, 2, 16):
    n = (day - datetime(2025, 11, 3)).days
    if n % 7 in (0, 2, 3, 5): # not every day, and nothing at all in one week
        if not datetime(2026, 1, 12) <= day < datetime(2026, 1, 19):
            sport = ('Run', 'Bike', 'Swim')[count % 3]
            tags = {'Workout Code': ('Easy', 'Tempo', 'Long')[count % 3]}
            if count % 2: tags['RPE'] = 3 + count % 6
            if count % 4 == 1: tags.update(Feel=25 * (count % 5), Notes='Cold, "windy" and wet')
            if day == linked: tags['Linked Filename'] = linked.strftime('%Y_%m_%d_07_00_00.json')
            activity(day.replace(hour=7), sport, 20 + 5*(count % 4), (1, 2, 5)[count // 3 % 3], tags=tags)
            if n % 7 == 2: activity(day.replace(hour=18, minute=30), ('Bike', 'Swim', 'Run')[count % 3], 25, tags={'Workout Code': 'Second'})
            count += 1
    day += timedelta(days=1)
activity(datetime(2025, 12, 31, 23, 40), 'Run', 40, tags={'Workout Code': 'New Year'})
activity(datetime(2026, 1, 1, 0, 45), 'Bike', 20, tags={'Workout Code': 'New Year'})

# planned: on days that something was done, on days that nothing was, and in time to come
for i, start in enumerate([datetime(2025, 12, 29, 7, 5), datetime(2026, 1, 6, 9), datetime(2026, 1, 22, 9), datetime(2027, 3, 1, 9), datetime(2027, 3, 3, 9), linked.replace(hour=7)]):
    activity(start, ('Run', 'Bike')[i % 2], 60, planned=True, tags={'Workout Code': 'Planned', **({'Linked Filename': start.strftime('%Y_%m_%d_%H_%M_%S.json')} if start.date() == linked.date() else {})}, overrides={'workout_time': 3600, 'total_distance': 20 + i, 'coggan_tss': 60 + 5*i, 'triscore': 60 + 5*i})

config = athlete/'config'
(config/'power.zones').write_text("2000/01/01: CP=240\nFTP=235\nW'=18000\nPmax=950\n2026/01/01: CP=250\nFTP=245\nW'=20000\nPmax=1000\n")
(config/'run-power.zones').write_text("2000/01/01: CP=270\nFTP=265\nW'=15000\nPmax=700\n")
(config/'run-pace.zones').write_text('2000/01/01: CV=13\n2026/01/01: CV=13.5\n')
(config/'swim-pace.zones').write_text('2000/01/01: CV=3.4\n')
for name, fields in ('body', ('weightkg', 'fatkg', 'musclekg', 'boneskg', 'leankg', 'fatpercent')), ('hrv', ('rmssd', 'hr', 'avnn', 'sdnn', 'pnn50', 'lf', 'hf', 'recovery_points')):
    all = [{'when': int((datetime(2025, 11, 1, 7, tzinfo=timezone.utc) + timedelta(days=d)).timestamp()), 'comment': '', **{f: 40 + k + d*7 % 11 for k, f in enumerate(fields)}, 'source': 0, 'originalsource': ''}
           for d in range(0, 120, 3)]
    (config/f'{name}measures.json').write_text(json.dumps({'version': 1, 'measures': all}))
print(len(list((athlete/'activities').iterdir())), 'activities and', len(list((athlete/'planned').iterdir())), 'planned')
