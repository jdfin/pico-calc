# HP-25 behavior reference

Notes on the HP-25 Owner's Handbook (00025-90001 Rev. H, Oct 1977), in our own
words, for writing and testing the emulator.

Source: `HP-25 Owner's Handbook.pdf` in the Windows project folder,
`/mnt/c/Users/johnf/OneDrive/Projects/2026-09-09 Calculator/`. It is a scan with
an OCR text layer; OCR loses key symbols and most displayed values, so view page
images for those. **PDF page = printed page + 4.**

"p.N" below means the printed page. Text marked **(inference)** or **(unstated)**
is not from the handbook.

## 1. Keyboard

`code` is the keycode shown in program memory: row, position in row. Digits are
coded 00-09 instead. Matches `Keyboard::Key` in libraries/calculator.

| Key | code | f (gold, above key) | g (blue, key face) |
|---|---|---|---|
| SST | 11 | FIX n | |
| BST | 12 | SCI n | |
| GTO | 13 | ENG n | |
| f | 14 | | |
| g | 15 | | |
| x<>y | 21 | x̄ (mean) | % |
| R↓ | 22 | s (std dev) | 1/x |
| STO | 23 | | |
| RCL | 24 | | |
| Σ+ | 25 | Σ− | |
| ENTER↑ (double width) | 31 | PREFIX (cancel prefix) | |
| CHS | 32 | clear PRGM | DEG |
| EEX | 33 | clear REG | RAD |
| CLx | 34 | clear STK | GRD |
| − | 41 | x<y | x<0 |
| 7 | 07 | ln | e^x |
| 8 | 08 | log | 10^x |
| 9 | 09 | →R | →P |
| + | 51 | x≥y | x≥0 |
| 4 | 04 | sin | sin⁻¹ |
| 5 | 05 | cos | cos⁻¹ |
| 6 | 06 | tan | tan⁻¹ |
| × | 61 | x≠y | x≠0 |
| 1 | 01 | INT | FRAC |
| 2 | 02 | √x | x² |
| 3 | 03 | y^x | ABS |
| ÷ | 71 | x=y | x=0 |
| 0 | 00 | →H.MS | →H |
| . | 73 | LAST X | π |
| R/S | 74 | PAUSE | NOP |

Two slide switches: OFF/ON, and PRGM/RUN.

## 2. State

- Stack X, Y, Z, T. X is what is displayed.
- LAST X.
- Storage registers R0-R7.
- Program memory: steps 01-49. Step 00 is a fixed automatic stop.
- Display mode (FIX/SCI/ENG and digit count), angle mode (DEG/RAD/GRD).
- Numbers: 10-digit decimal mantissa, exponent ±99. All arithmetic keeps the
  full 10 digits; display modes only change what is shown. π = 3.141592654.

**Power-on:** stack, registers 0; FIX 2; DEG; program memory all `GTO 00`
(13 00). There is no continuous memory: off clears everything.

**Our approach (not from the handbook):** compute in doubles, then round every
result to 10 significant digits. BCD isn't needed. With that:
- x=y compares exactly; no tolerance.
- Add and subtract also round to the last decimal place the operands had, or
  1.000000001 − 1 gives 1.000000083e-9 instead of 1e-9.
- In DEG and GRD, reduce the angle before converting to radians (sin 180° = 0).
- Format the display from the 10-digit decimal digits, not the raw double
  (1.005 in FIX 2 is 1.01).
- Use π = 3.141592654.
- The last digit may still differ from decimal arithmetic near exact ties.

## 3. Stack (p.35-47, 111)

- ENTER: T←Z←Y←X (old T lost), X unchanged, lift disabled.
- Two-number op: result to X; Z→Y, T→Z, **T keeps its value** (constant
  arithmetic).
- One-number op: replaces X only.
- R↓: rotates X←Y←Z←T←X. x<>y swaps X and Y only.
- CLx: X=0 only. f STK: X,Y,Z,T=0.
- π, RCL, LAST X and keyed numbers push when lift is enabled.

