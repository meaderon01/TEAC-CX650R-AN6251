CX-650R Rev A2    /    StockStop v1.3 firmware replay

The simulator runs the exact TEAC6251_v13.hex from Rev A2, byte-identical
to the v1.3 image from Rev A1. No firmware was rebuilt or edited. This is
an offline test. No programmer, physical board, deck or cassette is involved.

REPRODUCE
Run in this directory on Linux with g++, Python 3 and libsimavr-dev
(tested Debian amd64 simavr 1.6+dfsg-3+b3). Do not disable assertions.

    python3 replay.py edges_us.csv --out rerun --legacy

Omit --legacy to skip the 27 independent original digital checks.
For a nonstandard library location set SIMAVR_INC to the directory with
sim_avr.h, and set SIMAVR_LIB and LD_LIBRARY_PATH to the library directory.
Each row is replayed on four independent cold starts. Change --jobs 4 to
choose another number of parallel processes. The script raises an error
if a test fails or if the firmware or reconstructed flash checksum differs.

SIGNALS AND ASSUMPTIONS
edges_us.csv is a copy of the analog run's all_edges.csv. d1_on and d2_on
are the direction key assertion delays in microseconds from PC7 rising.
d1_off and d2_off are delays to release from PC7 falling. The r columns
use the same definitions for the gated record key at J1.10. The PLAY rows
skip r. These are logic-level delays from a separate analog simulation.
The AVR itself generates both PC7 pulses during the replay. The harness
schedules feedback relative to each actual rising and falling edge.
Timing resolution is one 16 MHz tick, with delivery on an instruction
boundary. The simulated MCU uses digital levels and does not model the
MOSFET, supply ramp, clock startup, logic thresholds or brownout physics.

The ATmega32U4 model is initialized at 16 MHz with MCUSR=1 (clean power-on)
and JP1 fitted. board.h reproduces write-one-to-clear behavior on PCIFR
if that handler is missing in simavr 1.6. The run lasts 3.25 seconds from
AVR startup. Commands must be stable by the 20 ms sample. Return and
100 ms quiet qualification must finish before the 260 ms timeout.
J1.15 starts high (FWD). For a reverse launch, the simulated tab switches
1 ms after J1.15 changes. The opposite cassette side always has the
opposite tab state to exercise the direction-dependent permit input.
In the closed position JP2 passes PF5 through the enabled 74ACT244.
With JP2 open, U1.4 is assumed held high by the existing pull-up. Thus
the deck can see PLAY even if the MCU itself requested REC. U1 is modeled
as an ideal non-inverting buffer. Socket outputs are inferred logic
levels, not measurements, and no erase audio, solenoid or tape response
is simulated.

RESULT FILES
results/outcomes.csv contains one row per cold start. results/events.csv
reports transitions and selected snapshots. J7, J8, J10, etc. mean socket
J1 pins. 1 is high and 0 is low. In outcomes.csv the pin columns show
final states. Time columns use milliseconds since MCU start. Negative times
mark events that did not occur. J14_assertions counts record commands that
reach pin 14, including any later canceled by loss of permission. The
maximum scheduling lag in microseconds excludes rounding to the nearest
16 MHz tick. The legacy suite uses its own ideal, short-delay feedback.

  PC7   MOSFET drive, active high           J7    reverse key, active low
  J8    forward key, active low             J10   REC key, active low
  J11   selected side writable if high      J12   PAUSE, active low
  PF5   AVR REC output, active low          J14   socket REC, active low
  J15   direction, high FWD and low REV     J17   PLAY, active low
  J19   STOP, active low                    J22   FF, active low
  J23   REW, active low

Normal cases include both directions with writable and protected sides.
A protected timer REC request must result in playback only. OFF has no
returned key pulse and must stay stopped after one probe. The first REC
input pair is reused for both directions with JP2 open and for these tests.

  stuck       Direction key held low beyond the release timeout. Expect STOP.
  omit_rec2   Second pulse lacks the REC signal. Expect STOP.
  tab_loss    Remove permission 70 ms after PF5 asserts for 20 ms.
              The command must drop in less than 1 ms of simulated time,
              and no restart is allowed for the rest of the run.

These faults do not cover a mechanically stuck REC button hidden by the
deck's gating during TIMER PLAY. If it produces two valid REC responses,
the firmware has no separate indication of the user's intended mode.
A stuck-high permit signal can also mask physical tape protection.
Check the actual deck with JP2 open and a disposable cassette before use.
