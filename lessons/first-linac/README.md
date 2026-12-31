# Build a 30 MeV proton linac from scratch

[Watch the narrated lesson](https://github.com/Accel-Toolkit/LinacLab/releases/download/v0.8.0/LinacLab-first-design.mp4) · [Read the transcript](transcript.md) · [English captions](LinacLab-first-design.srt) · [Desktop guide](../../GUIDE.md)

Start with **zero sections and a blank beam form**. You’ll enter every design input, accelerate protons from 10 to 30 MeV in the model, and set up four trials by hand to see whether adding cavities can shorten the linac.

Launch **LinacLab Desktop 0.8.0** and click **New project**. You can also choose **File → New project** or press **⌘N** on a Mac. Check that the heading reads **0 sections**. You won’t need a project file, preset or field map.

![Empty New project dialog showing 0 sections and four setup pages, starting with Beam](images/02-empty.png)

Follow the four pages in order. Type only the values shown in the middle column. The app supplies the units. Use **Back** to revise a page.

## 01 · Beam

Fill in **Project and particle** on the left. The rest energy and charge identify the proton. Input energy is the kinetic energy of each proton entering the linac.

| Field | Enter | Unit |
| --- | --- | --- |
| Project name | `First proton linac` | — |
| Rest energy | `938.27208816` | MeV |
| Charge | `1` | e |
| Input energy | `10` | MeV |
| Current | `5` | mA |

Under **Optics and tracking**, choose **Matched** to calculate the input optics from the first stable focusing period. Enter the same normalized rms emittance for each transverse plane.

| Field | Enter or choose | Unit |
| --- | --- | --- |
| Transverse optics | **Matched** | — |
| Horizontal εₙ | `0.2` | mm·mrad |
| Vertical εₙ | `0.2` | mm·mrad |
| Envelope | `4` | σ |
| Steps per interval | `1` | — |
| Phase model | **Work phase** | — |

LinacLab uses the 5 mA current to calculate beam loading. The optics model omits space charge. The clearance calculation uses four times the rms beam size. For a detailed study, increase **Steps per interval** and check whether the results converge.

Click **Add first section**.

## 02 · Section

In **First section**, give the section a name and set its exit energy. The target is 30 MeV, so the section must add 20 MeV.

| Field | Enter | Unit |
| --- | --- | --- |
| Section name | `Injector` | — |
| Target energy | `30` | MeV |
| Frequency | `162.5` | MHz |
| Geometric β | `0.12` | — |
| Gradient | `5` | MV/m |

In **Analytic cavity**, define the inside of one cavity. The frequency and geometric β set the cell length. In π mode, the RF field changes sign between adjacent cells.

| Field | Enter or choose | Unit |
| --- | --- | --- |
| Cells per cavity | `2` | — |
| Mode | **π mode** | — |
| Tube radius | `20` | mm |
| Tube fraction | `0` | — |

Click **Continue**.

## 03 · Lattice

Under **Period geometry**, define the pattern that repeats along the beamline. One focusing period contains a pair of quadrupoles and a single cryomodule. Give that module two cavities. Later you’ll vary this count while keeping two cells inside each cavity.

| Field | Enter or choose | Unit |
| --- | --- | --- |
| Lattice | **Doublet** | — |
| Modules / period | `1` | — |
| Cavities / module | `2` | — |
| Cavity gap | `80` | mm |
| Warm gap | `150` | mm |
| End gap | `75` | mm |
| Section tail | `100` | mm |

The warm gap precedes the module. The end gap applies at both ends inside the module. The section tail appears once, after the last period.

Fill in **External magnets**. Here **Phase advance** sets the transverse focusing target.

| Field | Enter | Unit |
| --- | --- | --- |
| Phase advance | `50` | ° per period |
| Gradient limit | `80` | T/m |
| Magnet length | `200` | mm |
| Magnet spacing | `100` | mm |
| Bore radius | `30` | mm |

Click **Continue**.

## 04 · Phase and limits

In **Linear phase ramp**, type both minus signs. The positive step moves the synchronous phase from −32° toward −22° in increments of 2° per cavity.

| Field | Enter or choose | Unit |
| --- | --- | --- |
| Initial phase | `-32` | ° |
| Final phase | `-22` | ° |
| Phase step | `2` | ° per cavity |
| End condition | **Trim last** | — |

Under **Operating limits**, choose **Automatic** so **Trim last** can reduce the RF drive in the final period to reach 30 MeV. Here **Phase advance** sets a *longitudinal* limit over the whole period.

| Field | Enter or choose | Unit |
| --- | --- | --- |
| RF field | **Automatic** | — |
| Field scale | `1` | — |
| Beam power | `15` | kW per cavity |
| Phase advance | `85` | ° per period |

Click **Create project**.

## Inspect the section and the cavity

In **Sections → Period**, read the schematic from left to right. Q1 and Q2 form the doublet. CAV 01 and CAV 02 sit inside the same module. The solver will repeat this pattern to reach the target.

![The Injector period with two external quadrupoles followed by two cavities in one module](images/07-sections.png)

1. Open **Beam**. Check that **Reference particle** shows **Proton**, 10 MeV and 5 mA, with **Injector** in the section sequence.
2. Open **RF & fields → Field model** to review the analytic cavity. Choose **Phase & limits** to see the phase ramp and operating limits.
3. Select **Transit time factor** with **Auto** enabled. The horizontal axis shows particle speed divided by the speed of light. The highest sample is about **0.769 at β ≈ 0.168**. Geometric β describes the cell geometry, while this peak comes from the field calculation.

![Computed transit time factor as a function of velocity, peaking near beta 0.168](images/17-transit.png)

## Save and run the baseline

Choose **File → Save project as…** and save `First proton linac.json` in a working folder. Click **Run design** at the top right. The strip below the tabs shows a run number, elapsed time and completion time, even for a very fast calculation.

In **Results**, look for **30 MeV**, **13.082 m** and **16 cavities**. At two cavities per module, that gives eight modules. Peak beam load is **7.095 kW** and minimum clearance is **11.585 mm**.

| In Results | What to look for |
| --- | --- |
| **Plots → Beam envelope** | Hover over either trace to read the horizontal or vertical rms beam size. |
| **Phase advance → Phase advance per period** | The transverse X and Y traces coincide at 50°. The longitudinal Z trace falls from about 85° to 29°. |
| **Phase advance → Phase advance per metre** | Each local angle is divided by that period’s length. Use this view to compare periods of different lengths. |
| **Data tables → Cavities** | Scroll to the last row and verify that cavity 16 takes the beam to 30 MeV. Use **Save CSV** to keep the table. |
| **Checks** | Expect zero warnings and zero notes for this example. Investigate any warnings before starting the search. |

## Build a four-trial optimization from scratch

Open **Optimization → Parameter grid**. It starts with **No variables** and an empty **Ranking** field.

1. Click **Add variable** once.
2. Under **Section**, choose **1 Injector**. Under **Parameter**, choose **Cavities per module**.
3. Type `1, 2, 3, 4` in **Candidate values**. Leave **Link** empty. Each value defines one trial.
4. Under **Ranking**, select **Shortest length**. Confirm that the panel shows **4 trials**.
5. Click **Export** in the grid and save `grid.json`. This file holds the search settings separately from the project.

![One manually entered search row with four cavity counts and the Shortest length ranking](images/35-scan.png)

Click **Run scan** beneath the trial count. The top-right **Run design** button calculates a single layout. **Run scan** evaluates all four and applies the best feasible layout to the open project.

## Compare the designs

In **Results → Data tables**, choose **Design candidates**. Look for **Selected trial 3** and **4 feasible**. If you sort the table, use **Index** to identify each trial.

![Design candidates showing all four trials with trial 3 selected](images/36-candidates.png)

All four trials reach 30 MeV. The table shows rounded values.

| Trial | Cavities per module | Modules | Total cavities | Length (m) | Minimum clearance (mm) |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 1 | 15 | 15 | 17.671 | 13.100 |
| 2 · baseline | 2 | 8 | 16 | 13.082 | 11.585 |
| **3 · shortest** | **3** | **6** | **18** | **12.545** | **10.392** |
| 4 | 4 | 6 | 24 | 15.253 | 9.375 |

**Why does the shorter design use more cavities?** Moving from two to three cavities per module saves two focusing periods, including their doublets and spacing. The line gets **0.537 m shorter** even with two more cavities. At four cavities per module the design still needs six periods, so adding cavities makes the line longer again.

## Export, reopen and verify the winner

1. While the scan results are visible, click **Export design** and save `First proton linac.zip`. The archive includes the selected project, numerical results, candidate table, lattice deck and field maps.
2. Choose **File → Save project as…** and save `First proton linac - optimized.json` beside the baseline. Keep the original file for the practice exercise.
3. Click the **open folder** button and select the optimized JSON you just saved. In **Sections → Period**, verify that three cavities follow the doublet.
4. Click **Run design** again. The reopened project should give **30 MeV**, **12.545 m** and **18 cavities**.
5. Return to **Sections → Full section** and count six modules, each with three cavities.

To replay the solved lattice, extract the entire ZIP into a new folder. Keep the field maps beside `lattice.dat`. Choose **File → Open project or deck…**, select `lattice.dat` and click **Run design**. To resume editing the selected design, open `project.json` from the archive or your saved optimized JSON.

## Practice · Minimize the cavity count

Reopen your original `First proton linac.json`. Under **Optimization → Parameter grid**, click **Import** and select your `grid.json`. Change only **Ranking** to **Fewest cavities**. Predict which layout will win, then click **Run scan**.

<details>
<summary>Check your answer</summary>

**Trial 1** wins with **15 cavities**, one per module. It reaches **30 MeV** in **17.671 m**. Compared with the shortest layout, you save three cavities and add about **5.126 m** of beamline.

</details>

## Checkpoint files

Use these files to compare your work or resume a step.

| File | What it contains |
| --- | --- |
| [First proton linac.json](First%20proton%20linac.json) | The starting design with two cavities per module |
| [grid.json](grid.json) | Four cavity counts ranked by shortest length |
| [First proton linac - optimized.json](First%20proton%20linac%20-%20optimized.json) | The winning design with three cavities per module |
| [candidates.csv](candidates.csv) | All four trials with full numerical precision |
