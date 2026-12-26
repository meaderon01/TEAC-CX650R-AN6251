StockStop v1.3   /   Source and original regression checks

Open TEAC6251_v13/TEAC6251_v13.ino. The main sketch is intentionally short.
The controller logic lives in controller.h and the timer state machine
in timer.h. Keep all three in the same sketch folder. The Rev A1 comments
refer to the original release. Rev A2 uses the identical MCU mapping.
Read ../programming/START_HERE.txt for hardware and programming instructions.

The matching release HEX here is used by the original tests. Flash with
the original installer in ../programming/Rev_A1 or ../programming/Rev_A2. The installer accepts
the checked release HEX. A custom build with a different checksum will
be rejected. Do not edit the release checksum to force an installation.

For the optional Linux build and tests, see tests/README.txt. The AVR
core uses the Leonardo pin map. The target is the dedicated all-in-one
board with a working 16 MHz crystal. No bootloader is required.

Rebuild verification
   Arduino AVR Boards 1.8.8
   Arduino avr-gcc 7.3.0-atmel3.6.1-arduino7
   Program 11,590 bytes, static data 343 bytes
   HEX SHA-256 5fe70ab76277d17875284602d2d92637d3d5cca409321b5a81399e6ff17ac746

The source was rebuilt from a clean copy. The result matched the HEX for
both revisions byte for byte. Seven native regression suites reproduced
tests/results.txt. The installation script in the A2 folder differs from
the A1 script only in the two revision labels. See ../programming/Reference for the
later 2N7002 simulations. Tests are not physical deck measurements.