### Stack lift (Appendix C)
- **Enabled after:** + − × ÷, e^x ln log 10^x, sin cos tan and inverses, INT
  FRAC √x x² π y^x, →H.MS →H ABS 1/x %, x̄ s, x<>y R↓, FIX SCI ENG, STO n,
  RCL n, STO +−×÷ n, →R →P.
- **Neutral** (no effect on lift): digits, ".", CHS, EEX, f, g, STO.
- **Disabled after** (next number overwrites X): CLx, ENTER, Σ+, Σ−.
- **(unstated)** DEG/RAD/GRD, clears, conditionals, NOP, PAUSE, GTO, R/S.

### LAST X (p.49, 111)
Set to the old x by: + − × ÷, →H.MS →H ABS, FRAC INT ln log sin sin⁻¹, cos cos⁻¹
tan tan⁻¹ √x x², 1/x y^x e^x 10^x →R →P.

**Contradiction:** p.67 says Σ+ leaves x in LAST X, but the Appendix C list omits
Σ+/Σ−. **(unstated)** % , x̄, s are also absent from the list.

## 4. Digit entry (p.14-15, 31-32)

- While keying, the display shows the digits as typed, with a decimal point
  ("3."). Terminating the number (ENTER, a function) reformats it ("3.00").
- CHS during entry changes the mantissa sign; after EEX, the exponent sign.
  On a finished number it negates X.
- EEX: "15.6 EEX 12" = 15.6e12. EEX first means mantissa 1. Display while
  entering: mantissa, then exponent field "00", "-00", "12".
- EEX does nothing if the mantissa has more than 8 digits left of the point, or
  its first significant digit is beyond the 8th display position.
- CLx during entry erases the whole number.

## 5. Display (p.25-33)

Negative numbers show "-"; positive show no sign. Full width is sign, mantissa,
exponent sign, 2 exponent digits.

- **FIX n** (0-9): left-justified, rounded, trailing zeros; FIX 0 keeps the point
  ("123."). If integer digits leave no room, fewer decimals: `2914044000.`
- **SCI n** (0-9): one digit, point, n digits, exponent. At most 7 decimals
  visible; SCI 8 and 9 round at that hidden digit, so the visible 7th digit is
  not re-rounded: 1.000000094 is SCI 7 `1.0000001 00`, SCI 8 `1.0000000 00`.
- **ENG n**: 3 significant digits plus n more; exponent a multiple of 3; point
  moves (1 to 3 integer digits). ENG 5, 6, 7 look the same (8 digits).
- **Auto switch:** FIX shows SCI 7 when the value is too large (≥1e10) or too
  small to be seen. Back to FIX on the next number or CLx. SCI/ENG never
  auto-switch. **(unstated)** exact small-number threshold, e.g. 0.005 in FIX 2.
- **Overflow:** beyond 9.999999999e99 shows `9.9999999 99` (with sign).
  **Underflow** (<1e-99): becomes 0, programs continue.
- **Register overflow:** shows `OF`; CLx clears it.
- **Error:** shows `Error`; cleared by CLx or by keying a number.
- While a program runs the display is deliberately illegible (flickering).
- Low battery (p.105): in RUN mode every decimal point except the true one
  lights; at least 1 minute of operation left.

## 6. Functions

- **%** (g): x = y·x/100; **Y is kept** (no drop).
- **INT / FRAC**: truncate; 123.456 → 123.00 / 0.46.
- **y^x**: y in Y, x in X; error if y ≤ 0.
- **→P**: from X=x, Y=y gives X=r, Y=θ. **→R**: from X=r, Y=θ gives X=x, Y=y.
- **→H.MS / →H**: H.MMSSss. 12.56 → 12.3336. Accurate to 1e-5 h.
- Angle modes affect trig, →P, →R. 360° = 2π = 400 grad.
- **STO n / RCL n**, n = 0-7. STO copies X. **STO op n**: Rn = Rn op x; stack
  unchanged.

