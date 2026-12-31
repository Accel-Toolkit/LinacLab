# LinacLab user and reference manual

**Desktop 0.8.0 · C++17 and Qt 6 · Research preview**

LinacLab designs independently phased RF linacs. Start with a beam and energy targets, construct one focusing period per section or a repeating sequence, then calculate the installed hardware. A search can vary the section transitions, cavity geometry, packing and RF settings. The optional transverse model predicts linear transport for a centered beam without space charge.

[First design from scratch](../../lessons/first-linac/README.md) · [Orion field maps and searches](../../examples/Orion/README.md) · [Video with captions](https://github.com/Accel-Toolkit/LinacLab/releases/download/v0.8.0/LinacLab-first-design.mp4) · [Verification](../../VALIDATION.md)

![Five sections in the optimized Orion linac](../media/structure.png)

## Choose a starting point

| Your goal | Go directly to |
| --- | --- |
| Install the desktop or compile from source | [Build options and keyboard controls](desktop.md) |
| Make the first machine with no presets | [A 10–30 MeV proton linac](../../lessons/first-linac/README.md) |
| Add or remove cavities within a section | [Counts, grouping and repeating patterns](beam-and-lattice.md#change-the-number-of-cavities-in-one-section) |
| Change the display from one period to the entire linac | [Schematic views](beam-and-lattice.md#inspect-the-schematic) |
| Set a maximum gradient without entering a surface field | [RF limits](rf.md#set-gradient-and-operating-limits) |
| Inspect transit time factor before a full run | [Velocity grid, maximum and export](rf.md#transit-time-factor) |
| Search for a transition β and cavity count | [Family transitions](optimization.md#optimize-the-transition-between-cavity-families) |
| Explain oscillating phase advances | [Same baseline in both units](results.md#read-phase-advance-in-both-units) |
| Import a native file or reproduce a run on the command line | [File formats, conversion and batch commands](files.md) |
| Establish what has been verified | [Comparison, scope and independent checks](comparison.md) |

## Reference chapters

1. [Installation and the desktop](desktop.md) covers the four setup pages, saving, run status, preferences, shortcuts and troubleshooting.
2. [Beam, sections and optics](beam-and-lattice.md) covers units, lattice families, layout, matching, clearance and transport equations.
3. [RF fields, phase and power](rf.md) covers analytical models, maps, field calibration, integration, phase laws, programs, transit curves and RF limits.
4. [Optimization and RF studies](optimization.md) covers 43 search parameters, eight rankings, linked axes, component costs, trial rejection, RF studies and phase conversion.
5. [Results and plots](results.md) covers 21 plot presets, data tables, zoom, export and diagnostics.
6. [File formats and command line](files.md) covers JSON, field files, program inputs, native conversion, fixed lattice replay and output schemas.
7. [GenLinWin topics and verification limits](comparison.md) maps CEA’s published topics to the relevant LinacLab controls and gives a procedure for independent comparison.

## Reproduce the examples

| Design | Exit energy | Cavities | Periods | Length |
| --- | ---: | ---: | ---: | ---: |
| [First design](../../lessons/first-linac/First%20proton%20linac.json) | 30 MeV | 16 | 8 | 13.082 m |
| [First design, shortest trial](../../lessons/first-linac/First%20proton%20linac%20-%20optimized.json) | 30 MeV | 18 | 6 | 12.545 m |
| [Orion baseline](../../examples/Orion/Orion.json) | 174 MeV | 76 | 40 | 54.206 m |
| [Orion pattern search](../../examples/Orion/Orion%20optimized.json) | 174 MeV | 70 | 37 | 49.553 m |
| [Orion count search](../../examples/Orion/Orion%20alternate.json) | 174 MeV | 72 | 37 | 50.313 m |

The first example illustrates why the shortest layout can have extra cavities. Orion shows how moving a cavity between periods can change aperture clearance at the same overall length. Reopen the baseline for each search.

**Model boundary.** These are synthetic examples for learning and preliminary design. Independently verify the RF solution, transverse dynamics, engineering margins and any exported lattice for the intended use. The [validation record](../../VALIDATION.md) separates software checks from outstanding qualification.
