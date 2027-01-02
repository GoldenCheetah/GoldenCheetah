#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Create a ChartTest with what the Power Duration charts can show and the others lack: performance tests, which a model
can be fitted to, reference lines, and runs and swims in the months that the charts are recorded for, two of them long.

    python3 unittests/Charts/baseline/durations.py <folder>

It is the one of mixed.py, with these added to rides, and its winter's runs and swims again 44 weeks later.
"""
import json, subprocess, sys
from datetime import datetime, timedelta
from pathlib import Path

if len(sys.argv) != 2: sys.exit(__doc__)
subprocess.run([sys.executable, Path(__file__).with_name('mixed.py'), sys.argv[1]], check=True, stdout=subprocess.DEVNULL)
activities = Path(sys.argv[1])/'ChartTest/activities'

def change(day, what):
    file = next(activities.glob(day + '_09_*.json'))
    ride = json.loads(file.read_text())
    what(ride['RIDE'])
    file.write_text(json.dumps(ride, indent=1))

def tested(start, seconds, watts):
    def add(ride):
        for s in ride['SAMPLES'][start:start+seconds]: s['WATTS'] = watts + s['SECS'] % 7 - 3 # as steady as a good one
        ride['INTERVALS'].append({'NAME': f'Test {seconds//60} min ', 'START': start, 'STOP': start+seconds, 'COLOR': '#22aa44', 'PTEST': 'true'})
    return add

# within two months of the last ride, but for one that is only within three, and one that is in that ride
for day, start, seconds, watts in ('2026_10_01', 1200, 480, 300), ('2026_10_27', 1200, 180, 365), ('2026_11_10', 1500, 720, 281), ('2026_12_08', 1800, 1200, 268), ('2026_12_20', 1300, 300, 318):
    change(day, tested(start, seconds, watts))
# two levels of power, and a moment of exhaustion and a heart rate, neither of which is one
change('2026_12_20', lambda ride: ride.update(REFERENCES=[{'WATTS': 265}, {'WATTS': 420.5}, {'SECS': 3400}, {'HR': 160}]))
# and one of another, which nothing opens
change('2026_10_01', lambda ride: ride.update(REFERENCES=[{'WATTS': 250}]))

for file in sorted(activities.glob('202[56]_*.json')):
    start = datetime.strptime(file.stem, '%Y_%m_%d_%H_%M_%S')
    if start >= datetime(2026, 2, 16): break
    ride = json.loads(file.read_text())
    if ride['RIDE']['TAGS']['Sport'].strip() == 'Bike': continue
    later = timedelta(weeks=44)
    ride['RIDE']['STARTTIME'] = (datetime.strptime(ride['RIDE']['STARTTIME'], '%Y/%m/%d %H:%M:%S UTC ') + later).strftime('%Y/%m/%d %H:%M:%S UTC ')
    ride['RIDE']['TAGS'].pop('Linked Filename', None)
    (activities/((start + later).strftime('%Y_%m_%d_%H_%M_%S') + '.json')).write_text(json.dumps(ride, indent=1))
# one run and one swim that are long enough for the Extended model, which needs more than 4000 seconds
for sport in 'Run', 'Swim':
    file = next(f for f in sorted(activities.glob('2026_12_*.json'), reverse=True) if json.loads(f.read_text())['RIDE']['TAGS']['Sport'].strip() == sport)
    ride = json.loads(file.read_text())
    once, every = ride['RIDE']['SAMPLES'], ride['RIDE']['RECINTSECS']
    lasts, km = once[-1]['SECS'] + every, once[-1]['KM']
    ride['RIDE']['SAMPLES'] = [{**s, 'SECS': s['SECS'] + n*lasts, 'KM': round(s['KM'] + n*km, 5), 'KPH': round(s['KPH'] * (1 - n/50), 2)} for n in range(-(-5400//lasts)) for s in once]
    file.write_text(json.dumps(ride, indent=1))

print(len(list(activities.iterdir())), 'activities')
