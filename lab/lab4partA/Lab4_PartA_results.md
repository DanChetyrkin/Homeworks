# Lab 4 – Part A results (NUCLEO-G491RE, 170 MHz, JP8 at [2-3])

The scope numbers were read on the oscilloscope at the bench. The A3 handler numbers were measured on the board on 2026-12-24
with the DWT cycle counter over SWD, at 64 handlers per method (one full sine period). The main-loop counts come from
reading `loops` twice, 10 s apart, while the program kept running.
Fill in the **Scope** columns at the bench; the expected values are already written next to them.

## Pre-lab values used

| Exercise | Value |
|---|---|
| 1(a) one LSB | 3.3 V / 4096 = **0.806 mV** |
| 1(b) a step of 256 codes | 256 × 0.806 mV = **206 mV** |
| 1(c) HFSEL (AHB 170 MHz) | **10** (AHB above 160 MHz) |
| 2(a) TIM6 for 100 kS/s | **PSC = 0, ARR = 1699** |
| 2(b) cycles between two samples | **1700** (10 µs) |
| 2(c) 64 samples at 100 kS/s | **1562.5 Hz** |
| 2(d) DAC_CR (TEN + TSEL = TIM6 TRGO, both channels, EN = 0) | **0x001E001E** |
| 3(a) / (b) / (c) | software (0.1 is a double) / FPU / software |
| 3(d) 2550 cycles at 100 kS/s | updates are missed: about 66.7 kS/s, the sine is 1.5× slower, and almost nothing is left for the main loop |
| 4(a) / 4(b) | 2048 + 1024 = 3072 / CSR = 0x00000061 |

## A1 – the square and the staircase

| Item | Scope | Result |
|---|---|---|
| Square, XY mode | seen on the scope | a square with corners at (800, 800) and (3300, 3300), about 0.64 V to 2.66 V |
| Staircase, Y-T mode | seen on the scope | 17 levels (0, 256, …, 3840, then 4095), 100 µs each |
| One step, 256 codes | Scope: ______ mV | expected 206 mV, so one LSB ≈ 206 / 256 = 0.806 mV |
| Lowest level (code 0) | Scope: ______ mV | a few tens of mV above 0 V (the buffer, see below) |
| Highest level (code 4095) | Scope: ______ V | expected about 3.3 V × 4095/4096 ≈ 3.30 V, a little below because of the buffer |

**Brightness:** the corners are bright because the beam waits 250 µs at each one. The sides are faint because the
beam jumps between corners in a few µs.
**Order of dac_init():** MODE (the buffer) can change only while EN is 0. A write to MCR after EN changes HFSEL but
leaves MODE as it was, and no error shows it (Fact 1 of the booklet). So: write MCR, then set EN, then wait for DACxRDY.
**Lowest level:** the output buffer can't drive the pin all the way down to 0 V, so code 0 gives some tens of mV (booklet §1.2).

## A2 – the timer fixes each sample

| Item | Scope | Value |
|---|---|---|
| Circle, XY mode | seen on the scope | a circle (sine on X, cosine on Y) |
| Freq(1), Y-T | Scope: ______ Hz | expected **1562.5 Hz** |
| Busy pulses, period | 2 µs/div | about 4.8 div × 2 µs ≈ **10 µs** |
| Busy pulse width | 100 ns/div | about 2.9 div × 100 ns ≈ **0.29 µs ≈ 49 cycles** |
| CPU load | | 0.29 / 10 ≈ **2.9 %** |

**The trigger:** the DAC copies DHR to its output on the TIM6 TRGO edge, not when the handler writes DHR12RD. The handler
only has to write the next value before the next trigger, so the jitter of the interrupt latency never reaches the output.

## A3 – the price of a sine

Cycles: the cycle counter from BUSY_HIGH to BUSY_LOW, 64 handlers. Width = cycles / 170 MHz. Duty = cycles / 1700.
Method 3 is the exception: there the handler runs back-to-back, so its duty is width / its own period.

