# Installation and the desktop

[Manual](README.md) · [First design](../../lessons/first-linac/README.md) · [Files and command line](files.md)

## Choose a build

LinacLab 0.8.0 uses C++17, CMake 3.21 or later and Qt 6.5 or later. Install Qt Core, Widgets, Concurrent, Svg and PrintSupport for the same compiler and CPU architecture. The desktop and command-line solver share one executable. Numerical runs are local. The program needs no server or account.

### macOS

The [0.8.0 release](https://github.com/Accel-Toolkit/LinacLab/releases/tag/v0.8.0) includes an Apple Silicon build targeting macOS 27.2 or later. Extract the ZIP. Keep the entire app bundle together. The app has a local ad hoc signature. Gatekeeper can prevent a downloaded copy from opening.

Apple’s [notarization service](https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution) checks developer-signed distribution builds for known malicious components and signature problems. An accepted submission receives a ticket that Gatekeeper can check. This process makes no assessment of the numerical model. A local source build needs no submission to Apple. See [Apple’s guidance on downloaded apps](https://support.apple.com/en-us/102445).

For a source build, install the Apple command-line developer tools and Homebrew. From the extracted source root, use this recipe.

```sh
brew install cmake qtbase qtsvg
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$(brew --prefix)" \
  -DQt6Svg_DIR="$(brew --prefix qtsvg)/lib/cmake/Qt6Svg"
cmake --build build --parallel 3
ctest --test-dir build --output-on-failure --no-tests=error
open build/LinacLab.app
```

For local packaging choose a fresh output directory and run `./macos.sh ./dist-local ./build-local`. This tests the source, deploys Qt, applies ad hoc signatures, tests the staged app and makes a ZIP. The script requires `qtpaths` and the deployment tools from the same Qt installation. A release made with a different kit needs a fresh dependency inventory.

### Linux

Use the distribution’s native compiler and Qt development packages if they meet the version requirements. The Ubuntu 26.04 build recipe uses the following packages. For a separate Qt installation add `-DCMAKE_PREFIX_PATH=/absolute/path/to/your/Qt/kit` to the configure command. Use a fresh build directory when switching kits.

```sh
sudo apt-get update
sudo apt-get install build-essential cmake qt6-base-dev qt6-svg-dev qt6-qpa-plugins fonts-dejavu-core
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 3
ctest --test-dir build --output-on-failure --no-tests=error
./build/LinacLab
```

The last command needs a graphical session. The batch commands use Qt Core and can run without a display. The desktop regression uses Qt’s offscreen plugin. See the [build workflow](../../.github/workflows/verify.yml) for the exact tested jobs and [run history](https://github.com/Accel-Toolkit/LinacLab/actions/workflows/verify.yml) for their status. There is no packaged Linux installer.

### Windows

Use [the Windows build instructions](../../Windows.md). Match an x64 MSVC Qt kit with the compiler and redistributable runtime. On multi-configuration generators, select Release explicitly with `cmake --build build --config Release` and `ctest --test-dir build -C Release --output-on-failure`. The application needs its Qt DLLs and platform plugins. Windows compilation and distribution remain unverified.

### Confirm a build

Expect four tests covering desktop interaction, optics and search, exchange and RF synthesis. Build the optional `orion_example` target and [regenerate the sample projects](../../examples/Orion/README.md#rebuild-all-five-json-files) for another check. Record the source revision, Qt version, compiler, architecture and failed test name if reporting a problem.

## Create the first project

The welcome page offers **New project**, file selection and examples. Begin with **New project** for a blank design. Nothing runs until you request a calculation or a schematic that needs installed counts. The [illustrated first lesson](../../lessons/first-linac/README.md) supplies each input and the expected output.

![Start from zero sections and enter the reference beam](../../lessons/first-linac/images/02-empty.png)

| Setup page | What to enter | Check before continuing |
| --- | --- | --- |
| 01 Beam | Rest energy and signed charge, injection energy, current, transverse model, emittances and tracking | Use per-particle values. Select Off if no transverse inputs are available. |
| 02 Section | Section name, exit target, RF frequency, geometric β, cells, gradient and cavity geometry | The target must exceed injection energy. A geometric β refers to cavity geometry. |
| 03 Lattice | Focusing type, counts, spacings, magnet size, aperture and strengths or matching controls | FODO has two RF groups. Check the actual inventory in **Sections**. |
| 04 Phase and limits | Initial and final phase, step, ending rule, drive mode, scale, beam loading cap and maximum longitudinal advance | Trimming and balancing require automatic drive selection. |

Use **Back** to correct earlier pages. **Cancel** leaves the previous project in place. After creating the first section, review the drawing. Use **Save project as…** and keep a baseline before a scan. Choose **Run design**. The lesson baseline has eight periods, sixteen cavities and 30 MeV exit energy.

## Navigate the application

| Workspace | First action | Reference |
| --- | --- | --- |
| Beam | Confirm injection, charge sign, emittances, phase model and integration resolution | [Beam inputs](beam-and-lattice.md#set-the-beam) |
| Sections | Select a family and a view. Click a schematic component to reach its controls. | [Lattice editor](beam-and-lattice.md#inspect-the-schematic) |
| RF & fields | Inspect the active section’s field, transit curve and operating limits | [RF reference](rf.md) |
| Optimization | Decide which settings can vary, select the objective and save the grid | [Search and ranking](optimization.md) |
| Results | Read Checks, then examine plots and tables before exporting | [Result reference](results.md) |

**File** opens projects, examples and imports. **Open recent** keeps at most ten paths. Missing files appear disabled. **Clear recent list** forgets the paths while leaving files intact. The application remembers theme, window geometry and text size locally. Use **Aa** for 14–22 px text, with 16 px as the initial size. The theme button switches between dark and light.

**Edit** manages project history, sections, fixed replay controls and advanced JSON. Undo retains up to 60 project changes in the current session. A new project clears the history. Adding a section appends a suggested design, while duplication inserts a copy after the current section. Reordering preserves energy targets at their positions. Recheck programs, phase carry and grid indices after a move.

**Design** launches a run, compares focusing families, searches cavity counts or converts the phase convention. Review the [difference between these operations](optimization.md#lattice-and-count-shortcuts) first. **Help** contains Quick start, the license and version and Qt information.

## Follow a calculation

The strip below the tabs identifies the operation and its run number. A search reports completed trials, total trials and elapsed time. On completion, the strip shows its finish time. Closing a busy window requests cancellation and waits for the calculation to finish. If a calculation fails or you cancel it, the prior result can remain visible. Confirm the operation name and status before reading the curves.

A successful optimization can apply a different project. Save the winner separately, export the result bundle and use **Undo project change** to return to the inputs. Export the search grid independently. A new blank design starts with an empty grid. Examples can supply a preset, and a grid may persist when switching projects. Always check the current section numbers and ranking before **Run scan**.

## Keyboard reference

Use Command for **Mod** on macOS and Control on a typical Windows or Linux desktop. Standard file and editing shortcuts can follow the platform’s key bindings. The menus show the active assignments.

| Action | Shortcut |
| --- | --- |
| New, open, save, save as | Mod+N, Mod+O, Mod+S, Mod+Shift+S |
| Export design bundle | Mod+E |
| Undo, redo | Mod+Z, platform Redo shortcut |
| Add or duplicate section | Mod+Shift+N, Mod+D |
| Move section left or right | Option or Alt with Left or Right |
| Beam through Results | Mod+1 through Mod+5 |
| Transit time factor | Mod+T |
| Phase per period, phase per metre | Mod+Shift+P, Mod+Shift+M |
| Larger, smaller or reset text | Mod+Plus, Mod+Minus, Mod+0 |
| Switch theme | Mod+Shift+L |
| Run design | Mod+Return |
| Quick start | F1 |

For point selection, zoom and copying plotted rows, see [plot controls](results.md#inspect-zoom-and-export).

## When a run does not work

| Symptom | First check |
| --- | --- |
| CMake cannot find Qt or Qt Svg | Check the kit’s version and architecture, the prefix and the directory containing `Qt6SvgConfig.cmake`. Configure in a new directory. |
| Qt cannot initialize a platform plugin | Keep the app bundle or deployment folder intact. Check for a plugin from a different Qt kit. A headless process can run the batch interface. |
| A value reverts after editing | Enter a finite number using the units beside the field, then leave the editor. Look at the status text and the chapter’s input range. |
| Schematic shows one cavity | Check **Period** versus **Cryomodule**, then inspect the installed count under **Full section**. |
| Design has no envelope | Enable transverse optics, review the initial beam and magnet settings, then run again. |
| Export is unavailable | Finish or cancel the active job. Recalculate if inputs changed or the previous attempt failed. |
| A deck opens with locked settings | Preserve a replay copy. Use **Edit → Release replay settings…** for an automatic redesign. |
| A grid fails on every candidate | Run the baseline, reduce the scan to one valid point, then reintroduce constraints and variables one at a time. |

[Desktop implementation](../../ui/window.cpp) · [New project form](../../ui/newproject.cpp) · [Run controls](../../ui/tasks.cpp) · [Reporting an issue](../../CONTRIBUTING.md)
