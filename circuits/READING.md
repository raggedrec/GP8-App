# Reading log

Every part that comes from Roland's schematic, read twice, separately, from the
[GP-8 Service Notes](https://www.synfo.nl/servicemanuals/Roland/GP-8_SERVICE_NOTES.pdf) (April 1987).
Where the two readings differ, the scan decides and the difference is noted here. So far none differ.

The circuit files in this folder are the only place these values are used, except for the resistors around the control
pins, which are in `unit/Controls.cpp`. If you change one, change it there and in `tools/make_reference.py`, then run
`tools/make_reference.py --check`.

| Circuit | Part | Value | Page | First reading | Second reading |
|---|---|---|---|---|---|
| Input amp | R51 | 10K | 12 | 10K | 10K |
| Input amp | C40 | 0.047 µF | 12 | 0.047 µF | 0.047 µF |
| Input amp | R48 | 1M | 12 | 1M | 1M |
| Input amp | R50 | 100K | 12 | 100K | 100K |
| Input amp | C37 | 10 pF | 12 | 10 pF | 10 pF |
| Input amp | R49 | 22K | 12 | 22K | 22K |
| Input amp | C34 | 1 µF | 12 | 1 µF | 1 µF |
| Overdrive, Turbo ON | Supply | +5.6 V | 12 | +5.6 V | +5.6 V |
| Overdrive, Turbo ON | Bias, set by VR1 | +2.6 V | 12 | +2.6 V | +2.6 V |
| Overdrive, Turbo ON | C145 | 1 µF | 12 | 1 µF | 1 µF |
| Overdrive, Turbo ON | R299 | 1.2M | 12 | 1.2M | 1.2M |
| Overdrive, Turbo ON | C149 | 0.018 µF | 12 | 0.018 µF | 0.018 µF |
| Overdrive, Turbo ON | R307 | 100K | 12 | 100K | 100K |
| Overdrive, Turbo ON | R306 | 10K | 12 | 10K | 10K |
| Overdrive, Turbo ON | R305 | 2.2K | 12 | 2.2K | 2.2K |
| Overdrive, Turbo ON | C148 | 0.018 µF | 12 | 0.018 µF | 0.018 µF |
| Overdrive, Turbo ON | R304 | 100K | 12 | 100K | 100K |
| Overdrive, Turbo ON | R142 | 2.2K | 12 | 2.2K | 2.2K |
| Overdrive, Turbo ON | Q28 | 2SK184GR | 12 | 2SK184GR | 2SK184GR |
| Overdrive, Turbo ON | Q27 | 2SK184GR | 12 | 2SK184GR | 2SK184GR |
| Overdrive, Turbo ON | R303 | 4.7K | 12 | 4.7K | 4.7K |
| Overdrive, Turbo ON | Q16 | 2SA1335GR | 12 | 2SA1335GR | 2SA1335GR |
| Overdrive, Turbo ON | R145 | 2.2K | 12 | 2.2K | 2.2K |
| Overdrive, Turbo ON | R302 | 330K | 12 | 330K | 330K |
| Overdrive, Turbo ON | C147 | 100 pF | 12 | 100 pF | 100 pF |
| Overdrive, Turbo ON | R301 | 4.7K | 12 | 4.7K | 4.7K |
| Overdrive, Turbo ON | C146 | 0.1 µF | 12 | 0.1 µF | 0.1 µF |
| Overdrive, Turbo ON | C82 | 0.022 µF | 12 | 0.022 µF | 0.022 µF |
| Overdrive, Turbo ON | R144 | 100K | 12 | 100K | 100K |
| Overdrive, Turbo ON | R143 | 10K | 12 | 10K | 10K |
| Overdrive, Turbo ON | C81 | 0.0068 µF | 12 | 0.0068 µF | 0.0068 µF |
| Overdrive, Turbo ON | C83 | 0.018 µF | 12 | 0.018 µF | 0.018 µF |
| Overdrive, Turbo ON | R146 | 100K | 12 | 100K | 100K |
| Overdrive, Turbo ON | R153 | 2.2K | 12 | 2.2K | 2.2K |
| Overdrive, Turbo ON | Q17 | 2SK184GR | 12 | 2SK184GR | 2SK184GR |
| Overdrive, Turbo ON | Q18 | 2SK184GR | 12 | 2SK184GR | 2SK184GR |
| Overdrive, Turbo ON | R147 | 4.7K | 12 | 4.7K | 4.7K |
| Overdrive, Turbo ON | Q20 | 2SA1335GR | 12 | 2SA1335GR | 2SA1335GR |
| Overdrive, Turbo ON | R311 | 2.2K | 12 | 2.2K | 2.2K |
| Overdrive, Turbo ON | R148 | 270K | 12 | 270K | 270K |
| Overdrive, Turbo ON | C84 | 100 pF | 12 | 100 pF | 100 pF |
| Overdrive, Turbo ON | R149 | 4.7K | 12 | 4.7K | 4.7K |
| Overdrive, Turbo ON | C85 | 0.15 µF | 12 | 0.15 µF | 0.15 µF |
| Overdrive, Turbo ON | R152 | 10K | 12 | 10K | 10K |
| Overdrive, Turbo ON | C87 | 0.01 µF | 12 | 0.01 µF | 0.01 µF |
| Overdrive, Turbo ON | R151 | 4.7K | 12 | 4.7K | 4.7K |
| Overdrive, Turbo ON | C86 | 1 µF | 12 | 1 µF | 1 µF |
| Overdrive, Turbo ON | R150 | 1M | 12 | 1M | 1M |
| Overdrive, Turbo ON | R154 | 1M | 12 | 1M | 1M |
| Overdrive, Turbo ON | C88 | 0.018 µF | 12 | 0.018 µF | 0.018 µF |
| Overdrive, Turbo ON | R155 | 1M | 12 | 1M | 1M |
| Overdrive, Turbo OFF | C145 | 1 µF | 12 | 1 µF | 1 µF |
| Overdrive, Turbo OFF | R299 | 1.2M | 12 | 1.2M | 1.2M |
| Overdrive, Turbo OFF | R306 | 10K | 12 | 10K | 10K |
| Overdrive, Turbo OFF | R305 | 2.2K | 12 | 2.2K | 2.2K |
| Overdrive, Turbo OFF | C149 | 0.018 µF | 12 | 0.018 µF | 0.018 µF |
| Overdrive, Turbo OFF | R307 | 100K | 12 | 100K | 100K |
| Overdrive, Turbo OFF | R300 | 2.2K | 12 | 2.2K | 2.2K |
| Overdrive, Turbo OFF | Q29 | 2SK184GR | 12 | 2SK184GR | 2SK184GR |
| Overdrive, Turbo OFF | Q30 | 2SK184GR | 12 | 2SK184GR | 2SK184GR |
| Overdrive, Turbo OFF | R310 | 27K | 12 | 27K | 27K |
| Overdrive, Turbo OFF | Q31 | 2SA1335GR | 12 | 2SA1335GR | 2SA1335GR |
| Overdrive, Turbo OFF | R308 | 330K | 12 | 330K | 330K |
| Overdrive, Turbo OFF | C150 | 47 pF | 12 | 47 pF | 47 pF |
| Overdrive, Turbo OFF | D36 | RD4.7ESB2 | 12 | RD4.7ESB2 | RD4.7ESB2 |
| Overdrive, Turbo OFF | D37 | RD4.7ESB2 | 12 | RD4.7ESB2 | RD4.7ESB2 |
| Overdrive, Turbo OFF | R309 | 1K | 12 | 1K | 1K |
| Overdrive, Turbo OFF | C151 | 0.22 µF | 12 | 0.22 µF | 0.22 µF |
| Overdrive, Turbo OFF | R318 | 470 ohm | 12 | 470 ohm | 470 ohm |
| Overdrive, Turbo OFF | R319 | 2.7K | 12 | 2.7K | 2.7K |
| Overdrive, Turbo OFF | R320 | 10K | 12 | 10K | 10K |
| Overdrive, Turbo OFF | C152 | 0.022 µF | 12 | 0.022 µF | 0.022 µF |
| Overdrive, Turbo OFF | C155 | 0.047 µF | 12 | 0.047 µF | 0.047 µF |
| Overdrive, Turbo OFF | R324 | 1M | 12 | 1M | 1M |
| Overdrive, Turbo OFF | R154 | 1M | 12 | 1M | 1M |
| Overdrive, Turbo OFF | C88 | 0.018 µF | 12 | 0.018 µF | 0.018 µF |
| Overdrive, Turbo OFF | R155 | 1M | 12 | 1M | 1M |
| Overdrive tone | R174 | 120K | 12 | 120K | 120K |
| Overdrive tone | R164 | 100K | 12 | 100K | 100K |
| Overdrive tone | R166 | 100K | 12 | 100K | 100K |
| Overdrive tone | R162 | 100K | 12 | 100K | 100K |
| Overdrive tone | C92 | 0.033 µF | 12 | 0.033 µF | 0.033 µF |
| Overdrive tone | R159 | 4.7K | 12 | 4.7K | 4.7K |
| Overdrive tone | C91 | 10 µF | 12 | 10 µF | 10 µF |
| Overdrive tone | R161 | 6.8K | 12 | 6.8K | 6.8K |
| Overdrive tone | C90 | 0.047 µF | 12 | 0.047 µF | 0.047 µF |
| Overdrive tone | R160 | 6.8K | 12 | 6.8K | 6.8K |
| Overdrive tone | R158 | 10K | 12 | 10K | 10K |
| Overdrive tone | R163 | 15K | 12 | 15K | 15K |
| Overdrive tone | C93 | 0.047 µF | 12 | 0.047 µF | 0.047 µF |
| Overdrive tone | R323 | 1M | 12 | 1M | 1M |
| Overdrive tone | R156 | 1M | 12 | 1M | 1M |
| Overdrive tone | C89 | 1 µF | 12 | 1 µF | 1 µF |
| Overdrive tone | R157 | 1M | 12 | 1M | 1M |
| Overdrive tone | R165 | 82K | 12 | 82K | 82K |
| Overdrive tone | R167 | 1.5K | 12 | 1.5K | 1.5K |
| Overdrive tone | R168 | 1.5K | 12 | 1.5K | 1.5K |
| Overdrive tone | R169 | 4.7K | 12 | 4.7K | 4.7K |
| Overdrive tone | R170 | 2.2K | 12 | 2.2K | 2.2K |
| Overdrive tone | R171 | 150K | 12 | 150K | 150K |
| Overdrive tone | R172 | 100K | 12 | 100K | 100K |
| Overdrive tone | R173 | 470K | 12 | 470K | 470K |
| SEND | C8 | 10 µF | 15 | 10 µF | 10 µF |
| SEND | R6 | 1K | 15 | 1K | 1K |
| SEND | R5 | 220 ohm | 15 | 220 ohm | 220 ohm |
| Filter off, `C1` | C66 | 1 µF | 12 | 1 µF | 1 µF |
| Filter off, `R1` | R116 | 1M | 12 | 1M | 1M |
| Filter off, `R2` | R123 | 1M | 12 | 1M | 1M |
| Filter off, `C2` | C65 | 1 µF | 12 | 1 µF | 1 µF |
| Filter off, `R3` | R121 | 470K | 12 | 470K | 470K |
| Compressor off, `C1` | C139 | 1 µF | 12 | 1 µF | 1 µF |
| Compressor off, `R1` | R283 | 1M | 12 | 1M | 1M |
| Compressor off, `R2` | R279 | 1M | 12 | 1M | 1M |
| Compressor off, `C2` | C140 | 1 µF | 12 | 1 µF | 1 µF |
| Compressor off, `R3` | R284 | 470K | 12 | 470K | 470K |
| Overdrive off, `C1` | C154 | 1 µF | 12 | 1 µF | 1 µF |
| Overdrive off, `R1` | R321 | 1M | 12 | 1M | 1M |
| Overdrive off, `R2` | R156 | 1M | 12 | 1M | 1M |
| Overdrive off, `C2` | C89 | 1 µF | 12 | 1 µF | 1 µF |
| Overdrive off, `R3` | R157 | 1M | 12 | 1M | 1M |
| Distortion off, `C1` | C158 | 1 µF | 12 | 1 µF | 1 µF |
| Distortion off, `R1` | R181 | 1M | 12 | 1M | 1M |
| Distortion off, `R2` | R194 | 1M | 12 | 1M | 1M |
| Distortion off, `C2` | C102 | 1 µF | 12 | 1 µF | 1 µF |
| Distortion off, `R3` | R195 | 470K | 12 | 470K | 470K |
| Phaser off, `C1` | C110 | 1 µF | 15 | 1 µF | 1 µF |
| Phaser off, `R1` | R215 | 1M | 15 | 1M | 1M |
| Phaser off, `R2` | R330 | 1M | 15 | 1M | 1M |
| Phaser off, `C2` | C165 | 1 µF | 15 | 1 µF | 1 µF |
| Phaser off, `R3` | R331 | 470K | 15 | 470K | 470K |
| Equalizer off, `C1` | C219 | 1 µF | 15 | 1 µF | 1 µF |
| Equalizer off, `R1` | R472 | 1M | 15 | 1M | 1M |
| Equalizer off, `R2` | R502 | 1M | 15 | 1M | 1M |
| Equalizer off, `C2` | C230 | 1 µF | 15 | 1 µF | 1 µF |
| Equalizer off, `R3` | R501 | 470K | 15 | 470K | 470K |

C149, R307, R299, R305, R306, C145, C88, R154 and R155 are shared by both overdrive circuits and appear in both files.

`bypass.cir` is the wiring the sound still passes through while an effect is off. It is the same six times over, except that the
overdrive's last resistor is 1M, so the overdrive has `bypass_overdrive.cir`. The last parts of each are also at the end
of the effect's own circuit.

## Entries that are not parts read from the schematic

| Entry | What it stands for | Source |
|---|---|---|
| `RQ26`, `RQ19`, `RQ33`, `RQ34`, `RQ` in the bypass | JFET switches Q26, Q19, Q33 and Q34, and Q11, Q24, Q32, Q35, Q38 and Q61, while they are on, 60 ohm | Typical on-resistance of a 2SK184GR (1 / 15 mS). Not critical: each sits in series with at least 10K |
| `RPC2`, `RPC3` | The light-controlled resistors in opto-isolators PC2 and PC3 (P1501) | Set by DRIVE. See `unit/UnitSettings.h` |
| `CD36`, `CD37` | Capacitance of zeners D36 and D37, 150 pF | Estimate. NEC does not publish it |
| `X4b` | Op-amp IC4b, µPC4570HA | Gain 100,000. Its output stops at 13.5 V either way: typical in NEC's data sheet, from ±15 V supplies. For ngspice also its 15 MHz and 7 V per microsecond |
| `X1`, `X2` | The two halves of IC52, M5241L. Their gains come from TONE and the resistors R165 to R173, see `unit/Controls.cpp` | Mitsubishi datasheet, which also shows the two 30K resistors inside the chip that stage 1 missed |
| `VP`, `VM` | The +15 V and -15 V supplies | Service notes, pages 12 and 15 |
| `K184` model | 2SK184GR | Middle of Toshiba's published range |
| `A1335` model | 2SA1335GR | Middle of the GR gain grade |
| `D36` with `D36r`, `D37` with `D37r` | One zener each, as two ordinary diodes back to back: `RD47F` for the forward direction, `RD47R` for the soft reverse breakdown | NEC data sheet D13935EJ6V0DS00, figure 1. ngspice's own zener passes nothing until 77 mV of reverse voltage and then jumps to 11 nA, which no real diode does and which upset the quiet harmonics |
