"""Ideal switch model of the C617 and C618 timing branches, per service p.35.
No semiconductor model, transistor transient rating, threshold guarantee or bench data.
"""
from math import exp,log
from itertools import product

def estimate(v, rs, rp, c, n):
    # The cap is charged to v through rp before S902 is first driven.
    # rs is each path to an ideal ground. rp remains in circuit throughout.
    tau=c/(1/rs+1/rp)
    low=v*rs/(rs+rp)
    end=low+(v-low)*exp(-0.120/tau)
    imin=n*v/(rp+rs)
    initial=n*v/rs
    decay=-tau*log((0.2*v-low)/(v-low))
    rise=-rp*c*log((v-0.8*v)/(v-end))
    return initial,imin,decay,rise

print('TEAC R638-641, C617-618. Independent ideal branches. No ESR or switch loss.')
for n in (1,2):
    i,j,d,r=estimate(5.0,100,10000,3.3e-6,n)
    print('%s at 5 V  initial %.1f mA, steady %.3f mA, fall to 20%% %.3f ms, rise to 80%% %.2f ms'
           % ('PLAY' if n==1 else 'REC',i*1e3,j*1e3,d*1e3,r*1e3))
# Illustrative sensitivity exercise, not a tolerance claim for aging parts.
print('Illustrative sweep 4.8/5 V, R +/-5%, C +/-20%, 1 or 2 parallel paths.')
cases=[estimate(*values) for values in product((4.8,5.0),(95,100,105),
       (9500,10000,10500),(2.64e-6,3.3e-6,3.96e-6),(1,2))]
for i,j,d,r in cases:
    assert d<0.020 and r+0.100<0.260
print('PASS %d combinations. Slowest 20%% fall %.3f ms and 80%% rise %.2f ms.'
      % (len(cases),max(a[2] for a in cases)*1000,max(a[3] for a in cases)*1000))
print('20%/80% are illustrative voltage crossings, not measured logic thresholds.')

# Equal branches share a common finite switch resistance. Each branch
# sees its own series resistor plus n times the switch resistance. This
# is an illustrative resistance sweep, not a 2N7002 device simulation.
print('Shared switch sensitivity at 4.8 V, nominal components, both branches charged.')
print('Ideal 4.8 V PC7 high, 1k series and 10k load -> %.3f V gate.'%(4.8*10/11))
for resistance in (0.05,5.3,7.5,20,50):
    initial,steady,decay,rise=estimate(4.8,100+2*resistance,10000,3.3e-6,2)
    assert decay<0.020 and rise+0.100<0.260
    print('R = %5.2f ohms, initial %.2f mA, steady %.3f mA, steady J1.20 %.2f mV, fall to 20%% %.3f ms'
          % (resistance,initial*1000,steady*1000,steady*resistance*1000,decay*1000))
print('Resistance is assumed constant. Verify the exact part under load with a scope.')
