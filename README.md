<p align="center">
  <img src="docs/media/hero.png" width="100%" alt="LinacLab · Design and optimize RF linear accelerators · Accel-Toolkit">
</p>

<p align="center">
  <a href="https://github.com/Accel-Toolkit/LinacLab/releases/tag/v0.8.0"><strong>Get the 0.8.0 preview</strong></a> &nbsp; · &nbsp;
  <a href="https://github.com/Accel-Toolkit/LinacLab/releases/download/v0.8.0/LinacLab-first-design.mp4"><strong>Watch the tutorial</strong></a> &nbsp; · &nbsp;
  <a href="lessons/first-linac/README.md">First design</a> &nbsp; · &nbsp;
  <a href="docs/manual/README.md"><strong>User manual</strong></a> &nbsp; · &nbsp;
  <a href="VALIDATION.md">Verification</a> &nbsp; · &nbsp;
  <a href="#license">GPLv3+</a>
</p>

**LinacLab** is a native C++17 and Qt 6 workbench for designing independently phased linear accelerators. Build a focusing period, choose an analytic cavity or import an axial field map, then see how much hardware it takes to reach the target energy. The desktop app and command line share the same solver. Calculations run locally.

[![Orion optimized layout with five sections, 18 cryomodules, 37 periods and 70 cavities](docs/media/structure.png)](examples/Orion/README.md)

*The [Orion study](examples/Orion/README.md) follows a proton beam from 10 to 174 MeV. A search across 150 layouts reduced the cavity count from 76 to 70 and the modeled length from 54.206 to 49.553 m. Select any row in the schematic to inspect that section.*

## User and reference manual