### Statistics (p.66-71)
Σ+: R3 += 1 (n), R4 += y, R5 += x·y, R6 += x², R7 += x. X then shows n (no
lift); Y keeps y; next number overwrites X. Σ− subtracts the same.
- x̄ = R7/R3.
- s = sqrt((R6 − R7²/R3)/(R3 − 1)) (sample).

### Errors (Appendix B)
÷ x=0; y^x y≤0; √x x<0; 1/x x=0; log, ln x≤0; sin⁻¹, cos⁻¹ |x|>1;
STO ÷ x=0; x̄ n≤0; s n≤1.

## 7. Prefixes

f, g, STO, RCL, GTO wait for more keys. f PREFIX cancels any of them (p.50).
FIX/SCI/ENG take one digit. GTO takes exactly two digits; if the first is >4 or
either key is not a digit, the GTO is dropped and the invalid key acts normally
(p.82, 88).

## 8. Programming (p.73-99)

### PRGM mode
- Keys are recorded, not executed. Only SST, BST and f PRGM act.
- Display is step number and keycode(s): `00`, `01    15 02`, `07 23 51 01`.
- A whole operation is one step: prefix, operator and digit merge
  (`14 11 09` FIX 9; `13 06` GTO 06; `23 51 01` STO+1; `14 73` LAST X).
  Each digit and "." of a number is its own step.
- Recording writes the step after the one displayed, over what was there.
- SST/BST move forward/back; BST at 00 does nothing.
- f PRGM: fill with 13 00 and go to step 00.

### RUN mode
- f PRGM: go to step 00 only (program kept). GTO nn: set the program position.
- R/S: run from the current position; pressing **any key** stops a running
  program.
- SST: while held, shows step and keycode of the current step; on release,
  executes it and advances.
- BST: while held, steps back and shows that step; on release shows X again
  (nothing executes). R/S then resumes from there.

### Running
- Sequential from the current position. Executing step 00 stops. After step 49
  comes 00.
- R/S instruction stops **after** itself; R/S key continues.
- PAUSE shows X for about 1 s, then continues.
- Conditionals: test true → execute the next step; false → skip it. Tests use
  the full 10-digit values. Forms: x<y, x≥y, x≠y, x=y, x<0, x≥0, x≠0, x=0.
- Error, overflow (all 9s) and OF stop the program; switching to PRGM shows the
  offending step.
- Resuming does **not** end digit entry: program digits append to a number just
  keyed unless ENTER intervenes (p.90, 94).

## 9. Test cases from the handbook

Display is FIX 2 unless said. `E` = ENTER. Operands precede the operator.

### Entry and arithmetic (p.14-23)
- 148.84 f√ → 12.20; g x² → 148.84
- 3 E 6 f y^x → 729.00
- y^x: 16,4 → 65536.00; 81,2 → 6561.00; 225,.5 → 15.00; 2,16 → 65536.00;
  16,.25 → 2.00
- 2 E 3 + 10 ÷ → 0.50; 16 E 4 − 3 × → 36.00; 14 E 7 + 3 + 2 − 4 ÷ → 5.50
- 9 E 8 × 7 E 2 × + 4 E 5 × ÷ → 72.00, 14.00, 86.00, 20.00, 4.30
- (2×3)+(4×5)=26.00; (14+12)(18−12)/(9−7)=78.00; √(16.38×5)/.05=181.00;
  4×(17−12)÷(10−5)=4.00; √((2+3)(4+5))+√((6+7)(8+9))=21.57
- π d²: 3200 → 32169908.78; 2310 → 16763852.56; 1950 → 11945906.07;
  3220 → 32573289.27
  (3200 gives .78 only with the 10-digit π: 10240000 × 3.141592654 =
  32169908.77696. Full double-precision π rounds to .77.)

