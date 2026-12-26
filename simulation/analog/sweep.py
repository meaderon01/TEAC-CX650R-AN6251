"""Combinational sensitivity study. Both 120 ms probes. No statistical interpretation."""
from timer import *
from time import monotonic
def scenarios():
    for v,ss,load,prof in itertools.product([4.75,4.8,5.,5.25],[False,True],['normal','heavy','slow'],['fast','slow','high_play_cap','high_rec_cap']):
        # Each row is an engineering scenario, not a part guarantee.
        z=Case('%g_%s_%s_%s'%(v,'weak' if ss else 'typ',load,prof),v,ss,load)
        if ss:z=replace(z,pc7=80,r19=1010,r20=9900,drop=.50,capscale=3)
        else:z=replace(z,pc7=20,r19=990,r20=10100)
        if prof=='fast':z=replace(z,series=95,bias=9500,esr=.05,ron=.01,c617=2.64,c618=2.64)
        if prof=='slow':z=replace(z,series=105,bias=10500,esr=2,ron=1,c617=3.96,c618=3.96)
        if prof=='high_play_cap':z=replace(z,series=105,bias=9500,esr=1,ron=1,c617=3.96,c618=2.64)
        if prof=='high_rec_cap':z=replace(z,series=95,bias=10500,esr=.05,ron=.01,c617=2.64,c618=3.96)
        for mode in ('PLAY','REC'):yield z,mode
def assess(x):
    z,mode=x
    out,fb=analyze(z,mode,False,dt=125e-6)
    return {**out,**asdict(z)},fb
if __name__=='__main__':
    ts=monotonic()
    data=[];timings=[]
    with ThreadPoolExecutor(max_workers=int(os.environ.get('JOBS','5'))) as ex:
        for row in ex.map(assess,scenarios()):
            data.append(row[0]);timings.append(row[1])
            if len(data)%32==0:print(len(data),'elapsed',round(monotonic()-ts,2),flush=True)
    writecsv('sweep.csv',data)
    with (P/'all_edges.csv').open('w',newline='') as f:
        f.write((P/'feedback.csv').read_text())
        csv.writer(f,lineterminator='\n').writerows(timings)

    for mode in ('PLAY','REC'):
        l=[r for r in data if r['mode']==mode]
        print(mode,sum(q['passed'] for q in l),'/',len(l))
        for metric in ['assert_ms','release_ms','pin20_at_5ms_V','TM2_at_5ms_V','TM1_at_5ms_V','peak_mA','gate_V']:
            if mode=='PLAY' and 'TM1' in metric:continue
            print(metric,round(min(r[metric] for r in l),5),round(max(r[metric] for r in l),5),max(l,key=lambda r:r[metric])['case'])
    assert len(data)==192 and all(r['passed'] for r in data)
