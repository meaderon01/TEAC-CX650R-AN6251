"""Summarize the physical return lines and command results. Python stdlib."""
from pathlib import Path
import collections,csv,hashlib
root=Path(__file__).resolve().parent
def read(name):
    with (root/name).open() as f:return list(csv.DictReader(f))
fw=root/'firmware'
assert hashlib.sha256((fw/'TEAC6251_v13.hex').read_bytes()).hexdigest()=='5fe70ab76277d17875284602d2d92637d3d5cca409321b5a81399e6ff17ac746'
assert (fw/'edges_us.csv').read_bytes()==(root/'analog/all_edges.csv').read_bytes()
cases=read('analog/named_runs.csv')+read('analog/sweep.csv')
assert len(cases)==205 and all(row['passed']=='1' for row in cases)
for row in cases:
    if row['mode']=='OFF':continue
    assert float(row['assert_ms'])<20 and float(row['release_ms'])+100<260 and float(row['pin20_at_5ms_V'])<.2
    assert float(row['TM2_at_5ms_V'])<.8 and (float(row['TM1_at_5ms_V'])<.8 if row['mode']=='REC' else float(row['TM1_at_5ms_V'])>2)
edges=read('analog/all_edges.csv')
assert len(edges)==204
data=read('firmware/results/outcomes.csv')
assert len(data)==825,len(data)
print('PASS 205 SPICE scenarios including OFF, 12 named active scenarios and 192 sweep rows.')
active=[r for r in cases if r['mode']!='OFF']
for mode in ['PLAY','REC']:
    a=[z for z in active if z['mode']==mode]
    for k in ['pin20_at_5ms_V','assert_ms','release_ms','peak_mA']:
        print(mode,k,'maximum',format(max(float(r[k]) for r in a),'.6f'))
normal=[r for r in data if r['JP2']=='closed' and r['test']=='normal' and r['mode']!='OFF']
assert len(normal)==816
states=collections.Counter()
for r in normal:
    rec=r['mode']=='REC' and r['tab']=='writable'
    assert int(r['J14_assertions'])==int(rec)==int(r['pf5_assertions'])
    assert int(r['J14'])==int(not rec) and int(r['J15'])==int(r['direction']=='FWD')
    assert r['J17']=='0' and r['J19']=='1' and r['pulse_count']=='2'
    assert r['result']==('REC' if rec else 'PLAY')
    for i in ('1','2'):
        width=float(r['pc7_'+i+'_off_ms'])-float(r['pc7_'+i+'_on_ms'])
        assert 119<width<121
    states[(r['mode'],r['direction'],r['tab'],r['result'])]+=1
assert len(states)==8 and set(states.values())=={102}
for key,v in sorted(states.items()):print('PASS',v,*key)
other=[r for r in data if r['test']!='normal' or r['JP2']=='open' or r['mode']=='OFF']
assert len(other)==9
for z in other:
    assert z['J14']=='1' and z['result']==('PLAY' if z['JP2']=='open' else 'STOP')
    assert int(z['J14_assertions'])==int(z['test']=='tab_loss')
    print('PASS',z['direction'],z['mode'],z['test'],'JP2',z['JP2'],z['result'])
print('PASS 825 replay runs, including 204 protected REC requests, 0 REC commands in protected cases.')
assert 'PASS 27 compiled-image checks' in (fw/'results/legacy.txt').read_text()
print('PASS original 27 v1.3 regression checks.')
