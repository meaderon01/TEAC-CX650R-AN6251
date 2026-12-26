# Timer PLAY and REC · Simulation and bench checks

[All guides](README.md) · [Project home](../README.md) · [Download PDF](../simulation/CX650R_Timer_Test.pdf?raw=true)

> [!WARNING]
> **Use at your own risk.** This prototype is provided as-is, without warranty. These are simulation results. Check both tape directions and record protection on the actual deck with JP2 removed before enabling recording. With JP2 fitted, TIMER REC can overwrite a writable tape when power returns.

The results cover Rev A2 and the equivalent [Rev A1 retrofit](a1-retrofit.md). Both the [programming reference](../programming/Reference/CX650R_Timer_Test.pdf?raw=true) and the [simulation folder](../simulation/) contain the same report. See the [simulation notes](../simulation/README.txt) for the test setup.

## 1 · Read the simulated PLAY and REC results

[Open full-size PNG](images/timer-1.png) · [Direct PNG](images/timer-1.png?raw=true)

[![Expected timer commands, protected-side behavior and the simulated PC7 and transport signals.](images/timer-1.png)](images/timer-1.png)

## 2 · Compare bench readings with the model

[Open full-size PNG](images/timer-2.png) · [Direct PNG](images/timer-2.png?raw=true)

[![TM2 discharge and recovery curves, predicted pin voltages, timing values and checks with JP2 open.](images/timer-2.png)](images/timer-2.png)

[Back to all guides](README.md)
