# TEAC CX-650R transport controller

A plug-in replacement for the AN6251 controller at U608 in the TEAC CX-650R cassette deck. An ATmega32U4 running StockStop v1.3 drives a 74ACT244 buffer and reads the existing deck controls. A 2N7002 operates the original timer switch through socket pin 20.

> [!WARNING]
> **Use at your own risk.** This experimental hardware and firmware are provided as-is, without warranty. Installation or operation can damage the deck or erase recordings. With JP2 fitted, TIMER REC can overwrite a writable tape when power returns. Start with TIMER OFF, JP2 removed and a disposable cassette.

**Prototype status** · Firmware and circuit simulations passed. Physical cassette operation, record protection, audio and socket clearance still need verification on the deck. Compatibility with other decks has not been established.

**[Browse all six illustrated guides](guides/README.md)** · [Programming](guides/programming.md) · [Timer tests](guides/timer.md) · [Firmware source](firmware/TEAC6251_v13/)

To view every guide offline, extract the project ZIP and open `guides/index.html` in a browser.

<img src="https://github.com/user-attachments/assets/78e929ae-082b-4ad6-932e-c05775902212" width="385" alt="Rendered Rev A2 adapter with a 2N7002 and two resistors on the right edge beside pin 20">

## Choose your board

Both boards run the same **5 V, 16 MHz ATmega32U4-AU** firmware without a bootloader. Check the printed revision on the PCB. The Nano is the programmer.

| Hardware | Timer circuit | Programming files |
| --- | --- | --- |
| [Rev A1](hardware/Rev_A1/) · [Schematic](guides/a1-schematic.md) | Add the 2N7002 and two resistors for timer use. See the [solder map](guides/a1-retrofit.md). | [Rev_A1](programming/Rev_A1/) |
| [Rev A2](hardware/Rev_A2/) · [Schematic](guides/a2-schematic.md) | Q1, R19 and R20 are integrated. Check their positions in the [assembly guide](guides/a2-assembly.md). | [Rev_A2](programming/Rev_A2/) |

For either revision, U2 lead 32 drives the gate through 1 kΩ. A 10 kΩ pull-down holds the gate low at reset. The 2N7002 source is grounded and the drain connects to J1 pin 20. **Never wire PC7 directly to pin 20.**

## Install StockStop v1.3

1. Download and extract the project, or clone the repository. Read the [wiring and upload instructions](programming/START_HERE.txt). Use the folder matching your PCB.
2. Set TIMER to OFF. Unplug the deck, remove the adapter, and remove both shunts. JP1 shorts the ISP clock when fitted. Keep ISP disconnected whenever the adapter is installed in the deck.
3. Load ArduinoISP onto a classic 5 V Nano by itself. Wire J2 with power disconnected. Use Nano USB as the only programming supply.
4. Open PowerShell in the appropriate programming folder. Replace COM5 with the Nano port and check the target first.

   ```powershell
   .\Nano-AIO.ps1 -Port COM5 -CheckOnly
   ```

5. If the result says **Already verified**, skip flashing. Only after **CHECK OK** and a matching ATmega32U4 signature of `1E-95-87`, run the command below. Typing `ERASE` clears the target application, bootloader and EEPROM. Keep power connected until **PASS**.

   ```powershell
   .\Nano-AIO.ps1 -Port COM5
   ```

6. Disconnect USB, then remove all six programming wires. With power off, fit JP1 RUN. Keep JP2 REC open for initial tests. Use a disposable cassette. Confirm pin 14 stays high with JP2 removed.

## Operating checks

For manual recording, hold REC and one PLAY key together for about half a second. Either key can go first. Release REC first, keeping PLAY held another 0.2 seconds. The physical REC jumper must be fitted for the deck to record.

| Timer setting on a clean power-up | Selected tape side | Expected command with JP1 and JP2 fitted |
| --- | --- | --- |
| OFF | Either | Stop |
| PLAY | Either | Play in the selected direction |
| REC | Writable | Record in the selected direction |
| REC | Protected | Playback only |

**Protect valuable tapes.** A covered tab hole can enable recording. A stuck REC key or faulty permission switch can defeat the intended behavior. TIMER REC can overwrite a writable tape when power returns. Set TIMER to OFF after use.

## Board files

The [Rev A2 assembly guide](guides/a2-assembly.md) covers the 27 × 36 mm four-layer board, 24-pin plug and first-article tests. The [assembly drawing](hardware/Rev_A2/CX650R_A2_Assembly.png) identifies pin 20 and the new parts. Open the editable [KiCad 10 project](hardware/Rev_A2/KiCad/) for layout changes.

Use matching Gerbers, BOM and CPL from [01_Order_38](hardware/Rev_A2/01_Order_38/) for top-side assembly including the three headers. The [35-part option](hardware/Rev_A2/02_SMD_only_35/) uses the same Gerbers and omits the headers. Fit the underside plug strips separately. Check the factory placement preview before ordering. Never mix the A1 and A2 order files.

## Build and verify

[The sketch](firmware/TEAC6251_v13/TEAC6251_v13.ino) includes [controller.h](firmware/TEAC6251_v13/controller.h) and [timer.h](firmware/TEAC6251_v13/timer.h). Keep all three together. The v1.3 build uses 11,590 bytes of flash and 343 bytes of static RAM.

Run the offline checks from the repository root on Linux with Bash, Python 3 and a C++17 compiler. No hardware is connected or written by these checks.

```bash
bash tools/verify.sh
```

For a byte-for-byte rebuild, set `ARDUINO_AVR` to the Arduino AVR Boards 1.8.8 core directory and put Arduino avr-gcc 7.3.0-atmel3.6.1-arduino7 on PATH. Run `bash tools/verify.sh --rebuild`. See [build notes](firmware/tests/README.txt).

- [Circuit study](simulation/README.txt) covers 192 parameter variations and 13 additional ngspice runs with two datasheet-fitted models.
- [Firmware replay](simulation/firmware/README.txt) covers 825 simulated starts, including 204 protected TIMER REC requests with zero REC outputs.
- [Summary](simulation/summary.txt) and [PCB checks](hardware/Rev_A2/Verification/) give the recorded results. The default verification command checks saved simulation data. Follow the circuit study to rerun the full simulation.

## Project scope and credits

This is an independent repair project. TEAC and AN6251 identify the original equipment. The factory manual, third-party datasheets, compiler packages and personal chip readbacks are excluded. See [third-party notices](NOTICES.md).
