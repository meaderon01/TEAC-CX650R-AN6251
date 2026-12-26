"""Apply measured or computed digital edge delays to a separately booted AVR per test."""
import argparse
import concurrent.futures
import csv
import math
import os
from pathlib import Path
import subprocess
import sys
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('stimuli', type=Path, nargs='?', default=Path('edges_us.csv'))
parser.add_argument('--out', type=Path, default=Path('results'))
parser.add_argument('--jobs', type=int, default=4)
parser.add_argument('--legacy', action='store_true', help='Also rerun prior, independent binary suite')
args = parser.parse_args()
src = Path(__file__).resolve().parent
args.out.mkdir(parents=True, exist_ok=True)

headers = 'case,mode,d1_on,d1_off,r1_on,r1_off,d2_on,d2_off,r2_on,r2_off'.split(',')
with args.stimuli.open(newline='') as f:
    inp = csv.DictReader(f)
    if inp.fieldnames != headers:
        raise ValueError(headers)
    data = list(inp)
cases = []
def add(ts, direction, protected=False, jp2=True, fault='normal'):
    desc = [ts['case'], ts['mode'], ('REV' if direction else 'FWD') if ts['mode'] != 'OFF' else 'none',
            'protected' if protected else 'writable', 'closed' if jp2 else 'open', fault]
    delays = [float(ts[k]) for k in headers[2:]]
    if any(x < 0.0 or not math.isfinite(x) for x in delays):
        raise ValueError(ts)
    cmd = [ts['mode'], str(int(direction)), str(int(protected)), str(int(jp2)), fault, *map(str,delays)]
    cases.append((desc, cmd))

for ts in data:
    if ts['mode'] not in ('PLAY','REC'):
        raise ValueError(ts)
    for direction in (False, True):
        for protect in (False, True):
            add(ts, direction, protect)

off = {**dict.fromkeys(headers, '0'), 'mode':'OFF', 'case':'no_feedback'}
add(off, False)
rec = next((t for t in data if t['mode'] == 'REC'), None)
if rec:
    for direction in (False, True):
        add(rec, direction, jp2=False)
        for fault in ('stuck', 'omit_rec2', 'tab_loss'):
            add(rec, direction, fault=fault)
ids = 'case,mode,direction,tab,JP2,test'.split(',')
summary = ('pulse_count,pc7_1_on_ms,pc7_1_off_ms,pc7_2_on_ms,pc7_2_off_ms,'
           'dir_low_ms,play_on_ms,pf5_low_ms,tab_low_event_ms,pf5_return_high_ms,'
           'pf5_assertions,J14_assertions,J11,J12,PF5,J14,J15,J17,J19,J22,J23,'
           'result,peak_event_lag_us').split(',')
events = 'time_ms,event,PC7,J7,J8,J10,J11,J12,PF5,J14,J15,J17,J19,J22,J23'.split(',')

with tempfile.TemporaryDirectory() as d:
    d = Path(d)
    flash = d/'flash.bin'
    subprocess.run([sys.executable,src/'ihex.py',src/'TEAC6251_v13.hex',flash],check=True)
    def build(name):
        options = ['-std=c++17','-O2','-Wall','-Wextra','-I'+os.environ.get('SIMAVR_INC','/usr/include/simavr')]
        if os.environ.get('SIMAVR_LIB'):
            options.append('-L'+os.environ['SIMAVR_LIB'])
        subprocess.run(['g++',*options,src/(name+'.cpp'),'-lsimavr','-o',d/name],check=True)
    build('deck')
    def run(case):
        desc, inputs = case
        p = subprocess.run([d/'deck', flash, *inputs],capture_output=True,text=True,timeout=90)
        if p.returncode:
            raise RuntimeError(str(desc)+'\n'+p.stdout+p.stderr)
        lines = list(csv.reader(p.stdout.splitlines()))
        ev = [x[1:] for x in lines if x[0]=='E']
        stat = [x[1:] for x in lines if x[0]=='S']
        if len(stat)!=1 or len(stat[0])!=len(summary) or not ev or any(len(x)!=len(events) for x in ev):
            raise RuntimeError(p.stdout)
        return desc,stat[0],ev
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        out = list(pool.map(run, cases))
    with (args.out/'outcomes.csv').open('w',newline='') as f, (args.out/'events.csv').open('w',newline='') as g:
        a,b = csv.writer(f),csv.writer(g)
        a.writerow(ids+summary)
        b.writerow(ids+events)
        for desc,stat,ev in out:
            a.writerow(desc+stat)
            for event in ev:
                b.writerow(desc+event)
    print('PASS',len(out),'replays,',sum(len(o[-1]) for o in out),'logged events')
    if args.legacy:
        build('binary13')
        with (args.out/'legacy.txt').open('w') as f:
            subprocess.run([d/'binary13',flash],stdout=f,check=True,timeout=190)
        print((args.out/'legacy.txt').read_text().splitlines()[-1])
