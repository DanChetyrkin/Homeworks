# Lab 3 – Part A (direct register access)

Each file is a full `main.c`. Copy the file of the task over `Core/Src/main.c`, then build and flash.
`Core/Src/main.c` now holds Task A1.

| File | Task |
|---|---|
| `lab3partAtask1.c` | A1 – blink LD2 by polling UIF |
| `lab3partAtask2.c` | A2 – PA5 + PA1 in toggle mode, 90° |
| `lab3partAtask3.c` | A3 – PWM on PA5, button B1 sets the duty cycle |

Part B is in the project `..\lab3partB`.

## Switches
- A1: `A1_STAGE` 1 = 1 Hz (PSC 8499), 2 = 4 Hz (PSC 2124).
- A3: `A3_SLOW_PWM` 0 = 1 kHz PWM (PSC 169), 1 = 5 Hz PWM (PSC 33999).

## Values used (pre-lab)
- 1(a) PSC 16 bits, ARR 32 bits. 1(b) update frequency 2 Hz (1 Hz blink), 8 Hz (4 Hz blink). 1(c) PSC = 8499.
- 2(a) counter periods 1 kHz, each output 500 Hz. 2(b) CCR2 = 600.
- 3(a) PWM 1 kHz. 3(b) CCR = 250. CCR for 10/25/50/75/100 % = 100/250/500/750/1000.
