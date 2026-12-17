# Lab 4 – Part A (direct register access)

Each file is a full `main.c`. Copy the file of the task over `Core/Src/main.c`, then build and flash.
`Core/Src/main.c` now holds Task A1. Jumper JP8 must be at [2-3] for the whole lab.

| File | Task | Probes |
|---|---|---|
| `lab4partAtask1.c` | A1 – square (XY) / staircase (Y-T) | CH1 = PA4 (A2), CH2 = PA5 (D13) |
| `lab4partAtask2.c` | A2 – TIM6 triggers the DAC: circle | the same; then CH2 = PA10 (D2, busy) |
| `lab4partAtask3.c` | A3 – the price of a sine | CH1 = PA4 (A2), CH2 = PA10 (D2, busy) |

## Switches
- A1: `SHOW_STAIRCASE` 0 = square, 1 = staircase.
- A3: `SAMPLE_METHOD` 0 table, 1 float, 2 float with `2048.0`, 3 double, 4 CORDIC.

## Values used (pre-lab)
- 1(a) LSB = 3.3 V / 4096 = 0.806 mV. 1(b) 256 codes = 206 mV. 1(c) HFSEL = 10 (AHB above 160 MHz).
- 2(a) PSC = 0, ARR = 1699. 2(b) 1700 cycles. 2(c) 100000 / 64 = 1562.5 Hz. 2(d) CR = 0x001E001E.
- 3(a) software (0.1 is a double). 3(b) FPU. 3(c) software.
- 3(d) 2550 > 1700 cycles: a new sample comes only every 2550 cycles (66.7 kS/s, the waveform is 1.5 times
  slower), and almost nothing is left for the main loop.
- 4(a) 2048 + 1024 = 3072. 4(b) CSR = 0x00000061.