### Stack (p.45-47)
- 3 E 4 ÷ 5 E 2 ÷ − 4 E 3 × + 3 E .213 × ÷ 5 × → 0.75, 2.50, −1.75, 12.00,
  10.25, 0.64, 16.04, 80.20
- 1.15 E E E 1000 × × × × × × → 1150.00, 1322.50, 1520.88, 1749.01, 2011.36,
  2313.06

### Display (p.26-32)
- 123.4567 E → 123.46; FIX 4 123.4567; FIX 7 123.4567000; FIX 0 123.
- 123.4567: SCI 2 `1.23 02`; SCI 4 `1.2346 02`; SCI 7 `1.2345670 02`
- 0.000012345: ENG 0 `12.3 -06`; ENG 2 `12.345 -06`; ENG 4 `12.34500 -06`;
  ENG 5/6/7 `12.345000 -06`
- then ENG 0, 10 × `123. -06`, 10 × `1.23 -03`
- FIX 2: .05 E 3 f y^x → `1.2500000-04`
- 1582000 E 1842 × → `2914044000.`; 10 × → `2.9140440 10`
- 15.6 EEX 12 E → `1.5600000 13`; 25 × → `3.9000000 14`
- EEX 6 E → 1000000.00; 52 ÷ → 19230.77; SCI 6 → `1.923077 04`
- 6.625 EEX CHS 27 E → `6.6250000 -27`; 50 × → `3.3125000 -25`
- EEX 49 E EEX 50 × → `1.0000000 99`; 100 × → `9.9999999 99`
- 1 E 0 ÷ → Error; CLx → 0.00

### LAST X, number alteration (p.49-53)
- 12 E 3.157 ÷ → 3.80; LASTX → 3.16; × → 12.00; 2.157 ÷ → 5.56
- 7.32 E 3.650112331 + → 10.97; LASTX → 3.65; ÷ → 3.01
- 2 g, f PREFIX → 2.00; CHS → −2.00
- 3 CHS g ABS → 3.00
- 25 g 1/x → 0.04; 3 g 1/x 6 g 1/x + g 1/x → 0.33, 0.17, 0.50, 2.00
- 16 f√ → 4.00, again 2.00; 45 g x² → 2025.00, again 4100625.00
- 3 g π × → 9.42; 21 E 2 ÷ g x² g π × → 346.36
- 1500 E 6.5 g % → 97.50; + → 1597.50

### Registers (p.55-58)
- 6.02 EEX 23 STO 2 → `6.0200000 23`; CLx, RCL 2 → same
- FIX 3: 3.785 STO 0; 2 × → 7.570; 14.4 RCL 0 × → 54.504;
  55 RCL 0 × → 208.175; FIX 2 → 208.18
- 25 E 27 + 19 + 23 + 55 × STO 5 (5170.00); 2 g % STO − 5 (103.40);
  26 E 28 + 57.50 × STO + 5 (3105.00); 3 g % STO − 5 (93.15); RCL 5 → 8078.45
- EEX 50 STO 0; 7.5 EEX 50 STO × 0 → `OF`

### Trig, H.MS, polar (p.59-63)
- DEG: 35 f cos → 0.82
- .964 g GRD g sin⁻¹ → 82.87
- FIX 4: 12.56 f →H.MS → 12.3336; g →H → 12.5600
- 137.4512 g →H → 137.7533
- Great circle: 5.43 g →H 12.18 g →H − f cos; 15.55 g →H STO 1 f cos ×;
  37.03 g →H STO 0 f cos ×; RCL 0 f sin RCL 1 f sin × +; g cos⁻¹ 60 × →
  1315.41 (intermediates 5.72, −6.58, 0.99, 15.92, 0.96, 0.96, 37.05, 0.80,
  0.76, 0.60, 0.27, 0.17, 0.93, 21.92)
- RAD: 3 E 4 g →P → 5.00; x<>y → 0.64
- DEG: 120 E 8 f →R → −4.00; x<>y → 6.93

