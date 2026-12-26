StockStop v1.3    /    Verification notes

The test logs refer to the release HEX in the parent folder. build.txt
identifies the HEX and its 32 KiB binary padded with FF after the code.
The application uses 11,590 flash bytes and 343 bytes of static RAM.
The .bin is reproducible from the supplied HEX and is not needed for ISP.

HOST REGRESSION AND TIMER TESTS

From the package root on Linux with a C++17 compiler, run

  bash tests/run.sh
  python3 tests/rc_check.py

results.txt contains all seven successful native runs. The first six
suites reuse v1.1 scenarios with v1.3 firmware, mock GPIO and injected
interrupts. Their default reset flags omit a fresh power-on. The standalone
D8 record checks in transport.cpp exercise an incomplete command. The
complete manual gesture tests are in record.cpp and timing.cpp.
timer.cpp sets a cold power-on flag, models the two timer feedback paths,
samples the timer ISR at 4 kHz and runs the main loop once per millisecond.
It also injects short interrupts between foreground passes. An open tab
is modeled by a low permit. These are digital cases, not a statistical
reliability estimate. rc.txt is a separate ideal RC calculation using
nominal component values and illustrative variation. It does not model
MOSFET switching, leakage, aging, EMI or the actual TEAC gate thresholds.

COMPILED AVR SIMULATION

The build used Arduino AVR Boards 1.8.8 (Leonardo pin map), Arduino
avr-gcc 7.3.0 and a 16 MHz ATmega32U4. To regenerate a binary from
the HEX with AVR binutils and run the included simavr 1.6 checks

  avr-objcopy -I ihex -O binary --gap-fill=0xff --pad-to=0x8000 TEAC6251_v13.hex /tmp/teac13.bin
  sha256sum /tmp/teac13.bin
  g++ -std=c++17 -O2 -I/usr/include/simavr tests/simavr/binary13.cpp -lsimavr -o /tmp/teac13sim
  /tmp/teac13sim /tmp/teac13.bin

Use the simavr development headers and library. The harness supplies
MCUSR, pin, jumper and EEPROM states. board.h implements write-one-to-clear
for PCIFR only if simavr lacks that register handler. simavr/results.txt
covers 27 checks including 20 microsecond permit-loss events on each side.
These are firmware output tests. They cannot verify JP2 or record audio.

To rebuild from source, export ARDUINO_AVR pointing to the root of the
Arduino AVR Boards package containing cores and variants. Put the matching
AVR toolchain bin directory on PATH. Run bash build.sh from the package
root. Compare the hashes in tests/build.txt. The installer deliberately
accepts only the supplied image. Rebuilding under different toolchains
can change its contents. Do not substitute a different HEX in this package.

The timer matrix includes all four tab combinations, both directions,
three switch settings, two command delays and nine combinations of RC
release timing. A case intentionally demonstrates the known stuck REC
hazard on TIMER PLAY with a writable cassette. The separate resistance
sweep assumes symmetric RC paths. No specific transistor model was used.

ISP INSTALLER

See installer.txt for the hashes and 28 host-side results. The programming
fixture is not bundled. No Nano, deck or physical board was connected.
