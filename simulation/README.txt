TEAC CX-650R   |   Rev A2 or equivalent Rev A1 retrofit   |   StockStop v1.3
Timer driver simulations   /   December 26, 2026

Start with CX650R_Timer_Test.pdf. This archive contains offline tests only.
No files need to be installed on your adapter. The HEX is an unchanged
test input. The firmware, board and manufacturing files were not revised.

REPRODUCE

Linux, ngspice 44.2, Python 3.11 or newer, numpy, g++ with C++17,
libsimavr-dev 1.6. Keep assertions enabled. Run from the extracted folder.
Set NGSPICE to an absolute executable path if it is not on PATH.

    python3 analog/dc_test.py
    python3 analog/timer.py
    python3 analog/sweep.py
    cp analog/all_edges.csv firmware/edges_us.csv
    (cd firmware && python3 replay.py edges_us.csv --out results --legacy)
    python3 verify_results.py

To check only the stored output, run the last command alone. For a single
ngspice waveform, run the following in a new working directory with the
specified netlist. The control section writes trace.dat in the current
directory and overwrites it when another circuit is simulated.

    ngspice -n -b /path/to/analog/netlists/nominal_REC.cir

The netlists begin 1 ms before the first PC7 probe. Trace CSVs use time
relative to the first rising edge. Firmware CSV times are relative to the
first AVR instruction. Times exclude the real supply rise and oscillator
startup. The schematic and controller code are from the original project.

SIGNALS

Q1 is an enhancement-mode N-channel MOSFET. U2 PC7 goes through 1 kΩ R19
to gate pin 1. R20 returns the gate to source at ground through 10 kΩ.
Drain pin 3 pulls J1.20 low. The released drain voltage depends on S902.
Do not expect a definite high voltage with TIMER OFF.

S902 PLAY selects TM2. C617 (3.3 µF) discharges through R638 (100 Ω).
R639 (10 kΩ) pulls it up. TM2 drives two U607 inputs, leading to the
selected active-low direction input on J1.7 or J1.8. REC also selects TM1.
C618 (3.3 µF), R640 (100 Ω), R641 (10 kΩ) drive one U616 input. The
branches share the drain during discharge and recovery in REC. With no
other commands, J1.10 is asserted when both branches are low and releases
when either returns high. S904 is already set, other transport controls
are idle, the tab switch is functional and the deck logic has settled.
The simulated recording path observes the direction-selected permission
on pin 11 and the record command on pin 14 after the ideal U1 buffer.

ANALOG MODEL

The manufacturer guaranteed resistance points at Vgs=5 and 10 V do not
directly cover the nominal 4.35 V gate. No factory SPICE macro was used.
fit_q1.py fits a level-1 NMOS plus RD at 25 C to the threshold and the two
DC resistance points. The second model combines the higher stated values
as a sensitivity exercise. The two fits are not production bounds.
dc_test.py rechecks all six operating points with ngspice. Cgs, Cgd and
Cds are fixed at 45, 5 and 20 pF respectively or scaled together by 3.
The nominal PC7 source resistance of 25 Ω, gate capacitance curve,
contact resistance and capacitor ESR are estimates. Estimated peaks on
the first few nanoseconds depend on these choices. OFF has no deck load,
but the idealized gate transition can cause a displacement current.

The TTL loads are behavioral approximations inspired by the bipolar input
circuits and specifications. The nominal input supplies current through
an effective 4 kΩ below threshold and draws 5 µA when high. The heavy
variant uses 1.6 mA low and 40 µA high per input. The slow variant uses
zero low-state assistance and 40 µA high leakage. The model uses smooth
transitions. These are sensitivity cases, not guaranteed curves. It uses
0.8 V falling and 2.0 V rising as digital recognition limits. Actual gates
can change state inside that window. Downstream gates and the selected
direction are represented by logic, rather than individual transistors.

Each active run uses a first pass to estimate recovery. A second pass
places the next pulse after that recovery and the firmware's 100 ms
quiet interval rounded to the 250 µs sampling grid. Each analog pulse is
120 ms. The simulated HEX and SPICE pulse separations differed by less
than 0.36 ms in all two-pulse cases.
Assertions must settle before 20 ms and release plus quiet time before
260 ms. Pin 20 below 0.2 V at 5 ms is a project bench target. The actual
logic limits apply at the capacitor nodes. One OFF case uses a single
pulse, an open switch, and checks that neither return asserts.
On the firmware side, simavr generates the actual two pulses. It receives
the computed digital edges relative to each PC7 transition. This is a
two-stage replay, without a continuous mixed-signal solver. The C++ test
checks both output state and transient record assertions.

FILES AND COVERAGE

analog/parameters.csv describes six named profiles, each run in PLAY and
REC. The nominal profile also includes OFF. The analog/sweep.csv grid
adds 192 scenarios, comprising 4 supplies, 2 Q1 profiles, 3 TTL loads,
4 passive profiles, and 2 modes. Some values repeat between use cases.
Sweep columns c617 and c618 use µF. Series, bias, r19, r20, ron, esr
and pc7 are resistances in ohms. Drop is a source voltage reduction in V.
These are grouped profiles. This is not a statistical yield prediction.
Timing, gate and low-level columns summarize both pulses conservatively
by using the greater value. For PLAY, TM1 is inactive and high. The
peak_mA field is model channel current including switching effects.
analog/netlists and analog/traces cover the named cases. analog/sweep.py
regenerates the additional cases. analog/all_edges.csv contains 204 pairs
of pulse timings in microseconds. firmware/results has test logs and
the exact simulator transitions. See firmware/README.txt for signal keys.

FIRMWARE AND HARDWARE LIMITS

The reset flag must represent a clean power-on. Brownout, mixed reset flags,
held inputs or other startup transients can suppress the timer. A stuck REC
key hidden by the deck gating can make a TIMER PLAY response look like REC.
A falsely high tab switch signal can defeat protection. A physically taped
hole may look writable. With JP2 installed, a fresh power-up in TIMER REC
can overwrite a writable cassette. Keep TIMER OFF except for deliberate use.

The test does not simulate the deck's power ramp, hot transistor behavior,
aged contacts, EMI, tab sensor integrity, motors, head movement or actual
audio. Confirm one real board first, using the protected bench procedure
in the report. Never connect the programmer to an installed board.

REFERENCES

TEAC CX-650R service manual supplied with the project, PDF pp. 36–37.
CX650R_Rev_A2.zip schematic, part list and StockStop v1.3 release HEX.
JSCJ 2N7002 SOT-23 Rev 2.0, pp. 1–3
https://www.jscj-elec.com/gallery/file/2N7002%20SOT-23%20V2.0.pdf
https://jlcpcb.com/partdetail/2N7002/C8545
Texas Instruments SN7402 and SN7400, bipolar TTL input characteristics
https://www.ti.com/lit/ds/symlink/sn7402.pdf
https://www.ti.com/lit/ds/symlink/sn7400.pdf
Microchip ATmega16U4/32U4 register and input specifications
https://ww1.microchip.com/downloads/en/devicedoc/atmel-7766-8-bit-avr-atmega16u4-32u4_datasheet.pdf
