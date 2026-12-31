# LinacLab Desktop verification

The native build ran on Apple Silicon, macOS 27.2.1 and Qt 6.12.0. All four CTest suites passed. These checks establish software behavior for the cases listed. They do not establish complete physical accuracy or equivalence to GenLinWin.

| Check | Evidence |
| --- | --- |
| RF trajectory and synthesis | [synthesis.cpp](tests/synthesis.cpp) tests 13 archived model outputs, automatic and fixed RF settings, phase conversion, seeded error sequences, failed trials and cancellation. |
| Optics and optimization | [optics.cpp](tests/optics.cpp) checks doublets, triplets, FODO, solenoids, matching, initial Twiss and coupling. The three archived scans reproduced their winners at trials 31/256, 22/64 and 12/20. The local count search and linked axes have separate checks. |
| Files | [io.cpp](tests/io.cpp) exercises analytic field and binary and ASCII EDZ exchange, map data and program CSV, numeric edits and both gap conventions, lattice export and replay and rejected invalid input. |
| Desktop | [tests.cpp](ui/tests.cpp) drives the Qt controls and background solver. It exercises navigation, changing lattice family, tab movement, add, duplicate, remove, undo, redo, live diagram update, both themes, large type, stale export blocking, enabling and disabling optics, comparison, optimization, errors, conversion, scan and cancellation. |
| Analysis views | Native controls for plots, tables and diagnostics rendered. Additional development checks covered zoom, limits, trace export to PNG, SVG and PDF, data selection, TSV and PDF printing. No physical printer was used. |
| Deployment | The self-test ran on a copy extracted from the release ZIP with a restricted environment. A loader trace showed no libraries from Homebrew or the development build. macOS verified the ad hoc signature. The Cocoa test renders the widgets in a separate temporary test window. |

## Example result

The two-section H⁻ example reaches 350 MeV with 51 RF cavities across 21 periods. The calculation gives 97.233549 m total length, 312.833 kW peak beam loading and 15.004742 mm minimum clearance with the default four-sigma envelope. The plots show rms beam size in each plane. The minimum clearance has a different definition from the plotted rms radii.

All 13 analytic example designs ran with transverse optics enabled. The exported ZIPs passed integrity checks. Reopening each lattice with its EDZ maps preserved the cavity count. The largest absolute difference in final energy was 8.89 × 10⁻⁶ MeV on the 76-cavity ion example. See [all round trips](tests/deck-roundtrips.csv). Original project JSON retains double precision. The EDZ representation uses single-precision field samples.

The port was additionally compared to the earlier LinacLab solver in 20 cases including a public fixed-drive lattice. The largest relative change in exit energy was below 7 × 10⁻¹⁶ on this machine. Floating-point tolerances and library differences can affect the last digits on other platforms.

## Cavity profiles and transition scans

All 3,275 automatic profile samples from the 13 example designs matched the previous Mac executable for β, transit time factor, voltage and E₀T. A uniform 1D map has an independent analytic check, including two transit nulls. The preview tests cover custom spacing, endpoints, cancellation, invalid inputs, changing sections, undo, table navigation and the combined plot.

The [combined grid](resources/examples/counts-beta-grid.json) on the 350 MeV example had 36 feasible trials out of 180. Both fewest cavities and shortest length selected trial 76 with 20 and 22 installed cavities, 87.430975 m, and 386.999596 kW peak beam loading. Requested transition β values of 0.520 and 0.525 reached the same period boundary at 165.592562 MeV, β = 0.52657749. Reopening the selected project and running the solver reproduced the same energy, length, cavities, periods and optics. The peak beam loading leaves less than 1 W of headroom below the configured 387 kW cap. This is an example of numerical ranking with no hardware reserve imposed.

## Synthetic field maps and lattice studies

The [Orion generator](examples/Orion/generate.cpp) constructs five signed axial profiles using 24 intervals per cell. It generates the baseline, two scan grids and the two selected projects. Building the `orion_example` target and running `build/orion_example --check examples/Orion` compares all five documents against a fresh calculation. The [study guide](examples/Orion/README.md) gives the formula, inputs, results and reproducibility commands.

The desktop test starts from a 76-cavity design. It runs the 150-trial pattern search and the 27-trial count search, then checks the winners against the saved projects. Trial 33 in the pattern search has 70 cavities, 37 periods and 18 modules. Trial 22 in the count search has 72 cavities, 37 periods and 18 modules. Both reach 174 MeV.

The file tests export and replay all three lattices. They compare the energy, length, section and cavity sequence, and the horizontal, vertical and longitudinal phase advances per metre. Single-precision field storage introduces small numerical differences. The largest observed final energy difference across these three replays on this Mac was 8.06 × 10⁻⁷ MeV.

The Qt tests switch between periods, modules, a repeating pattern, full sections and the entire linac. They check row selection, installed counts, variable period lengths, phase units, preservation of undo history, cancellation and invalidation of stale results.

## Blank design and manual scan

The desktop regression checks that launch has no project or grid. It cancels an empty form, opens a solved Orion design, and confirms that cancelling a new project preserves the design and results. It tests missing beam entries and a target below injection energy. The successful path fills the four setup pages and constructs the [first lesson](lessons/first-linac/README.md) without an example. The test then adds a variable, selects the Injector section and cavities per module, enters four candidate values and ranks them by length.

The 10 to 30 MeV baseline has 16 cavities in eight periods and a length of 13.082163 m. Trial 3 has 18 cavities in six periods and a length of 12.544934 m. The lesson reopens the saved winner and runs it again. The batch replay checks the exported designs without the interface. These tests verify consistency within the model. They do not establish agreement with measured beam data.

## Outstanding qualification

* Validate new automatic RF choices, boundary behavior and transverse maps against independent accelerator calculations and paired reference outputs. Replaying a fixed solution tests a different question.
* Test new field shapes with measured or independently simulated maps. Unequal analytic tube radii use an approximation.
* Confirm receiving software conventions before running exported TraceWin-style decks. Replays here used LinacLab.
* Verify a Windows release on a Windows x64 machine. The packaged Mac application has only been exercised on this Mac. Wider distribution still needs release engineering, including identity signing, notarization and a review of the chosen dependency kit.
