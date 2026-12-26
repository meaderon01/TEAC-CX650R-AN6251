"""Exercise both fit cards in ngspice at their data sheet calibration points."""
import re, subprocess,tempfile,os
from pathlib import Path
from fit_q1 import fit
def test(name,th,r5,r10):
    kp,rd,vt=fit(th,r5,r10)
    out=[]
    for label,vg,vd,expected in [('Vth',th,th,.00025),('R5',5,r5*.05,.050),('R10',10,r10*.5,.500)]:
        text=f"""Q1 DC validation ({name}, {label})
.temp 25
V1 d 0 {vd:g}
V2 g 0 {vg:g}
M1 d g 0 0 CJ7002 L=10u W=10u
.model CJ7002 nmos(level=1 kp={kp:.11g} rd={rd:.11g} vto={vt:.11g} rs=0 lambda=0 tnom=25)
.options reltol=1e-7 abstol=1e-12
.control
op
print -i(v1)
quit
.endc
.end
"""
        with tempfile.TemporaryDirectory() as td:
            (Path(td)/'check.cir').write_text(text)
            r=subprocess.run([os.getenv('NGSPICE','ngspice'),'-n','-b','check.cir'],cwd=td,capture_output=True,text=True,check=True)
            line=next(x for x in r.stdout.splitlines() if '-i(v1)' in x)
            current=float(line.split('=')[-1])
            assert abs(current/expected-1.)<.001,(text,line)
            out.append(f'PASS  {name:10} {label:4}   Vgs={vg:.3f} V   Vds={vd:.4f} V    expected {expected*1000:8.3f} mA    fitted {current*1000:8.3f} mA')
    return out
if __name__=='__main__':
    print('ngspice calibration check at 25 C. These are fit points, not independent validation.')
    print(*test('typical',1.6,1.1,.9),*test('stress',2.5,7,5),sep='\n')
