"""Local on-state fits for CJ 2N7002. Python 3, standard library only.
Source: JSCJ SOT-23 2N7002 Rev 2.0, at 25 C, pp. 2-3.
https://www.jscj-elec.com/gallery/file/2N7002%20SOT-23%20V2.0.pdf
These are illustrative DC fits, not vendor SPICE models or guaranteed bounds.
"""
from math import sqrt

def fit(th, r5, r10):
    # W/L = 1. Source is tied to body. RD is a resistor between die and pin.
    # At threshold the channel is saturated Id = KP*(Vth - VTO)^2/2.
    # In triode Id = KP*u*(Vgs - VTO - u/2), u = Vds - Id*RD.
    def r_channel(k, vt, vgs, current):
        vov = vgs - vt
        return 2.0 / (k * (vov + sqrt(vov*vov - 2*current/k)))
    low, high = 0.05, 5.0
    for _ in range(70):
        k = (low + high) / 2
        vt = th - sqrt(2 * 250e-6 / k)
        r = r5 - r_channel(k, vt, 5, 0.05)
        delta = r + r_channel(k, vt, 10, 0.5) - r10
        if delta < 0:
            low = k
        else:
            high = k
    assert r > 0 and abs(delta) < 1e-8
    return (k, r, vt)

if __name__ == '__main__':
    for name, th, r5, r10 in (("typical",1.6,1.1,0.9),("stress",2.5,7,5)):
        k, r, vt = fit(th, r5, r10)
        print(f".model {name} NMOS (LEVEL=1 KP={k:.9f} RD={r:.9f} VTO={vt:.9f} RS=0 LAMBDA=0 TNOM=25)")
        for voltage, current, resistance in ((5,0.05,r5),(10,0.5,r10)):
            vds = current*(resistance-r)
            assert 0 < vds < voltage-vt
            assert abs(k*vds*(voltage-vt-0.5*vds)-current) < 1e-8
        assert abs(k*(th-vt)**2/2-250e-6) < 1e-8
        for supply in (4.8, 5):
            gate = supply*10/11
            for load in (0.001, 0.05, 0.10):
                vov=gate-vt
                r0=r+(vov-sqrt(vov*vov-2*load/k))/load
                print(f"  Vgs {gate:.3f} V, Id {load*1000:.1f} mA, Rds {r0:.3f} ohm")