| Method | Cycles avg (min–max) | Width avg (min–max) | Duty | Freq(1) expected | Main loop passes/s | Scope width / duty / freq |
|---|---|---|---|---|---|---|
| 0 table | **78** (78–78) | 0.46 µs | 4.6 % | 1562.5 Hz | **15 830 000** | ______ / ______ / ______ |
| 1 float `sinf` | **308** (149–493) | 1.81 µs (0.88–2.90) | 18.1 % | 1562.5 Hz | **13 380 000** | ≈ 1.0 µs (one fast sample) / ______ / **1.567 kHz**, Pk-Pk 3.31 V |
| 2 float + `2048.0` | **780** (353–991) | 4.59 µs (2.08–5.83) | 45.9 % | 1562.5 Hz | **8 470 000** | ______ / ______ / ______ |
| 3 double `sin` | **3271** (480–3927) | 19.2 µs (2.8–23.1) | ≈ 99 % | **≈ 800 Hz** | **13 700** | busy stuck high / ≈ 99 % / **799 Hz**, Pk-Pk 3.31 V |
| 4 CORDIC | **92** (92–92) | 0.54 µs | 5.4 % | 1562.5 Hz | **15 660 000** | ______ / ______ / ______ |

Method 3, handler period measured: 3308 cycles on average → 170 MHz / 3308 ≈ 51.4 k handlers/s → 51.4 k / 64 ≈ **803 Hz**.
(Under the debugger the 100 kS/s methods measure 1669–1683 cycles per period instead of 1700. The roughly 17 missing
cycles are lost at each halt. The real period is fixed by TIM6 at exactly 1700 cycles.)

Scope readings for **method 1** and **method 3** (CH1 = PA4 sine, CH2 = PA10 busy, Y-T mode):
- Method 1, busy pulse at 2 µs/div: pulses 10 µs apart, about 1 µs wide; the yellow DAC step comes at the timer edge, just before busy goes high
- Method 1, wide view at 200 µs/div: Freq(1) = 1.567 kHz, Pk-Pk(1) = 3.31 V
- Method 3, wide view at 200 µs/div: Freq(1) = **799 Hz** against 803 Hz predicted; busy pin high with only short dips; the sine is visibly stepped and steeper near its zero crossings, where `sin()` in double is fastest and the phase advances more often

### Explain method 3
- The handler needs about 3270 cycles, but only 1700 cycles pass between two samples (Exercise 2(b)). While it runs,
  the next update event sets UIF again, and UIF is a single flag, so further updates are lost. The handler then tail-chains
  straight into itself: about 51 k handlers/s instead of 100 k.
- The phase advances only once per handler run, so the sine comes out at about 800 Hz instead of 1562.5 Hz.
  TIM6 still triggers the DAC at 100 kS/s, so the DAC repeats about every second sample and the waveform looks rougher.
- The busy pin is high about 99 % of the time. Only the exception exit/entry gaps are left, so the main loop gets
  **13 700 passes/s** against **15.8 M** with the table, about 1150× fewer. This is Exercise 3(d), only worse:
  3300 cycles instead of 2550.
- The width also varies a lot (480–3927 cycles): the software `sin()` routine for double takes a different path
  depending on the angle.

### Count the passes of the main loop (methods 0 and 3)
- Method 0: 40 834 438 → 203 445 265 in 10.27 s = **15.8 M passes/s**. The handler uses 4.6 % of the CPU,
  so a pass of the loop costs about 170 M × 0.954 / 15.8 M ≈ 10 cycles.
- Method 3: 37 281 → 179 252 in 10.36 s = **13 700 passes/s**. The handler takes almost all of the CPU.

### The software routines in `sample_float_one_double()` (method 2)
`return (uint32_t)(2048.0 + 2047.0f * sinf(angle));`. Disassembly:
```
bl  sinf            ; float, on the FPU
vmul.f32 ...        ; 2047.0f * sin, on the FPU
bl  __aeabi_f2d     ; float -> double         (software)
bl  __adddf3        ; = __aeabi_dadd, + 2048.0 (software)
bl  __aeabi_d2uiz   ; double -> uint32        (software)
```
`2048.0` without `f` is a double constant. C promotes the whole sum to double, and the Cortex-M4 FPU of the G491
does single precision only (FPv4-SP). So the three double operations become library calls. One missing character costs
780 − 308 ≈ **470 cycles** per sample, which raises the CPU load from 18 % to 46 % (Fact 2 of the booklet).

### Choose a method at 100 kS/s
**CORDIC (method 4).** It takes 92 cycles, always the same number (5.4 % load, no jitter), and computes the true sine of the
32-bit phase. The table is a little faster (78 cycles), but it has only 64 points, so it can make only one frequency cleanly.
Float `sinf` works but uses 18 % of the CPU and jitters. Double misses samples.