[**Read online**](docs/manual/README.md) &nbsp; · &nbsp; [Download the searchable offline manual](https://github.com/Accel-Toolkit/LinacLab/releases/download/v0.8.0/LinacLab-Manual.html) &nbsp; · &nbsp; [Quick desktop guide](GUIDE.md)

Find [beam and section settings](docs/manual/beam-and-lattice.md), [RF limits and calibration](docs/manual/rf.md), [optimization parameters](docs/manual/optimization.md#parameter-reference), [plots and tables](docs/manual/results.md) and [file exchange](docs/manual/files.md). Coming from GenLinWin? Start with the [topic comparison and conversion limits](docs/manual/comparison.md).

## Get a first result

1. **Install.** [Compile from source](docs/manual/desktop.md#choose-a-build) or download the [Apple Silicon app](https://github.com/Accel-Toolkit/LinacLab/releases/download/v0.8.0/LinacLab-macOS-arm64.zip), extract the ZIP and open **LinacLab.app**. This build targets **macOS 27.2 or later** and uses a local ad hoc signature. It is unnotarized.
2. **Create your first project.** Click **New project**. The form opens with **0 sections**. Follow the [field-by-field instructions](lessons/first-linac/README.md) to define a proton beam, add a two-cell cavity, place a doublet and set the RF limits. Save the project and click **Run design**. Expect **30 MeV**, **16 cavities** and **13.082 m**.
3. **Explore.** Under **Results**, choose **Phase advance** to compare degrees per period and per metre. Open **Data tables** to inspect the underlying values. **Checks** lists warnings and model notes.

> [!IMPORTANT]
> Use these results for exploratory design. The model combines on-axis RF tracking with optional linear transverse optics. Current affects beam loading. Space charge and multiparticle evolution are outside this model. A feasible scan entry still needs independent beam-dynamics and engineering checks.

## Your first design and optimization

[![Play the 10 minute 45 second tutorial on building and optimizing a proton linac](docs/media/lesson-cover.png)](https://github.com/Accel-Toolkit/LinacLab/releases/download/v0.8.0/LinacLab-first-design.mp4)

**[Download the video · 1080p](https://github.com/Accel-Toolkit/LinacLab/releases/download/v0.8.0/LinacLab-first-design.mp4)** &nbsp; · &nbsp; [Practice files](https://github.com/Accel-Toolkit/LinacLab/releases/download/v0.8.0/LinacLab-lesson-files.zip) &nbsp; · &nbsp; [Written walkthrough](lessons/first-linac/README.md) &nbsp; · &nbsp; [Transcript](lessons/first-linac/transcript.md) &nbsp; · &nbsp; [Captions](lessons/first-linac/LinacLab-first-design.srt)

**Can two extra cavities make a linac shorter?** Begin with a blank project and an empty search grid. Enter all 40 design settings, then compare one through four cavities per module. You need no example file, field map or optimization preset. Three cavities per module save **0.537 m** compared with the starting layout because they remove two focusing periods. Ranking the same trials by cavity count gives a different winner.

<details>
<summary><strong>Jump to a chapter</strong></summary>

| Video chapter | What you will do |
| --- | --- |
| 00:10 · New project | Start with zero sections. |
| 00:26 · Beam | Enter the proton rest energy, charge, input energy, current and optics. |
| 01:45 · Section | Name the section and build a two-cell analytic cavity. |
| 02:53 · Lattice | Place the doublet, cryomodule and cavities. Set all distances and magnet limits. |
| 03:59 · Phase and limits | Enter the ramp and limits. Choose the end condition and create the project. |
| 04:57 · Inspect | Read the schematic and the transit time factor curve. |
| 05:50 · Save and run | Save the editable baseline and calculate it. |
| 06:28 · Results | Inspect the envelope, phase advance in both units, cavity table and checks. |
| 07:46 · Optimization | Add the first variable, type four values, choose a ranking and save the grid. |
| 08:59 · Compare | Find the shortest layout and see how many cavities it uses. |
| 09:30 · Export | Save the design bundle and the optimized project separately. |
| 10:00 · Verify | Reopen the winning project, run it again and count the installed modules. |
| 10:33 · Practice | Change the ranking and predict which trial will win. |

</details>

<details>
<summary><strong>Preview the lesson in motion</strong></summary>

![Animated preview of a blank project, manual input, schematic and optimization](docs/media/first-run.gif)

The lesson uses recorded interactions with the Qt app, an animated pointer and synthetic English narration. Open the MP4 in a chapter-aware player to jump between the 14 chapters, including the introduction. File dialogs vary by platform.

</details>

## From a single cavity to the whole lattice

[![Axial electric field versus distance in five original Orion cavities](docs/media/orion-fields.svg)](examples/Orion/README.md#how-the-fields-are-generated)

Each Orion cavity uses an alternating sequence of sine-squared field lobes. The [C++ generator](examples/Orion/generate.cpp) calculates the samples from cell count, frequency, geometric β and gradient. [Rebuild the five profiles](examples/Orion/README.md#rebuild-all-five-json-files) or download the [practice files](https://github.com/Accel-Toolkit/LinacLab/releases/download/v0.8.0/LinacLab-lesson-files.zip) for individual CSV and EDZ maps.

<details>
<summary><strong>Inspect the transit time factor, beam envelope and phase advance</strong></summary>

**RF response** · Compare the two cavity families in the 350 MeV example across the full velocity range.

![Transit time factors for low and high beta cavities](docs/media/transit.png)

**Beam envelope** · Follow the transverse rms sizes through the optimized Orion design.

![Horizontal and vertical rms beam sizes in Orion](docs/media/envelope.png)

**Phase advance** · Switch between degrees per period and degrees per metre. The [Bridge example](examples/Orion/README.md#define-the-beam-and-cavities) explains why adjacent periods can have different phase advances even as the prescribed rate falls.

![Three phase advance traces in degrees per metre across five sections](docs/media/phase.png)

</details>

- **Geometry.** Switch between a period, cryomodule, repeating cycle, full section and entire linac. Choose doublets, triplets, FODO or solenoids.
- **RF synthesis.** Set phase ramps, acceptance rules, gradient ceilings and beam power limits. Import a section program to prescribe values along the line.
- **Optimization.** Vary cavity counts, packing patterns, geometric β and energy transitions. Link variables, compare feasible candidates and inspect rejected trials.
- **Exchange.** Save the project and grid separately. Export CSV tables, axial maps, a TraceWin-style lattice and JSON results in a ZIP. External deck compatibility needs independent verification.

## Reproduce the lesson from the command line

Run from the repository root after building on macOS. The first command solves the baseline and the second searches the saved grid.

```sh
app=build/LinacLab.app/Contents/MacOS/LinacLab
lesson=lessons/first-linac
"$app" --run "$lesson/First proton linac.json" build/baseline.json
"$app" --scan "$lesson/First proton linac.json" "$lesson/grid.json" build/winner.json build/winner.zip
```

| Model | Exit energy | Cavities | Periods | Length |
| --- | ---: | ---: | ---: | ---: |
| Starting layout | 30 MeV | 16 | 8 | 13.082 m |
| Shortest of four | 30 MeV | 18 | 6 | 12.545 m |
| Fewest cavities of four | 30 MeV | 15 | 15 | 17.671 m |

See [all four trials](lessons/first-linac/candidates.csv) or move on to the [two Orion optimization studies](examples/Orion/README.md#run-the-study).

## Build from source

Use CMake 3.21+, a C++17 compiler and Qt 6.5+ with Core, Widgets, Concurrent, SVG and Print Support. On macOS with Homebrew installed, run the following in a terminal.

```sh
git clone https://github.com/Accel-Toolkit/LinacLab.git
cd LinacLab
brew install cmake qtbase qtsvg
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$(brew --prefix)" \
  -DQt6Svg_DIR="$(brew --prefix qtsvg)/lib/cmake/Qt6Svg"
cmake --build build --parallel
ctest --test-dir build --output-on-failure
open build/LinacLab.app
```

The 0.8.0 application source [passed on macOS and Ubuntu 26.04](https://github.com/Accel-Toolkit/LinacLab/actions/runs/52889611755), including four test suites, regenerated Orion examples and a replay of the tutorial search. The desktop tests ran offscreen. The Mac ZIP is the only prebuilt application supplied. Windows compilation and deployment remain unverified.

[Linux build steps](docs/manual/desktop.md#linux) · [Windows developer instructions](Windows.md) · [Latest CI runs](https://github.com/Accel-Toolkit/LinacLab/actions/workflows/verify.yml)

## Project resources

[Desktop guide](GUIDE.md) · [Verification and limitations](VALIDATION.md) · [Contributing](CONTRIBUTING.md) · [Third-party notices](notices/COMPONENTS.txt) · [Report an issue](https://github.com/Accel-Toolkit/LinacLab/issues/new/choose)

LinacLab is an independent implementation. No equivalence with GenLinWin or TraceWin is claimed.

## License

LinacLab is free software. You may redistribute it and modify it under the [GNU General Public License](LICENSE) as published by the Free Software Foundation, either version 3 of the License or, at your option, any later version (**GPL-3.0-or-later**).

LinacLab comes without any warranty, including the implied warranties of merchantability and fitness for a particular purpose. See [LICENSE](LICENSE) for the full terms.

The Orion examples and their synthetic field samples are included under the same license. Third-party dependencies retain their own terms. See the [dependency notices](notices/COMPONENTS.txt).
