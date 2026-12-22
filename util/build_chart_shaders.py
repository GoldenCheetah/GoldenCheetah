#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compile the chart engine's shaders, for every graphics API that QRhi can use.

    python3 util/build_chart_shaders.py [path to Qt's qsb]

The .qsb files are committed beside their sources, so that building GoldenCheetah
does not need Qt Shader Tools. Run this after changing a shader. They are written in
the format of Qt 6.5, which every Qt that GoldenCheetah supports can read.
"""
import subprocess, sys
from pathlib import Path

qsb = sys.argv[1] if len(sys.argv) > 1 else 'qsb'
folder = Path(__file__).resolve().parents[1]/'src/ChartEngine/rhi/shaders'
for source in sorted([*folder.glob('*.vert'), *folder.glob('*.frag')]):
    # texelFetch needs GLSL 1.3, and flat inputs GLSL ES 3
    subprocess.run([qsb, '--glsl', '300 es,150', '--hlsl', '50', '--msl', '12', '--qsbversion', '65', '-o', f'{source}.qsb', source], check=True)
    print(source.name)
