# LinacLab Desktop 0.8.0

A native C++17 and Qt 6 desktop application for independently phased linacs. All calculations run locally. The GUI, solver, optimizers, image and data exports, and batch interface are compiled together. No Python, server or browser is required.

[Full user and reference manual](docs/manual/README.md) · [Plot index](docs/manual/results.md#plot-reference) · [Command-line reference](docs/manual/files.md#command-line-reference)

## Create your first design

Open **LinacLab.app** on Apple Silicon. The supplied build targets macOS 27.2 or later to match its bundled libraries. It uses a local ad hoc signature. It has no Developer ID signature or Apple notarization. macOS may flag downloaded copies. Build from the included source when a different platform or distribution channel is required.

Click **New project** to begin with **0 sections**. The [first lesson](lessons/first-linac/README.md) lists each value for a 10 to 30 MeV proton linac. No template or existing project is needed.

1. Enter a name, rest energy, charge, kinetic energy, current and tracking settings. Click **Add first section**.
2. Set a section name and exit energy. Describe the analytic cavity by frequency, geometric β, gradient, cells, RF mode and tube geometry.
3. Select the lattice and specify the module layout, distances and external magnet settings. The dialog uses millimetres.
4. Enter the phase ramp, end condition, field controls and operating limits. Click **Create project**, inspect the period in **Sections** and save the design. Use **Back** to review entries or **Cancel** to keep the original project.

The **Optimization → Parameter grid** workspace starts empty for a new project. Choose **Add variable**, select a section and parameter, type comma-separated candidates, then choose a ranking. Export the grid separately to reuse it.

To work with an existing file, select **Open project or deck…**. The **Examples** menu also includes a 350 MeV H⁻ linac and the five-section [Orion study](examples/Orion/README.md). The default theme is dark. The **Aa** selector changes the interface text from 14 through 22 pixels. The theme, text size, window geometry and recent file list persist locally.

**Run design** calculates the open design once and switches to Results. The title shows the project’s section count. A strip below the tabs identifies each calculation by number, shows elapsed time and keeps the finish time visible. The number restarts when you open a project. Editing the design marks old results as out of date. For a search, use **Optimization → Parameter grid → Run scan**. Progress shows how many cases have been checked. **Cancel** keeps the prior result.

| Workspace | Controls |
| --- | --- |
| Beam | Reference particle, kinetic and rest energy, current, normalized emittances, input Twiss, envelope multiplier, longitudinal phase convention and step count |
| Sections | Drag section tabs or use the Edit menu to move sections. Target energies remain in position. Review transition conditions after a move. Pick doublet, triplet, FODO or solenoid focusing. Click the drawing to reach magnet, drift or RF settings. |
| RF & fields | Analytic cavities, drift tubes, 1D field maps, phase laws, continuity, power limits, surface fields, loaded Q, CSV input programs and a table editor |
| Optimization | Independent and linked axes, ranking and cost inputs, four-family comparison, mixed lattices, local cavity counts, field-error trials and phase conversion |
| Results | Envelope and RF plots, selectable axes and traces, zoom, numerical scales, print and plot export, tables, notes, warnings, export bundle |

The drawing shows a longitudinal ruler. Transverse dimensions, colors and RF cell outlines are illustrative. Section ordering and repeated lattice templates define the geometry. The editor does not support arbitrary placement of individual magnets.

**File → Examples** offers 16 projects, including the Orion baseline and both search winners. **Save project** writes a version 1 JSON file including loaded maps. Save scan grids separately from the Optimization tab. A successful optimization applies the selected design. Use Undo to return to your previous inputs. A stale result is marked and export is disabled until the current inputs have results.

## Change the schematic view

In **Sections**, use the **View** tabs directly above the drawing.

| View | What the drawing includes |
| --- | --- |
| Period | One focusing period in the selected section |
| Cryomodule | One cold assembly, including its internal focusing elements |
| Full cycle | One repeating cavity pattern, when defined |
| Full section | Every installed module, external magnet and tail in the selected section |
| Entire structure | All sections from the linac entrance to its exit, with the total inventory and modeled length |

Use the number selector to inspect a specific period or module. Moving from **Period** to **Cryomodule** opens the containing module, or the first module when the period includes several. Switching back selects the first period in that module.

**Entire structure** uses one distance scale across the top. Each row underneath expands one section to fit and shows its entrance and exit positions in metres. Click a row to open **Full section**, or focus the drawing and use Up, Down and Return. The section tabs select which section to inspect when switching back to a detail view.

When an installed count is unknown, choosing **Full section** or **Entire structure** runs the current design in place. Input edits invalidate old automatic counts. Switching views preserves the project settings and undo history.

Orion’s Capture section opens in **Cryomodule** view with four cavities and four solenoids. Choose **Period** to see one cavity and its solenoid. Before a run, period and module selectors cover the repeating layout. After calculation they cover installed units. The ruler starts at the selected view's entrance. Cavity numbering starts at the section entrance.

## Configure a repeating cavity layout

Open **File → Examples → Orion · 174 MeV proton linac** and choose **Sections → Bridge → Structure**. Use `1-2-1` under **Cavities / period** for one cavity after the first solenoid, two after the second and one after the third. Select **Full cycle** or one of the three periods above the schematic. A single number restores a uniform layout. A pattern supports 1–16 successive periods with 1–16 cavities each. With external focusing, each step sets the count per module. Modules within a period use the same count.

**Periods / module** groups internal focusing periods in a cryomodule. **Period multiple** controls allowed stopping points. Choose the full cycle to end on a pattern boundary. The multiple must be divisible by the grouping. **Trim last** adjusts the final period when possible. If an earlier period in the last required group already reaches the target, the solver reduces all drives in that group together and rechecks its constraints.

In **Optimization → Parameter grid**, choose **Cavity pattern** and enter alternatives such as `1-2-1, 1-1-2, 2-1-1`. The dots in the field open a larger editor with one layout per line. The [Orion presets](examples/Orion/README.md#run-the-study) search 150 cavity patterns or 27 combinations of cavity counts. Start each scan from the baseline project. The quick length search leaves explicitly patterned sections fixed.

## Inspect phase advance

Use **Results → Phase advance** or **View → Phase advance per period** (⌘⇧P) and **Phase advance per metre** (⌘⇧M). The shortcuts calculate the current design when needed. The horizontal axis starts at period midpoints. Choose **Index** for period number. Toggle X, Y and longitudinal Z independently. Matched transverse phases often coincide. Solenoids use the Larmor-frame focusing map. Each local phase is calculated from the corresponding linear period map and divided by that period's own length for °/m. Section tails are excluded. These are local phase advances, separate from the synchronous RF phase.

Use **RF & fields → Program** to specify transverse targets in either degrees per period (`transverse_deg`) or degrees per metre (`transverse_deg_m`). The latter is multiplied by each period length during matching. The longitudinal column remains `advance_deg_m`. The period CSV includes the computed phase in both units. Projects with a `cavity_pattern` array or a per-metre transverse program require 0.7.0 or later.

**Export design** writes a ZIP containing project and result JSON, a TraceWin-style deck, EDZ maps, axial tables, period geometry and numerical tables. Extract the entire folder before reopening the deck so its adjacent maps can be found. Use the JSON project to resume design. A deck replays explicit solved settings. The importer preserves the saved integration resolution for desktop decks and uses four substeps for older unannotated resolutions. Binary EDZ samples use single precision.

**Shortcuts** include Command on Mac or Control on Windows with 1–5 for workspaces, Return to run, S to save, E to export, Z to undo, plus or minus to scale the text, and 0 to reset it. F1 opens the quick guide.

## Preview a cavity before tracking

Choose **RF & fields → Transit time factor** or press **⌘T**. Select the section at the top. The preview uses the current section's analytic field or imported 1D map. Changing a cavity input edits the project and can be undone. Voltage and E₀T use the field at unit drive. For a map, the measured or simulated amplitude in the file supplies that field. The operating values in a solved design also depend on the drive and on beam acceleration.

**Auto** uses the solver's standard velocity sweep from 0.3 βg to min(1, 2 βg), including geometric β and a refined peak when possible. For a custom sweep edit any of the three grid entries. The graph reports the largest sampled value within that interval. Both endpoints are included, so the last step can be shorter. A grid can have up to 4,097 samples. The grid carries across sections until you choose Auto or load a project. It only affects this preview.

Use **Table** to inspect samples and **Export** to save the data or plot. After running a design, choose **Results → Plots → Transit time factor → All sections** to compare the default curves. Choose one section to overlay another quantity.

## Optimize cavity count and transition velocity

Open **File → Examples → 350 MeV H-minus with lower peak beam loading**, then select **Optimization → Parameter grid → Presets → Cavity counts and β • 180 trials**. The editable grid varies the first cavity family's geometric β, the requested transition β, and cavities per module in each section. **Fewest cavities** minimizes the total number of installed RF cavities. Ties use length, then trial order. Choose **Run scan** to apply the best feasible combination. **⌘Z** restores the prior design.

Under **Results → Data tables → Design candidates**, compare requested and actual transition β. Whole periods can carry the beam beyond the requested boundary. The exit energy target remains fixed. A grid tests at most 512 combinations after linking. It cannot certify a global optimum. **Optimization → Lattice & counts → Optimize counts** searches nearby counts and prioritizes shortest length. With more than two sections the local search varies one section at a time.

## Verification and limitations

Use for exploratory work. The solver models on-axis longitudinal motion and linear transverse transport. Space charge, full multiparticle tracking, and measured 3D field effects are outside this model. Verify hardware constraints independently. This is an independent implementation. The original program's automatic field selection, native cost and phase rules and matched optics have not been shown equivalent. Native GenLinWin conversion supports the observed analytic type 1 doublet subset. Always review imported assumptions and gap conventions. Native numeric edits are saved to a separate copy.

See [test results](VALIDATION.md), [first design lesson](lessons/first-linac/README.md), [Windows instructions](Windows.md), and the [third-party notices](notices/COMPONENTS.txt).

## License

LinacLab is licensed under the [GNU GPL version 3 or later](LICENSE) (`GPL-3.0-or-later`) and comes without warranty. Builds from this source tree include **Help → License** for offline reading.

## Build and test

Install CMake 3.21 or newer, a C++17 compiler and Qt 6.5 or newer with Widgets, Core, Concurrent, Svg and PrintSupport. The local build used Qt 6.12.0. For macOS with Homebrew Qt, run these commands from this folder.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$(brew --prefix)" -DQt6Svg_DIR="$(brew --prefix qtsvg)/lib/cmake/Qt6Svg"
cmake --build build --parallel 6
ctest --test-dir build --output-on-failure
open build/LinacLab.app
```

To build and package a macOS release in a fresh directory use `./macos.sh ./release`. The script runs the tests, deploys the platform plugins and libraries, checks dependencies, signs the bundle locally and tests it with a restricted environment before archiving it. The notices in the source package describe the original Apple Silicon build. Update them when changing the bundled dependencies. For a Windows x64 package, use [windows.ps1](windows.ps1) with a matching MSVC Qt kit. Qt provides [macOS deployment guidance](https://doc.qt.io/qt-6/macos-deployment.html) and [Windows deployment guidance](https://doc.qt.io/qt-6/windows-deployment.html).

## Batch execution

On macOS, use the executable inside the application. On Windows, invoke LinacLab.exe with the same arguments. Output paths follow the inputs.

```sh
app=build/LinacLab.app/Contents/MacOS/LinacLab
"$app" --run resources/examples/balanced-power.json results.json design.zip
"$app" --scan resources/examples/balance.json resources/examples/strict-grid.json winner.json winner.zip
"$app" --replay extracted/lattice.dat replay.json
QT_QPA_PLATFORM=offscreen "$app" --smoke
QT_QPA_PLATFORM=offscreen "$app" --capture previews
```
