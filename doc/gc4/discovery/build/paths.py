# where things are, and where a link from the book into the design system goes
import os
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))+'/'
SRC=ROOT+'build/'; OUT=ROOT+'design/'; DSP=ROOT+'design-system/'; TOK=DSP+'tokens.css'; INV=SRC+'inventory/'
TO={'chart-ride':'charts-how-they-behave','chart-point':'charts-pointing-and-picking','chart-layouts':'charts-layouts','chart-motion':'charts-movement','chart-marks':'charts-gridlines-and-marks','chart-settings':'charts-settings','chart-empty':'charts-little-to-show','chart-engine':'charts-underneath','chart-rules':'charts','chart-parts':'charts','values':'values','words':'words','today':'where-everything-goes','tiles':'tiles','tile-settings':'tiles-settings','questions':'apps-that-work-things-out'}
_C={d.lower():d for d in os.listdir(DSP+'components') if os.path.isdir(DSP+'components/'+d)}
def ds(i):
    b=i.split('--')[0]
    return '../design-system/index.html#'+(_C.get(b[5:],'start') if b.startswith('part-') else TO.get(b,'start'))
