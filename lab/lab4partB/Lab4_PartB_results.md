# Lab 4 – Part B results (NUCLEO-G491RE, 170 MHz, JP8 at [2-3])

The handler numbers were measured on the board on 2026-12-24 with the DWT cycle counter over SWD (64 handlers).
The B1 frequencies and turn time were taken from the board's registers rather than the scope: TIM6 PSC = 0 and ARR = 1699; the clock is the PLL from HSI16 (/4 ×85 /2 = 170 MHz). Because of that, the true values can differ by the HSI tolerance, about ±1 %.

## B1 – a turning 3:2 Lissajous figure

### Pre-lab (Exercise 5)
- Tuning word W = f × 2^32 / 100 000:
  - 600 Hz → **WORD_X = 25 769 804**
  - 400.1 Hz → **WORD_Y = 17 184 164**
- Turn time: 1 / |2 × 600 − 3 × 400.1| = 1 / 0.3 Hz = **3.33 s**

### Measurements

| Item | Expected | Measured |
|---|---|---|
| Figure, XY mode | 3:2 figure: touches the left/right edges 3 times and the top/bottom edges 2 times, and slowly changes shape | seen on the scope (XY, 1 V/div, about 3.3 V on each axis) |
| Time to the same shape | 3.33 s (10 turns ≈ 33 s) | **≈ 3.33 s** (from the board: 1 / 0.29998 Hz = 3.334 s; 10 turns ≈ 33 s) |
| Freq(1), PA4 | 600 Hz | **600.000 Hz** (from the board: TIM6 PSC = 0, ARR = 1699 → 100 kS/s; W·100 000/2^32) |
| Freq(2), PA5 | 400.1 Hz | **400.100 Hz** (same method) |
| Busy pulse width (HAL handler) | **1040 cycles = 6.1 µs** (min 1031, max 1041), measured | **6.1 µs** (1040 cycles, DWT over SWD) |
| Busy duty | 1040 / 1700 ≈ **61 %** | **≈ 61 %** |
| CORDIC->CSR (paused, WATCH) | **0x00000061**, read on the board, the same as Exercise 4(b) | |

### Measure the HAL: compare with method 4 of A3
- A3 method 4 (CORDIC through registers, 1 sine): **92 cycles ≈ 0.54 µs**.
- B1 (CORDIC through the HAL, 2 sines): **1040 cycles ≈ 6.1 µs**, about **11× more**.
- Why:
  - `TIM6_DAC_IRQHandler` calls `HAL_TIM_IRQHandler()`, which checks every flag of the timer (CC1–4, update, break, trigger…) before it calls the callback through a pointer.
  - It then calls `HAL_DAC_IRQHandler()`, which checks the underrun flags.
  - `HAL_CORDIC_CalculateZO()` checks its arguments, locks the handle and changes the state, then loops over the 2 arguments.
  - `HAL_DACEx_DualSetValue()` is one more function call.
  - The Debug build has no optimization (-O0), so every one of these layers is slow.
  - It computes 2 sines instead of 1, but that is only a small part of the difference.
- The time is constant, with no jitter, because none of the steps depend on the angle.

### Read the HAL source: `HAL_CORDIC_Configure()`
- (a) It writes one register, **CORDIC->CSR**, with `MODIFY_REG()`. The fields are **FUNC, PRECISION, SCALE, NARGS, NRES, ARGSIZE, RESSIZE**.
  `MODIFY_REG(REG, CLEARMASK, SETMASK)` = `WRITE_REG(REG, (READ_REG(REG) & ~CLEARMASK) | SETMASK)` (stm32g4xx.h line 186).
- (b) CSR read on the board = **0x00000061**:
  - FUNC = 1 (sine)
  - PRECISION = 6
  - SCALE = 0
  - NARGS = 0 (one argument)
  - NRES = 0 (one result)
  - ARGSIZE = 0 and RESSIZE = 0 (32-bit)

  This is the same as Exercise 4(b).
- (c) It clears first because OR alone can only set bits. A field that held another value, for example PRECISION = 5 = 0101,
  ORed with 6 = 0110 would give 0111 = 7, which is wrong. Clearing the field with `& ~CLEARMASK` first makes the field exactly the new value,
  and the other bits of CSR stay as they were (read-modify-write, Figure 12 of the booklet).

### Explain the phase
The phase accumulator is a uint32_t, where 2^32 is one full turn. The CORDIC takes its angle in q1.31, where −1 … +1 means −π … +π.
Read as an int32_t, the same 32 bits are exactly that angle:
- 0 → 0
- 2^31 → −π (wraps to +π)
- 2^32 wraps to 0

So the phase goes into WDATA as it is, with no multiply and no float.

## B2 – draw your names ("RON DAN")

`NAME` = `"RON DAN"` in `tasks/lab4partBtask2.c` and `tasks/lab4partBtask3.c` (at most 6 letters each).

### Measurements (on the board, 2026-12-24)