### Logs, powers (p.63-66)
- 8.25 E 105 f log − → 6.23
- 30 E 9.4 ÷ f ln 25000 × → 29012.19
- 2 E 9 f y^x → 512.00; 8 E 1.2567 CHS f y^x → 0.07
- 5 E 3 g 1/x f y^x → 1.71
- Mach: 350 E 661.5 ÷ g x² .2 × 1 + 3.5 f y^x 1 −; 1 E 6.875 EEX CHS 6 E
  25500 × − 5.2656 CHS f y^x; × 1 + .286 f y^x 1 − 5 × f√ → 0.84
  (on the way: 0.53, 0.28, 1.06, 0.21, 0.82, 2.76, 1.58, 0.14)

### Statistics (p.67-71)
- f REG; (y E x Σ+): 7,5; 5,3; 9,8 → n 1.00, 2.00, 3.00; RCL 7 16.00,
  RCL 6 98.00, RCL 5 122.00, RCL 4 21.00, RCL 3 3.00
- Ages 62 84 47 58 68 60 62 59 71 73, each Σ+ → 10.00; x̄ → 64.40;
  s → 10.10
- then s, RCL 3, 1 −, RCL 3 ÷, f√ × → 9.58
- then 62 f Σ− → 9.00; 21 Σ+ → 10.00; x̄ → 60.30; s → 17.09
- Vectors: f REG, DEG; 45 E 150 f →R (106.07) Σ+; 25 E 40 f →R (36.25) f Σ−
  (0.00); RCL 4 → 89.16; RCL 7 → 69.81; g →P → 113.24; x<>y → 51.94

## 10. Test programs from the handbook

Keycodes are what PRGM mode must display.

**Sphere area** (input d): `g x²` 15 02, `g π` 15 73, `×` 61.

**Balloon volume** (p.80; d0 E d1 R/S; 30, 35 → 8312.13):
31, 03, 14 03, 21, 03, 14 03, 41, 15 73, 61, 06, 71.

**Can volume with stop** (p.83; h E r): 15 02, 15 73, 61, 74, 61.
25,10 → 314.16, R/S → 7853.98; 8,4.5 → 63.62, R/S → 508.94.
With pause (p.85): step 04 is 14 74 instead.

**Squares** (p.89; runs until stopped): 00, 23 01, 24 01, 15 02, 14 74, 01,
23 51 01, 13 03. Shows 0, 1, 4, 9, ...

**Positive arc sine** (p.91): 15 04, 15 51, 13 00, 03, 06, 00, 51.
DEG: .5 R/S → 30.00; .5 CHS R/S → 330.00.

**Cube root** (p.94): 31, 03, 15 22, 14 03. 8 → 2.00, 125 → 5.00.

**Factorial** (p.97; 6 R/S → 720.00; 0! = 1):
01 15 03 | 02 14 01 | 03 23 01 | 04 15 71 | 05 13 14 | 06 01 | 07 14 71 |
08 13 16 | 09 21 | 10 01 | 11 41 | 12 23 61 01 | 13 13 06 | 14 01 |
15 13 00 | 16 24 01

**Series for e** (p.98; ends showing 11.00):
01 01 | 02 23 00 | 03 23 01 | 04 31 | 05 15 22 | 06 24 00 | 07 51 |
08 23 00 | 09 01 | 10 15 07 | 11 14 71 | 12 13 26 | 13 21 | 14 14 11 09 |
15 14 74 | 16 14 74 | 17 41 | 18 14 74 | 19 22 | 20 24 01 | 21 01 | 22 51 |
23 23 01 | 24 61 | 25 13 04 | 26 24 01 | 27 14 11 02

## 11. Not in the handbook / to check against a real HP-25

- Accuracy and rounding of transcendental functions in the last digits.
- Lift and LAST X cases marked (unstated) or contradictory above.
- FIX-to-SCI threshold for small numbers.
- Exact display while a prefix is pending (appears unchanged).
- How GTO/SST interact with pending digit entry.
- Run speed (instructions per second).
