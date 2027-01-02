#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Create a ChartTest with 3,002 short activities over ten years, for the check of how long charts take (--part --only '^history$').
What LTM took for it is in ltm.json, so it is the same every time.

    python3 unittests/Charts/baseline/long.py <folder>
"""
import random, subprocess, sys
from datetime import datetime, timedelta
from pathlib import Path

if len(sys.argv) != 2: sys.exit(__doc__)
repo = Path(__file__).resolve().parents[3]
subprocess.run([sys.executable, repo/'util/make_charttest_athlete.py', sys.argv[1]], check=True, stdout=subprocess.DEVNULL)
activities = Path(sys.argv[1])/'ChartTest/activities'
random.seed(1)

# a part of each of the first 20 by turns, and of those that were there only the last two stay
there = sorted(activities.glob('*.json'))
parts = []
for f in there[:20]:
    text = f.read_text()
    samples = text.index('"SAMPLES":[')
    parts.append((text[:text.index('"INTERVALS":[')], text[samples:].split('\n')[1:3700]))
for f in there[:-2]: f.unlink()
for n in range(3000):
    head, lines = parts[n % 20]
    count = random.randrange(600, 1500)
    when = (datetime(2016, 12, 20, 9) + timedelta(days=n*3650/3000)).replace(minute=n % 60)
    before, after = head.split('"STARTTIME":"')
    head = before + '"STARTTIME":"' + when.strftime('%Y/%m/%d %H:%M:%S') + ' UTC "' + after.split('"', 1)[1]
    (activities/when.strftime('%Y_%m_%d_%H_%M_%S.json')).write_text(head + '"SAMPLES":[\n' + '\n'.join(lines[:count]).rstrip(',') + '\n\t\t]\n\t}\n}\n')
