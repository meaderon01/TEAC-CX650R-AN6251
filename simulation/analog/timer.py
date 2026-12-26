"""TEAC CX-650R timer. Generate independent ngspice netlists and a feedback table.
Python 3.10+, numpy; ngspice 44.2 used for archive. Run in this directory.
"""
import os, tempfile, subprocess, csv, pathlib, itertools, sys, math
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass,replace,asdict
from pathlib import Path
import numpy as np
from fit_q1 import fit
NG=os.environ.get('NGSPICE','ngspice')
P=Path(__file__).resolve().parent
TR=2.e-8
@dataclass(frozen=True)
class Case:
    name:str='nominal'
    v:float=4.8
    stress:bool=False
    # TTL model = normal, heavy (max low bias), slow (no low bias, max high sink)
    ttl:str='normal'
    ron:float=0.15     # per S902 contact, ohms
    series:float=100
    bias:float=10000
    c617:float=3.3     # uF, TM2
    c618:float=3.3     # uF, TM1
    pc7:float=25       # Thevenin ohms
    r19:float=1000
    r20:float=10000
    drop:float=0
    esr:float=.5
    capscale:float=1
def net(z,mode,t2,dt):
    v=z.v
    a1=z.ron if mode=='REC' else 1e12
    a2=z.ron if mode!='OFF' else 1e12
    k,r,vt=fit(*( (2.5,7,5) if z.stress else (1.6,1.1,.9)))
    # Piecewise approximation to bipolar TTL bias. At logic low current flows OUT of the TTL input.
    # Tapers near 1.3 V. At high, current flows into the input.
    if z.ttl=='normal':lo='max(0,(v(rail)-0.7-v(x))/4000)';hi='5u'
    if z.ttl=='heavy':lo='1.6m';hi='40u'
    if z.ttl=='slow':lo='0';hi='40u'
    # precharged deck capacitors; shift origin to 1 ms before timer probe.
    return f"""CX650R A2 {mode} | {z.name} | local MOS fit, no vendor macro
.temp 25
.options method=gear maxord=2 reltol=3e-6 vntol=1e-7 abstol=1e-10
Vdeck rail 0 {v}
Vdrive src 0 PULSE(0 {v-z.drop:.9g} 1m 20n 20n 119.99998m {t2:.12g})
Rpad src pc7 {z.pc7}
R19 pc7 gate {z.r19}
R20 gate 0 {z.r20}
* Q1.1 gate, Q1.2 source, Q1.3 drain. Vsense isolates channel current.
Vsense pin20 qd 0
M1 qd gate 0 0 CJ7002 L=10u W=10u
.model CJ7002 NMOS(level=1 vto={vt:.11g} kp={k:.11g} rd={r:.11g} rs=0 lambda=0 tnom=25)
Cgs gate 0 {45*z.capscale:g}p
Cgd gate pin20 {5*z.capscale:g}p
Cds pin20 0 {20*z.capscale:g}p
Rprobe pin20 0 100Meg
* TM2 playback, U607 pins 2 and 5.
Rs902b pin20 s2 {a2}
R638 s2 tm2 {z.series}
R639 rail tm2 {z.bias}
Re617 tm2 y2 {z.esr}
C617 y2 0 {z.c617:.8g}u
X607a tm2 rail ttl
X607b tm2 rail ttl
* TM1 additional REC request, U616 pin 10.
Rs902a pin20 s1 {a1}
R640 s1 tm1 {z.series}
R641 rail tm1 {z.bias}
Re618 tm1 y1 {z.esr}
C618 y1 0 {z.c618:.8g}u
X616 tm1 rail ttl
.subckt ttl x rail
Bload 0 x I=({lo})*0.5*(1-tanh((v(x)-1.31)/0.16))-({hi})*0.5*(1+tanh((v(x)-1.65)/0.16))
.ends ttl
.tran {dt:g} {(t2+.222 if mode!='OFF' else .316):.12g} 0 {dt:g}
.control
set wr_singlescale
set wr_vecnames
set numdgt=10
run
wrdata trace.dat v(pc7) v(gate) v(pin20) v(tm2) v(tm1) i(Vsense)
quit
.endc
.end
"""
def once(z,mode,period,dt=40e-6):
    with tempfile.TemporaryDirectory() as td:
        d=Path(td);s=net(z,mode,period,dt);(d/'timer.cir').write_text(s)
        r=subprocess.run([NG,'-n','-b','timer.cir'],capture_output=True,cwd=d,text=True)
        if r.returncode or not (d/'trace.dat').is_file() or 'aborted' in r.stderr.lower():raise RuntimeError(r.stdout[-500:]+r.stderr[-1000:])
        q=np.loadtxt(d/'trace.dat',skiprows=1).T
        assert q[0,-1]>(period+.2219 if mode!='OFF' else .3159) and np.isfinite(q).all()
        return s,q
def edges(q,mode,start,fall=.8,rise=2.0):
    t,pc,g,d,p,r,i=q
    def crossing(x,base,dn,val):
        j=np.searchsorted(t,base)
        found=np.nonzero(x[j:]<=val if dn else x[j:]>=val)[0]
        if len(found)==0:return math.inf
        k=j+found[0]
        if k==j:return 0.
        return max(0,t[k-1]+(t[k]-t[k-1])*(val-x[k-1])/(x[k]-x[k-1])-base)
    def per(x):return crossing(x,start,True,fall),crossing(x,start+.12,False,rise)
    a,b=per(p);u,w=per(r)
    if mode=='OFF':return 0.,0.,0.,0.
    if mode=='PLAY':return a,b,0.,0.
    # Gated REC requires BOTH lines low. It releases as soon as either is high.
    return a,b,max(a,u),min(b,w)
