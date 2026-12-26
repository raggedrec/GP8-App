# Reading log

Every part that comes from Roland's schematic, read twice, separately, from the
[GP-8 Service Notes](https://www.synfo.nl/servicemanuals/Roland/GP-8_SERVICE_NOTES.pdf) (April 1987).
Where the two readings differ, the scan decides and the difference is noted here. So far none differ. Three values
are misprints in the schematic, R437, R430 and C303: the reasons are in `docs/STAGE-3-CIRCUITS.md`.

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
| Filter | C58 | 1 µF | 12 | 1 µF | 1 µF |
| Filter | R243 | 4.7K | 12 | 4.7K | 4.7K |
| Filter | C59 | 0.0015 µF | 12 | 0.0015 µF | 0.0015 µF |
| Filter | R244 | 22K | 12 | 22K | 22K |
| Filter | R109 | 22K | 12 | 22K | 22K |
| Filter | C60 | 10 µF | 12 | 10 µF | 10 µF |
| Filter | R108 | 10K | 12 | 10K | 10K |
| Filter | R107 | 10K | 12 | 10K | 10K |
| Filter | R105 | 22K | 12 | 22K | 22K |
| Filter | R104 | 10K | 12 | 10K | 10K |
| Filter | R106 | 10K | 12 | 10K | 10K |
| Filter | C61 | 0.0047 µF | 12 | 0.0047 µF | 0.0047 µF |
| Filter | R115 | 10K | 12 | 10K | 10K |
| Filter | C63 | 0.0047 µF | 12 | 0.0047 µF | 0.0047 µF |
| Filter | R252 | 82K | 12 | 82K | 82K |
| Filter | R253 | 33K | 12 | 33K | 33K |
| Filter | R259 | 120K | 12 | 120K | 120K |
| Filter | R255 | 100K | 12 | 100K | 100K |
| Filter | R254 | 100K | 12 | 100K | 100K |
| Filter | R258 | 100K | 12 | 100K | 100K |
| Filter | C64 | 1 µF | 12 | 1 µF | 1 µF |
| Filter | R113 | 47K | 12 | 47K | 47K |
| Filter | C62 | 0.0047 µF | 12 | 0.0047 µF | 0.0047 µF |
| Filter | R114 | 10K | 12 | 10K | 10K |
| Filter | R112 | 1M | 12 | 1M | 1M |
| Filter | R123 | 1M | 12 | 1M | 1M |
| Filter | C65 | 1 µF | 12 | 1 µF | 1 µF |
| Filter | R121 | 470K | 12 | 470K | 470K |
| Filter, Q and SENS | R251 | 82K | 12 | 82K | 82K |
| Filter, Q and SENS | R246 | 1.5K | 12 | 1.5K | 1.5K |
| Filter, Q and SENS | C129 | 10 µF | 12 | 10 µF | 10 µF |
| Filter, Q and SENS | R256 | 1.5K | 12 | 1.5K | 1.5K |
| Filter, Q and SENS | R267 | 47K | 12 | 47K | 47K |
| Filter, Q and SENS | R247 | 4.7K | 12 | 4.7K | 4.7K |
| Filter, Q and SENS | R266 | 47K | 12 | 47K | 47K |
| Filter, Q and SENS | R248 | 4.7K | 12 | 4.7K | 4.7K |
| Filter, level detector | C127 | 1 µF | 12 | 1 µF | 1 µF |
| Filter, level detector | R250 | 47K | 12 | 47K | 47K |
| Filter, level detector | C128 | 0.022 µF | 12 | 0.022 µF | 0.022 µF |
| Filter, level detector | R249 | 10K | 12 | 10K | 10K |
| Filter, level detector | R110 | 100K | 12 | 100K | 100K |
| Filter, level detector | R245 | 1M | 12 | 1M | 1M |
| Filter, level detector | C130 | 0.1 µF | 12 | 0.1 µF | 0.1 µF |
| Filter, level detector | R257 | 150K | 12 | 150K | 150K |
| Filter, level detector | R262 | 20K | 12 | 20K | 20K |
| Filter, level detector | R263 | 10K | 12 | 10K | 10K |
| Filter, level detector | R111 | 10K | 12 | 10K | 10K |
| Filter, level detector | R260 | 10K | 12 | 10K | 10K |
| Filter, level detector | R261 | 100K | 12 | 100K | 100K |
| Filter, level detector | C132 | 10 pF | 12 | 10 pF | 10 pF |
| Filter, smoothing | R265 | 10K | 12 | 10K | 10K |
| Filter, smoothing | C131 | 2.2 µF | 12 | 2.2 µF | 2.2 µF |
| Filter, smoothing | R264 | 10K | 12 | 10K | 10K |
| Filter, smoothing | R273 | 10K | 12 | 10K | 10K |
| Filter, smoothing | C133 | 0.22 µF | 12 | 0.22 µF | 0.22 µF |
| Filter, smoothing | C135 | 10 µF | 12 | 10 µF | 10 µF |
| Filter, sweep | R268 | 2.2K | 12 | 2.2K | 2.2K |
| Filter, sweep | R270 | 100K | 12 | 100K | 100K |
| Filter, sweep | R269 | 100K | 12 | 100K | 100K |
| Filter, sweep | C134 | 0.1 µF | 12 | 0.1 µF | 0.1 µF |
| Filter, sweep | R271 | 330K | 12 | 330K | 330K |
| Filter, sweep | R275 | 2.2K | 12 | 2.2K | 2.2K |
| Filter, sweep | R120 | 47K | 12 | 47K | 47K |
| Filter, sweep | R119 | 33K | 12 | 33K | 33K |
| Filter, sweep | R118 | 47K | 12 | 47K | 47K |
| Filter, sweep | R124 | 120K | 12 | 120K | 120K |
| Filter, sweep | R122 | 22K | 12 | 22K | 22K |
| Filter, sweep | R117 | 47K | 12 | 47K | 47K |
| Filter, sweep | R103 | 22K | 12 | 22K | 22K |
| Compressor | C69 | 1 µF | 12 | 1 µF | 1 µF |
| Compressor | R125 | 33K | 12 | 33K | 33K |
| Compressor | R135 | 4.7K | 12 | 4.7K | 4.7K |
| Compressor | C73 | 33 pF | 12 | 33 pF | 33 pF |
| Compressor | R128 | 5.6K | 12 | 5.6K | 5.6K |
| Compressor | C137 | 1 µF | 12 | 1 µF | 1 µF |
| Compressor | R617 | 47K | 12 | 47K | 47K |
| Compressor | R281 | 47K | 12 | 47K | 47K |
| Compressor | C138 | 1 µF | 12 | 1 µF | 1 µF |
| Compressor | R282 | 100K | 12 | 100K | 100K |
| Compressor | R289 | 2.2K | 12 | 2.2K | 2.2K |
| Compressor | C141 | 0.047 µF | 12 | 0.047 µF | 0.047 µF |
| Compressor | R290 | 1M | 12 | 1M | 1M |
| Compressor | R279 | 1M | 12 | 1M | 1M |
| Compressor | C140 | 1 µF | 12 | 1 µF | 1 µF |
| Compressor | R284 | 470K | 12 | 470K | 470K |
| Compressor, level control | R129 | 33K | 12 | 33K | 33K |
| Compressor, level control | R126 | 1K | 12 | 1K | 1K |
| Compressor, level control | R134 | 10K | 12 | 10K | 10K |
| Compressor, level control | R130 | 1M | 12 | 1M | 1M |
| Compressor, level control | C70 | 2.2 µF | 12 | 2.2 µF | 2.2 µF |
| Compressor, level control | C72 | 1 µF | 12 | 1 µF | 1 µF |
| Compressor, level control | R133 | 100K | 12 | 100K | 100K |
| Compressor, level control | R132 | 100K | 12 | 100K | 100K |
| Compressor, level control | R131 | 47K | 12 | 47K | 47K |
| Compressor, level control | C71 | 0.01 µF | 12 | 0.01 µF | 0.01 µF |
| Compressor, level control | R136 | 1M | 12 | 1M | 1M |
| Compressor, level control | R138 | 47K | 12 | 47K | 47K |
| Compressor, level control | C74 | 0.01 µF | 12 | 0.01 µF | 0.01 µF |
| Compressor, level control | R137 | 1M | 12 | 1M | 1M |
| Compressor, ATTACK | R294 | 100K | 12 | 100K | 100K |
| Compressor, ATTACK | R293 | 82K | 12 | 82K | 82K |
| Compressor, ATTACK | R295 | 1.5K | 12 | 1.5K | 1.5K |
| Compressor, ATTACK | C144 | 10 µF | 12 | 10 µF | 10 µF |
| Compressor, ATTACK | R296 | 1.5K | 12 | 1.5K | 1.5K |
| Compressor, ATTACK | R297 | 47K | 12 | 47K | 47K |
| Compressor, ATTACK | R298 | 4.7K | 12 | 4.7K | 4.7K |
| Compressor, SUSTAIN | R286 | 82K | 12 | 82K | 82K |
| Compressor, SUSTAIN | R288 | 220K | 12 | 220K | 220K |
| Compressor, SUSTAIN | R287 | 150K | 12 | 150K | 150K |
| Distortion | C96 | 1 µF | 12 | 1 µF | 1 µF |
| Distortion | R177 | 1M | 12 | 1M | 1M |
| Distortion | R176 | 1M | 12 | 1M | 1M |
| Distortion | C95 | 0.1 µF | 12 | 0.1 µF | 0.1 µF |
| Distortion | R175 | 2.2K | 12 | 2.2K | 2.2K |
| Distortion | R185 | 2.7K | 12 | 2.7K | 2.7K |
| Distortion | R187 | 47K | 12 | 47K | 47K |
| Distortion | C98 | 0.0022 µF | 12 | 0.0022 µF | 0.0022 µF |
| Distortion | C99 | 1 µF | 12 | 1 µF | 1 µF |
| Distortion | R192 | 10K | 12 | 10K | 10K |
| Distortion | C101 | 0.012 µF | 12 | 0.012 µF | 0.012 µF |
| Distortion | C100 | 0.022 µF | 12 | 0.022 µF | 0.022 µF |
| Distortion | R191 | 1M | 12 | 1M | 1M |
| Distortion, DIST | R188 | 47K | 12 | 47K | 47K |
| Distortion, DIST | R189 | 180K | 12 | 180K | 180K |
| Distortion, DIST | R190 | 100K | 12 | 100K | 100K |
| Distortion, DIST | R183 | 33K | 12 | 33K | 33K |
| Distortion, DIST | C97 | 0.01 µF | 12 | 0.01 µF | 0.01 µF |
| Distortion, DIST | R182 | 1K | 12 | 1K | 1K |
| Distortion, DIST | R184 | 47 | 12 | 47 | 47 |
| Distortion, DIST | R178 | 100K | 12 | 100K | 100K |
| Distortion, DIST | R180 | 47K | 12 | 47K | 47K |
| Distortion, DIST | R179 | 47K | 12 | 47K | 47K |
| Distortion, DIST | VR6 | 47K | 12 | 47K | 47K |
| Distortion, tone | C103 | 0.0068 µF | 12 | 0.0068 µF | 0.0068 µF |
| Distortion, tone | R196 | 10K | 12 | 10K | 10K |
| Distortion, tone | R205 | 120K | 12 | 120K | 120K |
| Distortion, tone | R204 | 100K | 12 | 100K | 100K |
| Distortion, tone | R202 | 100K | 12 | 100K | 100K |
| Distortion, tone | R203 | 100K | 12 | 100K | 100K |
| Distortion, tone | C104 | 10 µF | 12 | 10 µF | 10 µF |
| Distortion, tone | R198 | 6.8K | 12 | 6.8K | 6.8K |
| Distortion, tone | C105 | 0.1 µF | 12 | 0.1 µF | 0.1 µF |
| Distortion, tone | R199 | 6.8K | 12 | 6.8K | 6.8K |
| Distortion, tone | R201 | 10K | 12 | 10K | 10K |
| Distortion, tone | R327 | 10K | 12 | 10K | 10K |
| Distortion, tone | C163 | 0.047 µF | 12 | 0.047 µF | 0.047 µF |
| Distortion, tone | R193 | 1M | 12 | 1M | 1M |
| Distortion, tone | R194 | 1M | 12 | 1M | 1M |
| Distortion, tone | C102 | 1 µF | 12 | 1 µF | 1 µF |
| Distortion, tone | R195 | 470K | 12 | 470K | 470K |
| Distortion, TONE | R207 | 82K | 12 | 82K | 82K |
| Distortion, TONE | R208 | 1.5K | 12 | 1.5K | 1.5K |
| Distortion, TONE | C106 | 10 µF | 12 | 10 µF | 10 µF |
| Distortion, TONE | R197 | 1.5K | 12 | 1.5K | 1.5K |
| Distortion, TONE | R329 | 120K | 12 | 120K | 120K |
| Distortion, TONE | R200 | 470K | 12 | 470K | 470K |
| Distortion, TONE | R210 | 4.7K | 12 | 4.7K | 4.7K |
| Distortion, TONE | R206 | 100K | 12 | 100K | 100K |
| Distortion, TONE | R209 | 2.2K | 12 | 2.2K | 2.2K |
| Phaser, input | C107 | 0.047 µF | 15 | 0.047 µF | 0.047 µF |
| Phaser, input | R212 | 100K | 15 | 100K | 100K |
| Phaser, input | R218 | 10K | 15 | 10K | 10K |
| Phaser, input | C173 | 0.047 µF | 15 | 0.047 µF | 0.047 µF |
| Phaser, input | R217 | 10K | 15 | 10K | 10K |
| Phaser, input | C111 | 1 µF | 15 | 1 µF | 1 µF |
| Phaser, input | R219 | 100K | 15 | 100K | 100K |
| Phaser, input | C113 | 0.0022 µF | 15 | 0.0022 µF | 0.0022 µF |
| Phaser, input | R220 | 22K | 15 | 22K | 22K |
| Phaser, input | R213 | 47K | 15 | 47K | 47K |
| Phaser, input | R214 | 47K | 15 | 47K | 47K |
| Phaser, input | C109 | 47 µF | 15 | 47 µF | 47 µF |
| Phaser, noise reduction | C112 | 2.2 µF | 15 | 2.2 µF | 2.2 µF |
| Phaser, noise reduction | R223 | 1K | 15 | 1K | 1K |
| Phaser, noise reduction | C116 | 10 µF | 15 | 10 µF | 10 µF |
| Phaser, noise reduction | R222 | 22K | 15 | 22K | 22K |
| Phaser, noise reduction | C117 | 10 µF | 15 | 10 µF | 10 µF |
| Phaser, noise reduction | R224 | 22K | 15 | 22K | 22K |
| Phaser, noise reduction | C114 | 10 µF | 15 | 10 µF | 10 µF |
| Phaser, noise reduction | C115 | 1 µF | 15 | 1 µF | 1 µF |
| Phaser, noise reduction | C118 | 10 µF | 15 | 10 µF | 10 µF |
| Phaser, noise reduction | R226 | 22K | 15 | 22K | 22K |
| Phaser, noise reduction | C119 | 10 µF | 15 | 10 µF | 10 µF |
| Phaser, noise reduction | C120 | 1 µF | 15 | 1 µF | 1 µF |
| Phaser, noise reduction | C121 | 10 µF | 15 | 10 µF | 10 µF |
| Phaser, noise reduction | R228 | 22K | 15 | 22K | 22K |
| Phaser, noise reduction | R357 | 1K | 15 | 1K | 1K |
| Phaser, noise reduction | C177 | 2.2 µF | 15 | 2.2 µF | 2.2 µF |
| Phaser, noise reduction | R356 | 100K | 15 | 100K | 100K |
| Phaser, noise reduction | C176 | 0.0022 µF | 15 | 0.0022 µF | 0.0022 µF |
| Phaser, noise reduction | R229 | 22K | 15 | 22K | 22K |
| Phaser, noise reduction | R227 | 100K | 15 | 100K | 100K |
| Phaser, noise reduction | R225 | 12K | 15 | 12K | 12K |
| Phaser, noise reduction | R230 | 3.3K | 15 | 3.3K | 3.3K |
| Phaser, moving stages | C122 | 1 µF | 15 | 1 µF | 1 µF |
| Phaser, moving stages | C123 | 470 pF | 15 | 470 pF | 470 pF |
| Phaser, moving stages | C124 | 470 pF | 15 | 470 pF | 470 pF |
| Phaser, moving stages | C125 | 470 pF | 15 | 470 pF | 470 pF |
| Phaser, moving stages | C126 | 470 pF | 15 | 470 pF | 470 pF |
| Phaser, fixed stages | C179 | 1 µF | 15 | 1 µF | 1 µF |
| Phaser, fixed stages | R360 | 10K | 15 | 10K | 10K |
| Phaser, fixed stages | R359 | 10K | 15 | 10K | 10K |
| Phaser, fixed stages | C178 | 0.01 µF | 15 | 0.01 µF | 0.01 µF |
| Phaser, fixed stages | R358 | 10K | 15 | 10K | 10K |
| Phaser, fixed stages | R355 | 10K | 15 | 10K | 10K |
| Phaser, fixed stages | R354 | 10K | 15 | 10K | 10K |
| Phaser, fixed stages | C175 | 0.01 µF | 15 | 0.01 µF | 0.01 µF |
| Phaser, fixed stages | R353 | 10K | 15 | 10K | 10K |
| Phaser, fixed stages | R340 | 10K | 15 | 10K | 10K |
| Phaser, fixed stages | R339 | 10K | 15 | 10K | 10K |
| Phaser, fixed stages | C170 | 0.01 µF | 15 | 0.01 µF | 0.01 µF |
| Phaser, fixed stages | R338 | 5.6K | 15 | 5.6K | 5.6K |
| Phaser, fixed stages | R334 | 10K | 15 | 10K | 10K |
| Phaser, fixed stages | R333 | 10K | 15 | 10K | 10K |
| Phaser, fixed stages | C166 | 0.01 µF | 15 | 0.01 µF | 0.01 µF |
| Phaser, fixed stages | R332 | 5.6K | 15 | 5.6K | 5.6K |
| Phaser, mix | C174 | 1 µF | 15 | 1 µF | 1 µF |
| Phaser, mix | R350 | 47K | 15 | 47K | 47K |
| Phaser, mix | R349 | 47K | 15 | 47K | 47K |
| Phaser, mix | C326 | 10 pF | 15 | 10 pF | 10 pF |
| Phaser, mix | C167 | 1 µF | 15 | 1 µF | 1 µF |
| Phaser, mix | R351 | 100K | 15 | 100K | 100K |
| Phaser, mix | R352 | 4.7K | 15 | 4.7K | 4.7K |
| Phaser, mix | C169 | 10 µF | 15 | 10 µF | 10 µF |
| Phaser, mix | R337 | 100K | 15 | 100K | 100K |
| Phaser, mix | R335 | 39K | 15 | 39K | 39K |
| Phaser, mix | C168 | 1 µF | 15 | 1 µF | 1 µF |
| Phaser, mix | R336 | 100K | 15 | 100K | 100K |
| Phaser, mix | C164 | 1 µF | 15 | 1 µF | 1 µF |
| Phaser, mix | R328 | 1M | 15 | 1M | 1M |
| Phaser, mix | R330 | 1M | 15 | 1M | 1M |
| Phaser, mix | C165 | 1 µF | 15 | 1 µF | 1 µF |
| Phaser, mix | R331 | 470K | 15 | 470K | 470K |
| Phaser, RESONANCE | C171 | 0.047 µF | 15 | 0.047 µF | 0.047 µF |
| Phaser, RESONANCE | R341 | 33K | 15 | 33K | 33K |
| Phaser, RESONANCE | R345 | 120K | 15 | 120K | 120K |
| Phaser, RESONANCE | R343 | 100K | 15 | 100K | 100K |
| Phaser, RESONANCE | R342 | 100K | 15 | 100K | 100K |
| Phaser, RESONANCE | R221 | 33K | 15 | 33K | 33K |
| Phaser, RESONANCE | R348 | 10K | 15 | 10K | 10K |
| Phaser, RESONANCE | R347 | 82K | 15 | 82K | 82K |
| Phaser, RESONANCE | R346 | 1.5K | 15 | 1.5K | 1.5K |
| Phaser, RESONANCE | C172 | 10 µF | 15 | 10 µF | 10 µF |
| Phaser, RESONANCE | R344 | 1.5K | 15 | 1.5K | 1.5K |
| Phaser, RESONANCE | R326 | 47K | 15 | 47K | 47K |
| Phaser, RESONANCE | R325 | 4.7K | 15 | 4.7K | 4.7K |
| Phaser, sweep | R366 | 47K | 15 | 47K | 47K |
| Phaser, sweep | R365 | 39K | 15 | 39K | 39K |
| Phaser, sweep | R363 | 4.7M | 15 | 4.7M | 4.7M |
| Phaser, sweep | R364 | 47K | 15 | 47K | 47K |
| Phaser, sweep | C180 | 1 µF | 15 | 1 µF | 1 µF |
| Phaser, sweep | R369 | 47K | 15 | 47K | 47K |
| Phaser, sweep | R377 | 47K | 15 | 47K | 47K |
| Phaser, sweep | R378 | 270K | 15 | 270K | 270K |
| Phaser, sweep | R372 | 2.2K | 15 | 2.2K | 2.2K |
| Phaser, sweep | C182 | 10 µF | 15 | 10 µF | 10 µF |
| Phaser, sweep | R376 | 47K | 15 | 47K | 47K |
| Phaser, sweep | VR7 | 10K | 15 | 10K | 10K |
| Phaser, sweep | R361 | 27K | 15 | 27K | 27K |
| Phaser, sweep | R362 | 22K | 15 | 22K | 22K |
| Phaser, sweep | R374 | 82K | 15 | 82K | 82K |
| Phaser, sweep | R373 | 1.5K | 15 | 1.5K | 1.5K |
| Phaser, sweep | C181 | 10 µF | 15 | 10 µF | 10 µF |
| Phaser, sweep | R375 | 1.5K | 15 | 1.5K | 1.5K |
| Phaser, sweep | R371 | 47K | 15 | 47K | 47K |
| Phaser, sweep | R367 | 4.7K | 15 | 4.7K | 4.7K |
| Phaser, sweep | R370 | 47K | 15 | 47K | 47K |
| Phaser, sweep | R368 | 4.7K | 15 | 4.7K | 4.7K |
| Phaser, moving stages | RI1 to RI4 | 68K | 15 | 68K | 68K |
| Phaser, moving stages | RF1 to RF4 | 68K | 15 | 68K | 68K |
| Phaser, moving stages | RG1 to RG4 | 560 | 15 | 560 | 560 |
| Equalizer, bands | C218 | 10 µF | 15 | 10 µF | 10 µF |
| Equalizer, bands | R474 | 10K | 15 | 10K | 10K |
| Equalizer, bands | C327 | 0.022 µF | 15 | 0.022 µF | 0.022 µF |
| Equalizer, bands | R624 | 2.2K | 15 | 2.2K | 2.2K |
| Equalizer, bands | R478 | 10K | 15 | 10K | 10K |
| Equalizer, bands | R473 | 10K | 15 | 10K | 10K |
| Equalizer, bands | R475 | 10K | 15 | 10K | 10K |
| Equalizer, bands | R479 | 150K | 15 | 150K | 150K |
| Equalizer, bands | C221 | 0.001 µF | 15 | 0.001 µF | 0.001 µF |
| Equalizer, bands | R476 | 150K | 15 | 150K | 150K |
| Equalizer, bands | C220 | 0.001 µF | 15 | 0.001 µF | 0.001 µF |
| Equalizer, bands | R471 | 8.2K | 15 | 8.2K | 8.2K |
| Equalizer, bands | R470 | 10K | 15 | 10K | 10K |
| Equalizer, levels | R493 | 150K | 15 | 150K | 150K |
| Equalizer, levels | R491 | 100K | 15 | 100K | 100K |
| Equalizer, levels | R488 | 100K | 15 | 100K | 100K |
| Equalizer, levels | R492 | 100K | 15 | 100K | 100K |
| Equalizer, levels | R496 | 100K | 15 | 100K | 100K |
| Equalizer, levels | R499 | 100K | 15 | 100K | 100K |
| Equalizer, levels | C222 | 10 µF | 15 | 10 µF | 10 µF |
| Equalizer, levels | R481 | 22K | 15 | 22K | 22K |
| Equalizer, levels | R480 | 3.3M | 15 | 3.3M | 3.3M |
| Equalizer, levels | C224 | 10 µF | 15 | 10 µF | 10 µF |
| Equalizer, levels | R484 | 22K | 15 | 22K | 22K |
| Equalizer, levels | R485 | 3.3M | 15 | 3.3M | 3.3M |
| Equalizer, levels | C225 | 10 µF | 15 | 10 µF | 10 µF |
| Equalizer, levels | R487 | 22K | 15 | 22K | 22K |
| Equalizer, levels | R486 | 3.3M | 15 | 3.3M | 3.3M |
| Equalizer, levels | R495 | 100K | 15 | 100K | 100K |
| Equalizer, levels | R625 | 22K | 15 | 22K | 22K |
| Equalizer, levels | C328 | 0.0022 µF | 15 | 0.0022 µF | 0.0022 µF |
| Equalizer, levels | C329 | 10 pF | 15 | 10 pF | 10 pF |
| Equalizer, levels | C227 | 10 µF | 15 | 10 µF | 10 µF |
| Equalizer, levels | R498 | 22K | 15 | 22K | 22K |
| Equalizer, levels | R494 | 56K | 15 | 56K | 56K |
| Equalizer, levels | C228 | 0.1 µF | 15 | 0.1 µF | 0.1 µF |
| Equalizer, levels | R500 | 1M | 15 | 1M | 1M |
| Equalizer, levels | R502 | 1M | 15 | 1M | 1M |
| Equalizer, levels | C230 | 1 µF | 15 | 1 µF | 1 µF |
| Equalizer, levels | R501 | 470K | 15 | 470K | 470K |
| Equalizer, HI, MID, LO and OUT LEVEL | R477 | 47K | 15 | 47K | 47K |
| Equalizer, HI, MID, LO and OUT LEVEL | R483 | 1K | 15 | 1K | 1K |
| Equalizer, HI, MID, LO and OUT LEVEL | C223 | 10 µF | 15 | 10 µF | 10 µF |
| Equalizer, HI, MID, LO and OUT LEVEL | C226 | 10 µF | 15 | 10 µF | 10 µF |
| Equalizer, HI, MID, LO and OUT LEVEL | R482 | 1K | 15 | 1K | 1K |
| Equalizer, HI, MID, LO and OUT LEVEL | R489 | 1K | 15 | 1K | 1K |
| Equalizer, HI, MID, LO and OUT LEVEL | R451 | 150K | 15 | 150K | 150K |
| Equalizer, HI, MID, LO and OUT LEVEL | R452 | 560K | 15 | 560K | 560K |
| Equalizer, HI, MID, LO and OUT LEVEL | R453 | 4.7K | 15 | 4.7K | 4.7K |
| Equalizer, HI, MID, LO and OUT LEVEL | R454 | 150K | 15 | 150K | 150K |
| Equalizer, HI, MID, LO and OUT LEVEL | R455 | 560K | 15 | 560K | 560K |
| Equalizer, HI, MID, LO and OUT LEVEL | R456 | 4.7K | 15 | 4.7K | 4.7K |
| Equalizer, HI, MID, LO and OUT LEVEL | R448 | 150K | 15 | 150K | 150K |
| Equalizer, HI, MID, LO and OUT LEVEL | R449 | 560K | 15 | 560K | 560K |
| Equalizer, HI, MID, LO and OUT LEVEL | R450 | 4.7K | 15 | 4.7K | 4.7K |
| Equalizer, HI, MID, LO and OUT LEVEL | R446 | 47K | 15 | 47K | 47K |
| Equalizer, HI, MID, LO and OUT LEVEL | R447 | 4.7K | 15 | 4.7K | 4.7K |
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
| Return amp | R1 | 10K | 15 | 10K | 10K |
| Return amp | C5 | 0.047 µF | 15 | 0.047 µF | 0.047 µF |
| Return amp | R2 | 1M | 15 | 1M | 1M |
| Return amp | R4 | 100K | 15 | 100K | 100K |
| Return amp | C7 | 10 pF | 15 | 10 pF | 10 pF |
| Return amp | R3 | 22K | 15 | 22K | 22K |
| Return amp | C6 | 1 µF | 15 | 1 µF | 1 µF |
| Delay, dry path | R380 | 220K | 15 | 220K | 220K |
| Delay, dry path | C183 | 330 pF | 15 | 330 pF | 330 pF |
| Delay, dry path | R381 | 100K | 15 | 100K | 100K |
| Delay, dry path | R379 | 220K | 15 | 220K | 220K |
| Delay, squeeze | C243 | 0.1 µF | 15 | 0.1 µF | 0.1 µF |
| Delay, squeeze | R519 | 1M | 15 | 1M | 1M |
| Delay, squeeze | R518 | 1M | 15 | 1M | 1M |
| Delay, squeeze | C242 | 0.1 µF | 15 | 0.1 µF | 0.1 µF |
| Delay, squeeze | R386 | 100K | 15 | 100K | 100K |
| Delay, squeeze | R523 | 1M | 15 | 1M | 1M |
| Delay, squeeze | C250 | 0.047 µF | 15 | 0.047 µF | 0.047 µF |
| Delay, squeeze | R390 | 100K | 15 | 100K | 100K |
| Delay, squeeze | R388 | 100K | 15 | 100K | 100K |
| Delay, squeeze | R389 | 47K | 15 | 47K | 47K |
| Delay, squeeze | R393 | 47K | 15 | 47K | 47K |
| Delay, squeeze | C191 | 47 µF | 15 | 47 µF | 47 µF |
| Delay, squeeze | C190 | 33 pF | 15 | 33 pF | 33 pF |
| Delay, squeeze | C248 | 10 µF | 15 | 10 µF | 10 µF |
| Delay, squeeze | R394 | 22K | 15 | 22K | 22K |
| Delay, stretch | C246 | 10 µF | 15 | 10 µF | 10 µF |
| Delay, stretch | R396 | 12K | 15 | 12K | 12K |
| Delay, stretch | R525 | 100K | 15 | 100K | 100K |
| Delay, stretch | R526 | 100K | 15 | 100K | 100K |
| Delay, stretch | R528 | 12K | 15 | 12K | 12K |
| Delay, stretch | R527 | 3.3K | 15 | 3.3K | 3.3K |
| Delay, feedback | C255 | 1 µF | 15 | 1 µF | 1 µF |
| Delay, feedback | R533 | 33K | 15 | 33K | 33K |
| Delay, feedback | R541 | 120K | 15 | 120K | 120K |
| Delay, feedback | R536 | 100K | 15 | 100K | 100K |
| Delay, feedback | R534 | 100K | 15 | 100K | 100K |
| Delay, feedback | R539 | 100K | 15 | 100K | 100K |
| Delay, feedback | R517 | 15K | 15 | 15K | 15K |
| Delay, feedback | R516 | 10K | 15 | 10K | 10K |
| Delay, feedback | C244 | 1 µF | 15 | 1 µF | 1 µF |
| Delay, feedback | R520 | 1M | 15 | 1M | 1M |
| Delay, level | C254 | 1 µF | 15 | 1 µF | 1 µF |
| Delay, level | R540 | 33K | 15 | 33K | 33K |
| Delay, level | R524 | 33K | 15 | 33K | 33K |
| Delay, level | C258 | 0.1 µF | 15 | 0.1 µF | 0.1 µF |
| Delay, level | R544 | 1M | 15 | 1M | 1M |
| Delay, level | R531 | 220K | 15 | 220K | 220K |
| Delay, mixer | C249 | 1 µF | 15 | 1 µF | 1 µF |
| Delay, mixer | R522 | 220K | 15 | 220K | 220K |
| Delay, mixer | R529 | 220K | 15 | 220K | 220K |
| Chorus, buffer | C197 | 1 µF | 15 | 1 µF | 1 µF |
| Chorus, buffer | R412 | 220K | 15 | 220K | 220K |
| Chorus, buffer | R568 | 220K | 15 | 220K | 220K |
| Chorus, stretch | C306 | 10 µF | 15 | 10 µF | 10 µF |
| Chorus, stretch | R593 | 12K | 15 | 12K | 12K |
| Chorus, stretch | R469 | 100K | 15 | 100K | 100K |
| Chorus, stretch | C216 | 100 pF | 15 | 100 pF | 100 pF |
| Chorus, stretch | R463 | 100K | 15 | 100K | 100K |
| Chorus, stretch | R462 | 12K | 15 | 12K | 12K |
| Chorus, stretch | R461 | 3.3K | 15 | 3.3K | 3.3K |
| Chorus, feedback | C211 | 1 µF | 15 | 1 µF | 1 µF |
| Chorus, feedback | R437 | 33K | 15 | 3.3K | 3.3K |
| Chorus, feedback | R436 | 120K | 15 | 120K | 120K |
| Chorus, feedback | R427 | 100K | 15 | 100K | 100K |
| Chorus, feedback | R438 | 100K | 15 | 100K | 100K |
| Chorus, feedback | R443 | 100K | 15 | 100K | 100K |
| Chorus, feedback | R584 | 15K | 15 | 15K | 15K |
| Chorus, feedback | R583 | 10K | 15 | 10K | 10K |
| Chorus, feedback | C295 | 1 µF | 15 | 1 µF | 1 µF |
| Chorus, feedback | R590 | 1M | 15 | 1M | 1M |
| Chorus, level | C210 | 1 µF | 15 | 1 µF | 1 µF |
| Chorus, level | R444 | 33K | 15 | 33K | 33K |
| Chorus, level | R445 | 33K | 15 | 33K | 33K |
| Chorus, level | C200 | 0.1 µF | 15 | 0.1 µF | 0.1 µF |
| Chorus, level | R418 | 1M | 15 | 1M | 1M |
| Chorus, level | R420 | 220K | 15 | 220K | 220K |
| Chorus, mixer | C201 | 0.1 µF | 15 | 0.1 µF | 0.1 µF |
| Chorus, mixer | R415 | 220K | 15 | 220K | 220K |
| Chorus, mixer | R414 | 220K | 15 | 220K | 220K |
| Chorus, mixer | R413 | 100K | 15 | 100K | 100K |
| Chorus, mixer | C198 | 330 pF | 15 | 330 pF | 330 pF |
| Master volume | C196 | 1 µF | 15 | 1 µF | 1 µF |
| Master volume | R410 | 10K | 15 | 10K | 10K |
| Master volume | R38 | 22K | 15 | 22K | 22K |
| Master volume | R36 | 5.6K | 15 | 5.6K | 5.6K |
| OUTPUT | R37 | 1K | 15 and 14 | 1K | 1K |
| OUTPUT | C32 | 10 µF | 15 and 14 | 10 µF | 10 µF |
| OUTPUT | C31 | 10 µF | 15 and 14 | 10 µF | 10 µF |
| OUTPUT | R46 | 100K | 15 and 14 | 100K | 100K |
| LINE OUT | C19 | 0.0015 µF | 15 and 14 | 0.0015 µF | 0.0015 µF |
| LINE OUT | R18 | 27K | 15 and 14 | 27K | 27K |
| LINE OUT | R19 | 27K | 15 and 14 | 27K | 27K |
| LINE OUT | R17 | 5.6K | 15 and 14 | 5.6K | 5.6K |
| LINE OUT | C20 | 0.068 µF | 15 and 14 | 0.068 µF | 0.068 µF |
| LINE OUT | R11 | 47K | 15 and 14 | 47K | 47K |
| LINE OUT | C12 | 0.001 µF | 15 and 14 | 0.001 µF | 0.001 µF |
| LINE OUT | R8 | 22K | 15 and 14 | 22K | 22K |
| LINE OUT | C11 | 0.1 µF | 15 and 14 | 0.1 µF | 0.1 µF |
| LINE OUT | R7 | 22K | 15 and 14 | 22K | 22K |
| LINE OUT | C10 | 0.0047 µF | 15 and 14 | 0.0047 µF | 0.0047 µF |
| LINE OUT | R16 | 1K | 15 and 14 | 1K | 1K |
| LINE OUT | C21 | 10 µF | 15 and 14 | 10 µF | 10 µF |
| LINE OUT | C24 | 10 µF | 15 and 14 | 10 µF | 10 µF |
| LINE OUT | R15 | 100K | 15 and 14 | 100K | 100K |
| Delay, input filter | R382 | 10K | 15 | 10K | 10K |
| Delay, input filter | C184 | 0.0022 µF | 15 | 0.0022 µF | 0.0022 µF |
| Delay, input filter | R383 | 10K | 15 | 10K | 10K |
| Delay, input filter | C185 | 0.0012 µF | 15 | 0.0012 µF | 0.0012 µF |
| Delay, input filter | R384 | 10K | 15 | 10K | 10K |
| Delay, input filter | R503 | 10K | 15 | 10K | 10K |
| Delay, input filter | C238 | 0.0033 µF | 15 | 0.0033 µF | 0.0033 µF |
| Delay, input filter | R504 | 10K | 15 | 10K | 10K |
| Delay, input filter | C232 | 220 pF | 15 | 220 pF | 220 pF |
| Delay, input filter | R512 | 10K | 15 | 10K | 10K |
| Delay, input filter | R513 | 10K | 15 | 10K | 10K |
| Delay, input filter | C239 | 0.0082 µF | 15 | 0.0082 µF | 0.0082 µF |
| Delay, input filter | R514 | 10K | 15 | 10K | 10K |
| Delay, input filter | C240 | 100 pF | 15 | 100 pF | 100 pF |
| Delay, input filter | R515 | 10K | 15 | 10K | 10K |
| Delay, output filter | C237 | 1 µF | 15 | 1 µF | 1 µF |
| Delay, output filter | R511 | 330K | 15 | 330K | 330K |
| Delay, output filter | R510 | 10K | 15 | 10K | 10K |
| Delay, output filter | C236 | 0.0018 µF | 15 | 0.0018 µF | 0.0018 µF |
| Delay, output filter | R509 | 10K | 15 | 10K | 10K |
| Delay, output filter | C235 | 0.001 µF | 15 | 0.001 µF | 0.001 µF |
| Delay, output filter | R508 | 10K | 15 | 10K | 10K |
| Delay, output filter | R507 | 10K | 15 | 10K | 10K |
| Delay, output filter | C234 | 0.0047 µF | 15 | 0.0047 µF | 0.0047 µF |
| Delay, output filter | R506 | 10K | 15 | 10K | 10K |
| Delay, output filter | C233 | 150 pF | 15 | 150 pF | 150 pF |
| Delay, output filter | R505 | 10K | 15 | 10K | 10K |
| Chorus, output filter | C311 | 1 µF | 15 | 1 µF | 1 µF |
| Chorus, output filter | R600 | 330K | 15 | 330K | 330K |
| Chorus, output filter | R599 | 10K | 15 | 10K | 10K |
| Chorus, output filter | C310 | 0.0018 µF | 15 | 0.0018 µF | 0.0018 µF |
| Chorus, output filter | R598 | 10K | 15 | 10K | 10K |
| Chorus, output filter | C309 | 0.001 µF | 15 | 0.001 µF | 0.001 µF |
| Chorus, output filter | R597 | 10K | 15 | 10K | 10K |
| Chorus, output filter | R596 | 10K | 15 | 10K | 10K |
| Chorus, output filter | C308 | 0.0047 µF | 15 | 0.0047 µF | 0.0047 µF |
| Chorus, output filter | R595 | 10K | 15 | 10K | 10K |
| Chorus, output filter | C307 | 150 pF | 15 | 150 pF | 150 pF |
| Chorus, output filter | R594 | 10K | 15 | 10K | 10K |

`filter_input.cir` and `filter.cir` are one circuit on the board, cut at the output of op-amp 45b, which nothing after it
can move. The level detector starts there too, and it has to run while the filter is off.

C149, R307, R299, R305, R306, C145, C88, R154 and R155 are shared by both overdrive circuits and appear in both files.

`bypass.cir` is the wiring the sound still passes through while an effect is off. It is the same six times over, except that the
overdrive's last resistor is 1M, so the overdrive has `bypass_overdrive.cir`. The last parts of each are also at the end
of the effect's own circuit.

`converter_squeeze.cir` has the delay's parts. The chorus has the same values under other names: C296, R589, R587, C297,
R574, R591, C298, R578, R572, R570, R571, C283, D56, D57, C286, C290 and R579. In the same way
`tools/converter_input.cir` stands for both input filters. `chorus_stretch.cir`, `chorus_level.cir`, `chorus_mix.cir`, `master.cir`,
`output.cir` and `line_out.cir` have the left side's parts, and the right side's are the same.

## Entries that are not parts read from the schematic

| Entry | What it stands for | Source |
|---|---|---|
| `RQ26`, `RQ19`, `RQ33`, `RQ34`, `RQ10`, `RQ25`, `RQ` in the bypass | JFET switches Q26, Q19, Q33, Q34, Q10 and Q25, and Q11, Q24, Q32, Q35, Q38 and Q61, while they are on, 60 ohm | Typical on-resistance of a 2SK184GR (1 / 15 mS). Not critical: each sits in series with at least 10K |
| `RPC2`, `RPC3` | The light-controlled resistors in opto-isolators PC2 and PC3 (P1501) | Set by DRIVE. See `unit/UnitSettings.h` |
| `CD36`, `CD37` | Capacitance of zeners D36 and D37, 150 pF | Estimate. NEC does not publish it |
| `X4b` | Op-amp IC4b, µPC4570HA | Gain 100,000. Its output stops at 13.5 V either way: typical in NEC's data sheet, from ±15 V supplies. For ngspice also its 15 MHz and 7 V per microsecond |
| `X45a` to `X62b` in the filter | Op-amps IC45, 47, 48, 61, 62 and 63, µPC4570HA | As `X4b` |
| `X46a`, `X46b` | The two halves of IC46, M5207L, which open and close the filter. See `sweepGain` in `unit/Controls.cpp` | Mitsubishi datasheet |
| `DH1`, `DH2`, `DB1`, `DB2`, `PIN` model | What stops the output pins of IC46, the filter's gain chip: no pin of a chip can go past the ±15 V that feeds it by more than a diode's 0.7 V. Without them the model let these pins reach 900 V when the op-amp after them clipped, and the filter growled for seconds after the strings had stopped | **Estimate** of a general rule for chips. Not a part on the board |
| `X60a`, `X60b` | The two halves of IC60, M5241L: Q and SENS | As `X1` and `X2` below |
| `R64a`, `R64b` | IC64, a 4066 electronic switch that chooses UP or DOWN. 100 ohm while on | Typical. Not critical: in series with 2.2K and 47K |
| `D9`, `D10`, `RD9` | A pair of RD2.0ESB2 zeners back to back. Current passes one backwards and the other forwards, so the pair is written as one diode each way that does both (`Z20PAIR`), with 300 ohm. The same curve as separate zeners from 0.1 µA up | NEC's curve for one: 0.55 V at 1 µA, 1.13 V at 100 µA, 1.62 V at 1 mA |
| `X49` | IC49, µPC1252H2, the compressor's gain chip. See `logGain` in `unit/Controls.cpp` | NEC's data sheet |
| `X50a`, `X50b`, `X65a` | Op-amps IC50 and IC65, µPC4570HA. IC67a is worked out in `compressorCeiling` | As `X4b` |
| `X68` | One half of IC68, M5241L: ATTACK. The other half is not used | As `X1` below |
| `VCEILING` | The output of op-amp 67a, set by SUSTAIN | |
| `D30`, `D28`, `RD30` | A pair of MTZJ10B zeners back to back, written like `D9` and `D10`, with 10 ohm | A hard 10 V type |
| `D13`, `D14`, `D31`, `S133` model | 1SS133 diodes | Typical for a small silicon diode |
| `J12` | Q12, 2SK184GR, as `K184` | |
| `Q13`, `Q14`, `C2458` model | 2SC2458GR | Middle of the GR gain grade |
| `D24` with `RD24`, `D25` with `RD25` | 1SS188FM germanium diodes, with 20 ohm in series | Typical for the type |
| `VCUTOFF`, `RCUTOFF` | CUTOFF's control voltage, and the 4.7K in its line | Service notes, page 10 |
| `R258` in `filter.cir`, `R254` in `filter_envelope.cir` | The other half's resistor on the bias point that both share. It ends in a chip input, which sits at 0 V | |
| `tools/filter_rectifier.cir` | IC61a and IC62a with D22 and D23 (1SS133). The app multiplies by 5 instead, and `make_reference.py --check` proves the two agree | |
| `X53` | IC53, µPC1252H2, the distortion's gain chip. See `distortionChip` in `unit/Controls.cpp` | NEC's data sheet |
| `X54b` | Op-amp IC54b, µPC4570HA. IC54a is worked out in `distortionChip` | As `X4b` |
| `RVR6` | Trimmer VR6: 0.53 µA into op-amp 54b, set for -25 mV at its output | Service notes, page 9 |
| `D19`, `D18`, `RD19` | A pair of RD2.4ESB2 zeners back to back, written like `D9` and `D10`, with 300 ohm | NEC's curve for one: 0.73 V at 1 µA, 1.47 V at 100 µA, 2.06 V at 1 mA |
| `X56a`, `X56b` | The two halves of IC56, M5241L. See `distortionTone` in `unit/Controls.cpp` | As `X1` below |
| `RQ21`, `RQ36`, `RQ37` | JFET switches Q21, Q36 and Q37 while they are on, 60 ohm | As `RQ26` above |
| `X57a`, `X57b`, `X70b` to `X74b` | Op-amps IC57 and IC70 to IC74, µPC4570HA. IC75a and IC75b, which make the sweep, are worked out in `unit/PhaserSweep.cpp` | As `X4b` |
| `X58a`, `X58b` | The gain cells of IC58, NE572. See `noiseCellGain` in `unit/Controls.cpp` and `NoiseLevel` in `unit/PhaserSweep.cpp` | Signetics' data sheet |
| `R224`, `R228` | 22K each on the board, and 6.8K inside the chip | Signetics' data sheet |
| `V25` | The 2.5 V that the NE572 makes at pin 6. C112 with R223, and C177 with R357, keep it still | Signetics' data sheet |
| `D20`, `D21`, `RD20` | A pair of RD4.3JB2 zeners back to back, written like `D9` and `D10`, with 50 ohm | **Estimate**. NEC's curve for this type could not be had |
| `RI1` to `RI4`, `RF1` to `RF4` | The 68K resistors from each moving stage's input and output to its control input. The drawing gives values, not names | |
| `RG1` to `RG4` | The 560 ohm from there to ground | |
| `X59a` to `X59d` | The four stages of IC59, IR3109. See `phaserStage` in `unit/Controls.cpp` | Measured figures for the AS3109, its copy: 250 Hz with 240 pF, twice as high for every 19 mV |
| `X59e` to `X59h` | The followers inside IC59, as perfect ones | |
| `X72` | One half of IC72, M5241L: RESONANCE | As `X1` below |
| `Q39` | 2SC3378GR, as `C2458` | The same gain grade |
| `tools/phaser_level.cir`, `tools/phaser_sweep.cir` | The NE572's rectifier, and IC75 with IC76. The app works these out in `unit/PhaserSweep.cpp`. `make_reference.py` uses these files to check it | |
| `X1a` to `X3a`, `X77a`, `X77b`, `X79a`, `X79b`, `X81a`, `X84b`, `X92a` | Op-amps of the return amp, delay, chorus and outputs, µPC4570HA | As `X4b` |
| `X78a`, `X78b`, `X85` | The gain cells of IC78, IC93 and IC85, NE572 | As `X58a` above |
| `R394`, `R396`, `R593` in the circuits | 6.8K inside the chip added: 28.8K and 18.8K | Signetics' data sheet |
| `R388` in `converter_squeeze.cir` | R388 100K from trimmer VR8 (47K with R391 100K to +15 V), as one resistor of 120.4K to 2.5 V: the trimmer where the converter clips evenly | Service notes, page 9 |
| `D45`, `D46`, `RD45` | A pair of RD4.3JB2 zeners | As `D20` above |
| `VB`, `VE`, `VW` | What comes from the circuit before, as a second input | |
| `RQ46`, `RQ47`, `RQ48`, `RQ49` | JFET switches while they are on, 60 ohm. The app fades the sound that goes through them | As `RQ26` above |
| `X91a`, `X91b`, `X83a`, `X83b` | The halves of IC91 and IC83, M5241L. The right side's is in IC82. See `delayGains` and `chorusGains` in `unit/Controls.cpp` | As `X1` below |
| `R443` of 50K in `chorus_feedback.cir`, `R438` of 50K in `chorus_level.cir`; `R539`, `R534` in the delay's | The resistors of the other chips on the bias point that all share. They end in a chip input, which sits at 0 V | |
| `RVR10` | Trimmer VR10 at 7.2K of its 22K, just before the chorus howls. See `unit/UnitSettings.h` | Service notes, page 9 |
| `Q45`, `Q54`, and `Q40` to `Q60` in `tools/` | 2SC3378GR as `C2458`, and 2SA1335GR | As `Q39` above |
| `X80` | IC80, M5207L, with an overload at 1.15 mA. See `masterGain` in `unit/Controls.cpp` | Mitsubishi datasheet |
| `tools/converter_input.cir`, `tools/delay_output.cir`, `tools/chorus_output.cir` | The filters next to the converters. The app solves them ahead of time in `unit/ExactFilter.cpp`, and a test compares the two | |
| `tools/converter_level.cir` | The level detectors of IC78, IC93 and IC85. The app works them out in `unit/PhaserSweep.cpp` | Signetics' data sheet |
| `X86a` to `X90a` in the equalizer | Op-amps IC86, IC87 and IC90, µPC4570HA | As `X4b` |
| `X88a`, `X88b`, `X89a`, `X89b` | MID, HI, LO and OUT LEVEL: the halves of IC88 and IC89, M5241L. See `equalizerGains` in `unit/Controls.cpp`. They overload at 380 µA, as pin 5 has 1K | As `X1` below |
| `RQ62` | JFET switch Q62 while it is on, 60 ohm | As `RQ26` above |
| `R499` in `equalizer.cir`; `R488`, `R492`, `R496` in `equalizer_level.cir` | The resistors of the other file's chips on the bias point that all four share. They end in a chip input, which sits at 0 V | |
| `ROFF…`, one for each half of an M5241L | The small current that the chip adds to its own input: 8 µA with 1.5K at pin 5, 14.4 µA with 1K. Roland's resistors from ±15 V, such as R174, R164 and R166 in the overdrive, take most of it away | Mitsubishi datasheet, "output offset current vs. bias control resistance": 4.0 and 7.2 µA at half gain |
| `X1`, `X2` | The two halves of IC52, M5241L. Their gains come from TONE and the resistors R165 to R173, see `unit/Controls.cpp` | Mitsubishi datasheet, which also shows the two 30K resistors inside the chip that stage 1 missed |
| `VP`, `VM` | The +15 V and -15 V supplies | Service notes, pages 12 and 15 |
| `K184` model | 2SK184GR | Middle of Toshiba's published range |
| `A1335` model | 2SA1335GR | Middle of the GR gain grade |
| `D36` with `D36r`, `D37` with `D37r` | One zener each, as two ordinary diodes back to back: `RD47F` for the forward direction, `RD47R` for the soft reverse breakdown | NEC data sheet D13935EJ6V0DS00, figure 1. ngspice's own zener passes nothing until 77 mV of reverse voltage and then jumps to 11 nA, which no real diode does and which upset the quiet harmonics |
