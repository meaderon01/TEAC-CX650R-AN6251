# Rev A2 · Assembly and ordering

[All guides](README.md) · [Project home](../README.md) · [Download PDF](../programming/Reference/CX650R_A2_Guide.pdf?raw=true)

> [!WARNING]
> **Use at your own risk.** This prototype is provided as-is, without warranty. Check the first board before ordering more. Keep JP2 open until record protection passes with a disposable tape. With JP2 fitted, TIMER REC can overwrite a writable tape when power returns.

The Rev A2 board includes the timer circuit. See the [schematic](a2-schematic.md), [assembly drawing](../hardware/Rev_A2/CX650R_A2_Assembly.png) and [ordering files](../hardware/Rev_A2/).

## 1 · Check component placement

[Open full-size PNG](images/a2-assembly-1.png) · [Direct PNG](images/a2-assembly-1.png?raw=true)

[![Top view of Rev A2 showing Q1, R19 and R20 beside socket pin 20.](images/a2-assembly-1.png)](images/a2-assembly-1.png)

## 2 · Trace the timer circuit

[Open full-size PNG](images/a2-assembly-2.png) · [Direct PNG](images/a2-assembly-2.png?raw=true)

[![Enlarged copper layout with separate colors for PC7, the gate, ground and the drain.](images/a2-assembly-2.png)](images/a2-assembly-2.png)

## 3 · Order the board and check socket fit

**For socket fit, print page 3 of the [original PDF](../programming/Reference/CX650R_A2_Guide.pdf?raw=true) at 100% and measure the 50 mm bar.** The on-screen image changes size with the browser window.

Choose the [38-part order](../hardware/Rev_A2/01_Order_38/) or use the same Gerbers with [both 35-part CSVs](../hardware/Rev_A2/02_SMD_only_35/) to fit the headers yourself.

[Open full-size PNG](images/a2-assembly-3.png) · [Direct PNG](images/a2-assembly-3.png?raw=true)

[![Four-layer stack, assembly settings, component rotation and a printable socket template with a 50 mm scale.](images/a2-assembly-3.png)](images/a2-assembly-3.png)

## 4 · Program and test one board

The printed guide refers to `03_Programming/INSTALL.txt` in the standalone kit. In this repository, use the [programming guide](programming.md), [copyable commands](../programming/START_HERE.txt) and [Rev A2 installer](../programming/Rev_A2/).

[Open full-size PNG](images/a2-assembly-4.png) · [Direct PNG](images/a2-assembly-4.png?raw=true)

[![First-board inspection, Nano wiring, timer pulses and checks for record protection with JP2 removed.](images/a2-assembly-4.png)](images/a2-assembly-4.png)

[Back to all guides](README.md)