def analyze(z,mode,save=False,dt=40e-6):
    # First pass then update the second start for the measured latest release + 100 ms.
    # Round to a 250 us tick. OFF has a single pulse. Unused SPICE pulse excluded.
    period=.25
    if mode!='OFF':
        s,q=once(z,mode,period,dt)
        a,b,c,e=edges(q,mode,.001+TR/2)
        if np.isfinite(b) and 0<b<.16 and max(a,c)<.02:
            period=.12+.1+(math.ceil(b/.00025)-1)*.00025
    else: period=.45
    s,q=once(z,mode,period,dt)
    t,pc,g,d,p,r,i=q
    assert np.sum(np.diff((pc>2).astype(int))==1)==(1 if mode=='OFF' else 2)
    starts=(.001+TR/2,.001+TR/2+period)
    delays=sum([edges(q,mode,start) for start in starts],())
    vals=[]
    for start in starts[:1 if mode=='OFF' else 2]:
        idx=(t>=start)&(t<start+.12)
        def v(x,ms):return float(np.interp(start+ms*.001,t,x))
        vals.append([v(g,5),v(d,5),v(p,5),v(r,5),np.max(i[idx])*1000,np.max((i*d)[idx])*1000,v(d,.25),v(d,119),v(p,119),v(r,119)])
    vg,d5,p5,r5,pk,pw,d25,ds,ps,rs=np.max(vals,axis=0)
    proper=all(x<.020 for x in delays[::2]) and all(x+.1<.260 for x in delays[1::2]) and d5<.2
    if mode=='PLAY':proper=proper and min(r)>2.0
    if mode=='OFF':proper=min(r)>2 and min(p)>2
    if mode!='OFF':
        for a in starts:
            idx=(t>a+.005)&(t<a+.11995)
            proper=proper and np.max(p[idx])<.8 and (mode!='REC' or np.max(r[idx])<.8)
    out=dict(case=z.name,mode=mode,vcc=z.v,gate_V=vg,peak_mA=pk,peak_channel_mW=pw,pin20_at_250us_V=d25,pin20_at_5ms_V=d5,TM2_at_5ms_V=p5,TM1_at_5ms_V=r5,pin20_end_V=ds,TM2_end_V=ps,TM1_end_V=rs,assert_ms=max(delays[::2])*1e3,release_ms=max(delays[1::2])*1e3,period_ms=period*1e3 if mode!='OFF' else 0,passed=int(proper))
    if save:
        tag=f'{z.name}_{mode}'
        (P/'netlists').mkdir(exist_ok=True)
        (P/'netlists'/f'{tag}.cir').write_text(s)
        # Active edge at t=0 on the compact CSVs. Include nonlinear transitions.
        samples=[np.arange(-.5,period*1e3+220.5 if mode!='OFF' else 300,.25)]
        for st in ([0,period*1e3] if mode!='OFF' else [0]):
            samples += [st+np.arange(0,3,.01),st+np.arange(119.9,150,.05),st+np.arange(-.0001,.002,.00002)]
        ts=np.unique(np.round(np.concatenate(samples),8))
        data=np.array([ts]+[np.interp(ts*.001+starts[0],t,x) for x in q[1:]]).T
        (P/'traces').mkdir(exist_ok=True)
        np.savetxt(P/'traces'/f'{tag}.csv',data,header='time_ms,pc7_V,gate_V,pin20_V,TM2_V,TM1_V,channel_A',comments='',delimiter=',',fmt='%.9g')
    return out,[z.name,mode]+[round(a*1e6,3) for a in delays]
nom=Case()
stress=Case('stress',4.75,True,'heavy',1,105,9500,3.96,3.96,80,1010,9900,.50,2,3)
slow=replace(stress,name='slow_release',ttl='slow',bias=10500)
hi=Case('high_supply',5.25,False,'normal',.01,95,10000,3.96,3.96,20,990,10100,0,.05)
mixed=replace(stress,name='unequal',c617=2.64,c618=3.96,drop=.0)
case_list=[nom,replace(nom,name='nominal5',v=5),stress,slow,hi,mixed]
def writecsv(f,rows):
    with (P/f).open('w',newline='') as b:
        co=csv.DictWriter(b,fieldnames=rows[0].keys());co.writeheader();co.writerows(rows)
def named():
    results=[];fw=[]
    for z in case_list:
        for m in ('PLAY','REC') if z!=nom else ('OFF','PLAY','REC'):
            out,line=analyze(z,m,True)
            print(z.name,m,'peak mA, gate V, pin20, TM2, TM1, max on/off ms, status:',*[round(out[k],5) for k in ['peak_mA','gate_V','pin20_at_5ms_V','TM2_at_5ms_V','TM1_at_5ms_V','assert_ms','release_ms','passed']],flush=True)
            results.append(out)
            if m!='OFF':fw.append(line)
    writecsv('named_runs.csv',results)
    writecsv('parameters.csv',[asdict(z) for z in case_list])
    with (P/'feedback.csv').open('w',newline='') as f:
        w=csv.writer(f,lineterminator='\n');w.writerow('case,mode,d1_on,d1_off,r1_on,r1_off,d2_on,d2_off,r2_on,r2_off'.split(','));w.writerows(fw)
    assert all(q['passed'] for q in results)
if __name__=='__main__':named()
