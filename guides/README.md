# CX-650R illustrated guides

[Project home](../README.md) · [Firmware](../firmware/TEAC6251_v13/) · [Programming files](../programming/)

> [!WARNING]
> **Use at your own risk.** This prototype is provided as-is, without warranty. The deck and recording safeguards still need physical testing. With JP2 fitted, TIMER REC can erase a writable tape when power returns. Start with TIMER OFF, JP2 removed and a disposable cassette.

Select a cover to read every page here on GitHub. Each guide includes full-size images and a link to the original PDF.

**If images fail to load**, select the guide title and use the direct PNG link above each page. For offline viewing, extract the project ZIP and open `guides/index.html` in a browser. Keep the folders together.

## Assembly

| [Rev A1 · Timer retrofit](a1-retrofit.md) | [Rev A2 · Assembly and ordering](a2-assembly.md) |
| :---: | :---: |
| [![Rev A1 solder map showing the three attachment points](images/a1-retrofit-thumb.png)](a1-retrofit.md) | [![Rev A2 component placement with the timer parts highlighted](images/a2-assembly-thumb.png)](a2-assembly.md) |
| 2 pages · Add the 2N7002 and resistors | 4 pages · Check placement, socket fit and the first board |

## Programming and testing

| [StockStop v1.3 · Nano programming](programming.md) | [Timer PLAY and REC · Simulation and bench checks](timer.md) |
| :---: | :---: |
| [![Nano wiring and adapter programming checklist](images/programming-thumb.png)](programming.md) | [![Timer test results and simulated control signals](images/timer-thumb.png)](timer.md) |
| 2 pages · Wire J2, flash and check record protection | 2 pages · Compare timing and check the deck |

## Schematics

| [Rev A1 · Original circuit](a1-schematic.md) | [Rev A2 · Integrated timer circuit](a2-schematic.md) |
| :---: | :---: |
| [![Rev A1 schematic before adding the timer](images/a1-schematic-thumb.png)](a1-schematic.md) | [![Rev A2 schematic with the timer driver at lower right](images/a2-schematic-thumb.png)](a2-schematic.md) |
| 1 sheet · Pin 20 unused before retrofit | 1 sheet · Q1, R19 and R20 drive pin 20 |