| Item | Value | Source |
|---|---|---|
| Names in XY mode (vectors off) | readable; faint jump line N→D visible | scope |
| Points P (first line after a reset) | **549** | serial COM7: `points: 549` |
| Frames per second | **182** | serial: `frames/s: 182` every second |
| fs / P | 100 000 / 549 = **182.1** → matches | |
| Exercise 6(a) (360 points) | 277.8 frames/s; more points → fewer frames: 277.8 × 360/549 = 182.1 | |
| Busy pulse (handler) | **511 cycles = 3.0 µs** (min 511, max 515) | DWT over SWD |
| CPU load | 511 / 1700 = **30 %** | |
| Left for the main loop | **70 %** of each frame: 549 × (1700 − 511) = 652 761 of 933 300 cycles | |
| Exercise 6(b) (360 points, 540 cycles) | 612 000 − 194 400 = 417 600 cycles left (68 %): the same fraction | |

### Explain the faint lines
With vectors off, the scope shows only its own samples (no lines drawn between them). Faint lines remain between the strokes and the letters,
where the display list jumps from the end of one stroke to the start of the next. The DAC output is analog:
it slews through every voltage between the two points in a few µs, and the scope (250 MSa/s) samples the beam on the way.
Each point is shown for 10 µs, so its dot is bright. A jump lasts only a short time, so its line is faint.

### Explain the critical section
`frames` is incremented in the interrupt and read-then-cleared in the main loop: `n = frames; frames = 0;` is two
memory accesses, a load and a store. If the TIM6 interrupt comes between them and counts a frame, the store of 0 erases it, and that frame is lost.
With the interrupts off (`__disable_irq()` … `__enable_irq()`), the read and the clear happen as one step. The interrupt is only delayed
by a few cycles, so no sample is missed (the DAC is still triggered by TIM6).

## B3 – make your names turn

ANGLE_STEP = 0.01 rad a picture, so one turn = 2π / 0.01 = **628.3 pictures**. The numbers are from the serial port (COM7), read on the board on 2026-12-24.

| Variant | frames/s | pictures/s | Time of one turn | Picture |
|---|---|---|---|---|
| float (USE_DOUBLE 0) | **182** | **182** | 628.3 / 182 = **3.45 s** | clean, turns smoothly about the centre |
| double (USE_DOUBLE 1) | **182** (180–183) | **61** | 628.3 / 61 = **10.3 s** | clean, but turns 3× slower |
| torn (DRAW_INTO_FRONT 1, float) | **182** | **≈ 1028** | 628.3 / 1028 = **0.61 s** | torn: see below |

Photo of the turning names (float): ______

### Float against double (Exercise 6(c))
- **Float:** one rotation of 549 points fits easily into the time the main loop has in one frame (about 650 k cycles, 70 % of 933 k).
  Pre-lab: 72 000 cycles for 360 points, so about 110 k for 549. A new picture is ready at every frame, so pictures/s = frames/s = 182.
- **Double:** `cos`, `sin` and the multiplications run in software. One picture takes about 2 M cycles: the main loop gets about 119 M cycles/s and makes 61 pictures/s.
  That is about 3 frames for each picture, so the names turn 3× slower. Pre-lab: 864 000 cycles for 360 points is more than 2 frames, so it agrees.
- **frames/s is the same (182) in both.** The TIM6 interrupt plays the frames at a fixed rate, 100 kS/s ÷ 549 points.
  The main loop only decides how often the picture *changes*, never how fast it is *played*. Double makes the turn slower, not the display.

### The torn picture (DRAW_INTO_FRONT 1)
The main loop writes the new angle into the very list that the interrupt is playing, with no waiting and no swap. It does this about 5.6 times a frame (1028 / 182).
In one frame, the part of the list already rewritten shows the new angle and the rest shows the old one. The letters break into pieces at
different angles, jump and flicker, and the text turns very fast (0.61 s a turn). Double buffering prevents this: the interrupt plays a complete
list while the other one is being drawn, and the lists swap only at the end of a frame.

### Shared variables
- `front` and `picture_ready` are written by one side (the interrupt or the main loop) and read by the other. `volatile` makes the compiler
  read them from memory at every access. Without it, the main loop could keep `picture_ready` in a register and wait forever, or
  never see the swap.
- Only the callback changes `front`, and only at the **end of a frame**. That way the list never changes in the middle of a frame (no tearing), and
  there is a single writer, so there is no race on `front`. The main loop hands the back list over with `picture_ready = 1` (after
  `__DMB()`, so that the list is in memory before the flag), and only the callback clears it.

### A new text from the Serial Monitor (tested on the board)

| Sent (line ending None) | base_count after 1 s |
|---|---|
| (reset) `RON DAN` | 549 |
| `HELLO LAB FOUR` | 515 |
| `HI` (shorter) | 175 |
| `RON DAN` | 549 |

### Explain reception
- **Who uses `typed` and when:** the reception callback writes `typed` only when `typed_length == 0`, which means `typed` is free.
  It then sets `typed_length = size`, after `__DMB()`. From then on the main loop owns `typed`: it renders it with `font_render()` and sets
  `typed_length = 0` to give it back.
- **A text that arrives while the main loop renders the previous one:** `typed_length` is still nonzero, so the callback
  **ignores** the new text (it is lost) and restarts reception. Nothing is half-overwritten.
- **After an error** (for example an overrun), the HAL stops reception and calls `HAL_UART_ErrorCallback()`. That callback calls
  `HAL_UARTEx_ReceiveToIdle_IT()` again, so reception restarts. The RX event callback also restarts it after every text.
- LPUART1 has priority 1, below TIM6 at 0, so receiving characters never delays a sample.
