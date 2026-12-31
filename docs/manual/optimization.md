# Optimization and RF studies

[Manual](README.md) · [Beam and lattice](beam-and-lattice.md) · [RF and fields](rf.md) · [Results](results.md)

[Rankings](#read-the-ranking) · [Transition β](#optimize-the-transition-between-cavity-families) · [Patterns](#choose-a-cavity-pattern) · [Costs](#price-the-installed-layout) · [Loaded Q](#search-loaded-q) · [All 43 parameters](#parameter-reference) · [Batch runs and diagnostics](#save-reproduce-and-diagnose-a-scan)

**Which design should I build?** First decide which quantity matters most and which limits must hold. For example, a cryomodule that carries more cavities can shorten the accelerator by eliminating focusing periods. The [first design lesson](../../lessons/first-linac/README.md) reaches the same 30 MeV with several layouts.

| Cavities per module | Installed cavities | Periods | Length (m) | Minimum clearance (mm) |
| ---: | ---: | ---: | ---: | ---: |
| 1 | **15** | 15 | 17.671 | 13.10 |
| 2 | 16 | 8 | 13.082 | 11.59 |
| 3 | 18 | 6 | **12.545** | 10.39 |
| 4 | 24 | 6 | 15.253 | 9.37 |

The shortest design uses three more cavities than the design with the fewest cavities. It also leaves less clearance. Check the [full results](../../lessons/first-linac/candidates.csv) before choosing a layout.

| Under **Optimization** | Use it to | What happens on success |
| --- | --- | --- |
| [Parameter grid](#build-a-parameter-grid) | Search explicit values, including linked changes and component costs | Applies the best feasible design |
| [Lattice & counts](#lattice-and-count-shortcuts) | Compare uniform lattices, try mixed lattices or vary counts locally | Comparison keeps the current design. The two searches apply the winner. |
| [RF studies](#rf-amplitude-errors) | Test sensitivity to amplitude errors or [convert phase conventions](#convert-phase-conventions) | Error trials keep the nominal design. Conversion creates a fixed replay. |

## Build a parameter grid

1. Save the baseline project. Run it once and inspect **Results → Checks**. Set the RF, geometry, magnet and aperture requirements **before** choosing the ranking. These are constraints on each design.
2. Open **Optimization → Parameter grid**. Choose **Add variable**, select the **Section** and **Parameter**, then enter **Candidate values** separated by commas. Use decimal points. For the [first proton linac](../../lessons/first-linac/First%20proton%20linac.json), choose **Injector → Cavities per module** and enter `1, 2, 3, 4`.
3. Leave **Link** blank for an independent variable. For coordinated changes, give several rows the same label of up to 12 characters. See [linked phases](#pair-phase-ramps-with-link). The trash button removes a row. Removing the last row clears the ranking and prices.
4. Choose **Ranking → Shortest length**. Check the trial count and use **Export** to save the grid separately from the project. **Run scan** starts the search. The toolbar's **Run design** calculates one project.
5. Monitor the count and elapsed time in the run strip. **Cancel** requests a stop. A failed or cancelled scan keeps previous results, which may be stale if the inputs changed. There is no partial winner or resume function.
6. Open **Results → Data tables → Design candidates**. For this lesson, trial 3 wins. Use **Export design** before another calculation replaces the trial results. Save the winning project under a different name. **Edit → Undo project change** restores the previous project inputs when a scan changed them. Run again to refresh their results.

![Entering the four candidate values and choosing a ranking](../../lessons/first-linac/images/35-scan.png)

**Presets** and **Import** replace the grid. Check the section numbers whenever the project or section order changes. Some examples load a preset automatically, and a custom grid can remain in the editor across projects. A valid grid for one project can have a different meaning in another. When a row is incomplete or invalid, the panel explains the issue and disables **Run scan** and **Export**. Finish changes before leaving the panel. A change to the grid alone leaves the last scan results visible. Run the updated scan before interpreting or exporting those results.

**JSON** opens the full grid editor. **Load…** puts a file into the editor. **Reset** restores the values from when the editor opened. **Save copy…** validates and writes a separate file. **Apply** validates and uses the edited grid. **Cancel** discards the draft. The RF study editor uses the same controls.

### Pair phase ramps with Link

Consider the same proton lesson. Test three phase ramps, each spanning 10°, and cross them with two cavity counts. Choose **Linear ramp** on the section and retain its 2° step. In the grid, enter the first two rows with the same link label, such as `ramp`.

| Parameter | Candidate values | Link |
| --- | --- | --- |
| Initial phase (°) | −34, −32, −30 | ramp |
| Final phase (°) | −24, −22, −20 | ramp |
| Cavities per module | 2, 3 | *blank* |

Type ordinary minus signs in numerical fields. Alternatively paste this complete grid into **JSON**.

```json
{
  "objective": "length",
  "axes": {
    "1.phase_start_deg": [-34, -32, -30],
    "1.phase_end_deg": [-24, -22, -20],
    "1.cavities": [2, 3]
  },
  "order": ["1.phase_start_deg", "1.phase_end_deg", "1.cavities"],
  "links": [["1.phase_start_deg", "1.phase_end_deg"]]
}
```

The scan pairs the first initial phase with the first final phase, then the second with the second, and so on. The count changes fastest. Linking reduces 18 combinations to six. Trial 4 uses −32° to −22° and three cavities per module. Trial 6 uses −30° to −20° with the same packing. Both use 18 cavities and span 12.544934 m. Trial 4 wins by order, while trial 6 has slightly more modeled clearance, 10.43 mm against 10.39 mm.

**Before varying phases**, check the selected [phase law](rf.md). A zero ramp step holds the initial phase. Phase carry can replace the initial phase at a transition. The acceptance laws compute phases from the evolving beam and use the final phase as a bound where applicable. Changing a ramp parameter can then give repeated solutions.

### How the grid runs

Each point starts from a fresh copy of the input design. The solver builds the lattice, chooses RF settings under the configured control laws, and evaluates the enabled optics. It visits the finite grid sequentially in a background task. A winning point is optimal only among the tested, feasible values.

- `axes` is required. Use a one-based section number, a dot and a [parameter key](#parameter-reference). Supply one nonempty array of distinct scalar values per axis. Preserve JSON types and use lowercase tokens.
- `order` lists each axis exactly once. The UI writes row order. Without an explicit order the engine sorts keys lexically. A linked group occupies its first position in that order. The last independent axis or group changes fastest.
- `links` is an array of groups. Each group names at least two axes with equal array lengths. Each axis can belong to one group. The editor may renumber link labels when reopening the grid.
- Multiply the number of choices for each independent axis and each linked group **once**. The result must be between 1 and 512. A 16 × 16 × 3 search would require 768 trials. Run separate grids from the same baseline or reduce the choices. Linking changes the designs under consideration.
- `objective` defaults to `length` in a file. A blank editor requires a ranking. Supply `costs` only when ranking by `cost`. No other top-level options are accepted.

## Read the ranking

| Ranking | JSON key | Quantity used for the score |
| --- | --- | --- |
| Shortest length | `length` | Minimize total modeled length in m |
| Fewest cavities | `cavities` | Minimize total installed RF cavities |
| Largest aperture margin | `clearance` | Maximize the smallest modeled clearance in mm, with optics enabled |
| Highest gain per metre | `gain_per_m` | Maximize actual exit kinetic energy minus injection kinetic energy, divided by total length, in MeV/m |
| Lowest peak beam power | `peak_kw` | Minimize the highest beam loading on any cavity in kW |
| Lowest peak forward power | `peak_forward_kw` | Minimize the largest single-cavity forward power in kW |
| Lowest total reflected power | `reflected_kw` | Minimize the sum over all cavities in kW |
| Lowest installed cost | `cost` | Minimize the sum from the [price sheet](#price-the-installed-layout) |

The forward and reflected power objectives require RF calibration in every section. Beam loading uses the beam current and energy gain. Check the final energy when comparing gain per metre. A whole-period finish can overshoot the nominal target.

**Feasibility comes first.** A numerical or validation error rejects a trial. A completed trial with warnings also cannot win, even if the row contains a score. Advisory notes remain eligible. For equal scores the grid prefers shorter length, fewer cavities, then earlier trial number. Comparisons use full numerical precision. Rounded display values can look identical.

![The four layouts in the Design candidates table](../../lessons/first-linac/images/36-candidates.png)

**Design candidates** records the trial index, selected flag, inputs, hardware inventories, output metrics and diagnostics. **Optimization summary** identifies the objective, score, selected trial and feasible count. A table filter only changes what you see. If every trial fails, the calculation reports the first rejection and produces no new candidate table. Test a single row or a smaller grid to isolate conflicts.

## Optimize the transition between cavity families

A geometric β defines the design velocity for an analytic cavity. A transition β specifies the requested beam velocity at the end of an intermediate section. For rest energy $E_0$ per particle, the requested kinetic energy is

$$
W_{\mathrm{req}} = E_0\left(\frac{1}{\sqrt{1-\beta_{\mathrm{tr}}^2}}-1\right).
$$

Vary one of **Transition β** and **Transition energy** per boundary. The final section target stays fixed. Each trial must preserve increasing section targets. A preceding section can overshoot so far that the next section has already reached its target.

**Worked example.** Open [350 MeV H-minus with automatic balancing](../../resources/examples/balance.json). Select **Presets → Geometric and transition β**. This [20-trial grid](../../resources/examples/strict-grid.json) varies five geometric β values and four transition β values. Twelve trials are feasible. Trial 12 selects geometric β 0.44 and requested transition β 0.544. The requested 180.1323 MeV lands at 183.4920 MeV, β ≈ 0.54785, because the first section finishes on a whole period.

Reopen the same baseline and try **Cavity counts and β**. The [180-trial grid](../../resources/examples/counts-beta-grid.json) adds three counts per section. Of 36 feasible designs, trial 76 selects two cavities per module in each section, installing 20 and 22 cavities over 87.430975 m. Compare trial 85. Requests of 0.520 and 0.525 reach the same physical transition, β ≈ 0.52658. The peak beam loading sits less than 1 W below the 387 kW limit. A real design would need an explicit operating reserve.

The separate [lower peak beam loading example](../../resources/examples/balanced-power.json) uses a different balancing goal. It gives the same count winner in this grid and adjusts the final two periods. Keep the original input alongside the results to distinguish these cases.

In `candidates.csv`, compare `1.transition_beta` or `1.requested_beta` with `1.actual_beta`, and `1.requested_mev` with `1.actual_mev`. Read `1.installed_cavities` for the first section total. The axis `1.cavities` specifies the local packing.

## Choose a cavity pattern

For a uniform layout use **Cavities per module**. If the section already has a repeating pattern, use **Cavity pattern** for every alternative, including uniform counts. Enter `1-2-1, 1-1-2, 2-1-1, 2`, or click the dots in that field and enter one pattern per line. The last option installs two cavities at every step. In grid JSON these values are strings. In the winning project a repeating pattern becomes an array of integers, and a single count removes the pattern.

Each step applies to one successive focusing period. For external focusing every module in a given period uses that step's count. With internal focusing, **Periods per module** controls the grouping. Changing a pattern leaves grouping and the allowed stopping multiple unchanged. Choose a compatible multiple if the section should end on a complete cycle.

Try the [Orion study](../../examples/Orion/README.md) from its baseline. **Orion • Cavity patterns** tries 150 designs and selects trial 33 with 70 cavities. **Orion • Cavity counts** tries 27 designs and selects trial 22 with 72 cavities. The grids use different objectives and different sets of permitted layouts. Inspect the Bridge section in **Full cycle** and **Cryomodule** views to see how the packing affects the local focusing.

![Orion baseline with four packing variables and a 150-trial search](../media/patterns.png)

## Lattice and count shortcuts

The **Design** menu also provides **Compare lattices** and **Optimize cavity counts**. In **Optimization → Lattice & counts**, the two **Lattice preview** selectors redraw the selected section with a candidate lattice. This preview leaves the project unchanged. The actions below work on the current project as a whole.

| Action | What it tests | Restrictions and ranking |
| --- | --- | --- |
| **Uniform lattices → Compare lattices** | Runs the current line, then rematches all sections as doublets, triplets, FODO and solenoids in turn | Requires optics. **Lattice comparison** has four rows. The current line remains active. Inspect the diagnostic for each failed alternative. |
| **Mixed lattices → Find shortest** | Tests all four families independently for each section, giving 4, 16, 64 or 256 combinations | Requires optics and matched magnets. Available for up to four sections. Uses the length objective. On a longer line, select particular `kind` axes in a grid. |
| **Cavity counts → Optimize counts** | Tries the current uniform count and its immediate neighbors within 1–16. Leaves pattern sections unchanged. | For one or two sections it tests the complete neighborhood. For longer machines it changes one section at a time from the original baseline. Disabled if all sections have patterns. |

The local count shortcut ranks by length rounded to the nearest nanometre, then installed cavities, lower exit energy and the ordered count vector. It performs one neighborhood search. Use a grid with **Fewest cavities** to explicitly minimize the installed count.

On [Proton lattice comparison](../../resources/examples/compare.json), **Optimize counts** evaluates nine layouts. The shortest uses three cavities per module in each section and spans 22.517595 m. Starting again from that baseline, **Two-section lattice types** uses the [16-trial grid](../../resources/examples/scan-spec.json). Fourteen are feasible and trial 16 uses solenoids in both sections over 18.283439 m.

The **Cavity count in the first section** preset creates a single grid axis with the fewest-cavities objective. For a patterned section it suggests alternatives to the current cycle. Review the proposed values before starting the scan.

## Price the installed layout

Choose **Lowest installed cost → Set prices**. Use one currency throughout. Blank inputs count as zero. All entries must be finite and nonnegative, and at least one rate must be positive. Enter global per-metre or equipment rates, then select a section for additional component charges. **Per item** and **Per metre** contributions add together. Avoid pricing the same equipment twice unless a surcharge is intentional.

| Type | Keys in `costs` or its per-section component sheet |
| --- | --- |
| Global rates | `tunnel_m` per metre of total length, `cavity`, `module`, `quadrupole`, `solenoid` per installed item |
| Equipment lengths | `quad_length`, `sol_length`, `cav_length` |
| Between like components | `quad_quad`, `cryo_cryo`, `cav_cav`, `cav_cav2` |
| External module boundaries | `quad_cryo`, `sol_cryo`, `cryo_cav`, `cav_cryo`, `cryo_quad`, `cryo_sol` |
| Internal magnet boundaries | `quad_cav`, `cav_quad`, `sol_cav`, `cav_sol` |

The component sheet counts positive-length elements in the installed pattern. Directional gap names follow the physical order after mirroring. A price on an unused category can therefore contribute zero. Save prices with the cost grid before switching objectives.

For [Proton lattice comparison](../../resources/examples/compare.json), try two linked family choices with illustrative prices.

```json
{
  "objective": "cost",
  "axes": {"1.kind": ["doublet", "triplet"], "2.kind": ["triplet", "doublet"]},
  "links": [["1.kind", "2.kind"]],
  "costs": {
    "tunnel_m": 2,
    "components": {
      "1": {"quad_length": {"unit": 4, "metre": 5}},
      "2": {"cav_length": {"unit": 6}}
    }
  }
}
```

Trial 1 wins. Its 27.597346 m tunnel costs 55.194692 units. The first section has 14 quadrupoles spanning 2.8 m, adding 70 units. The second has 21 cavities, adding 126 units. The total is **251.194692**. Inspect `costs.csv` in the exported design for the breakdown. Global rows use section 0.

## Search loaded Q

Open [Three-family structure search](../../resources/examples/families.json). Use **Presets → Three-family structure** to run [eight variables](../../resources/examples/eight-axes.json) over 256 designs. Trial 31 wins with 9.630750 m and 230 feasible designs. **Keep this winner active.** Select **Three-section loaded Q** to run the [64-trial power grid](../../resources/examples/loaded-q-grid.json). Trial 22 sets the loaded Q to 2,000,000 in each section, giving 4.314224 kW total reflected power.

A grid value of `ql` selects one fixed Q for the entire section and removes any local Q range for that candidate. The [RF setup](rf.md) also offers a per-cavity search. That search evaluates a logarithmic set of Q values for each cavity and chooses the lowest reflected power at the current drive. To test whether one common coupler setting suffices across sections, link their `ql` axes with identical values.

## RF amplitude errors

In **Optimization → RF studies**, set the following controls and select **Run study**. Start at zero error to check the unperturbed trajectory, then increase the RMS to a value justified by the RF system.

![RF amplitude study controls, probability density preview and phase conversion buttons](../media/rf-study.png)

| Control | Study JSON | Range or meaning |
| --- | --- | --- |
| Trials | `trials` | Integer from 1 to 100,000, default 32. The nominal check is separate. |
| RMS error (%) | `rms_pct` | 0–100%, default 0.5%. The UI accepts six decimal places. |
| Distribution | `distribution` | `gaussian` by default or `uniform` |
| Random seed | `seed` | Signed 32-bit integer, default 17. The generator uses its absolute value. |

**Relative error density** previews the chosen law. For each trial the solver draws an independent fractional error ε per cavity. It multiplies the nominal drive by 1 + ε and holds the installed layout and RF offsets fixed. Arrival-time changes alter downstream RF entry phases. The study tracks the longitudinal reference particle without rematching magnets or adjusting drives. It does not simulate collective beam loss.

For RMS error σ, the Gaussian has zero mean and standard deviation σ. The uniform law spans ±√3 σ. An RMS setting of 0.5% gives a uniform range of approximately ±0.866%. The preview shows a finite window of the Gaussian, while the generator samples its tails. An error of −100% or below fails that trial.

**Reproduce a check.** Open the [H⁻ fixed-field study](../../resources/examples/hminus.json) and apply the following through **JSON**.

```json
{"trials": 16, "rms_pct": 0.5, "distribution": "uniform", "seed": 17}
```

In **Results → Data tables → RF error statistics**, expect a mean exit-energy shift of approximately +0.005697 MeV and a sample standard deviation of 3.88435 ps in arrival-time shift. These values check a specific random sequence. Use a larger sample and several seeds before interpreting the statistics.

- **Unperturbed trial** checks timing, energy and entry phases against the nominal design. A mismatch stops the study. Check the field sampling and integration substeps.
- **RF error inputs** preserves the four settings. **RF error trials** records absolute exit energy and time, changes from nominal in MeV and ps, maximum absolute amplitude error, maximum wrapped entry-phase slip, status and failure details.
- **RF error statistics** excludes failed trials from the means and sample standard deviations. With one success the standard deviation is unavailable. With no successes the mean is also unavailable. Always report the failed count with the statistics.

## Convert phase conventions

Under **RF phase convention**, read the current convention and choose **Convert to work** or **Convert to slope**. See the [RF chapter](rf.md) for both definitions. Save the source design first.

Conversion solves the design, stores one phase and scale per cavity and fixes the installed period counts. With optics enabled it also fixes the incoming Twiss parameters and the per-period magnet settings. It removes the synthesis programs, phase laws and finishing rules used to generate the original solution. The app then replays the converted project and checks every cavity. The RF offset must agree modulo 360° within 0.00001°, exit energy within 0.000001 MeV and arrival time within 0.00001 ns. A phase outside the accelerating interval or a different solution branch can prevent conversion.

Save the replay separately. To resume synthesis, reopen the original or use **Edit → Release replay settings…** on all locked sections. Release removes stored drives, period counts and magnet tables, and sets RF control to automatic. Review magnet matching and restore any required programs and finishing rules before scanning again.

## Parameter reference

Prefix each key below with a section number in a JSON grid, for example `2.gradient_mv_m`. Bounds include their endpoints except where indicated. They describe valid project values. A particular layout, field or program can further restrict them.

### Geometry and focusing

| Parameter | Key | Accepted values and effect |
| --- | --- | --- |
| Cavities per module | `cavities` | Integer 1–16. Use only for uniform packing. |
| Cavity pattern | `cavity_pattern` | 1–16 hyphen-separated counts of 1–16 each. Use a string even for a single count. |
| Modules per group | `modules` | Integer 1–8. FODO has two groups per period. Internal focusing requires one module per group. |
| Periods per module | `periods_per_module` | Integer 1–16. Values above 1 require internal focusing with a doublet or solenoid. |
| Period multiple | `period_multiple` | Integer 1–16. For internal focusing use a multiple of the periods per module. |
| Mirror period | `mirror_period` | `true` or `false`. Reverses element order and directed gaps. |
| Lattice type | `kind` | `doublet`, `triplet`, `fodo`, `solenoid` |
| Transverse advance | `target_deg` | 1–175° per period. A transverse program supersedes this axis. |
| Reverse polarity | `reverse` | `true` or `false`. Reverses the matched quadrupole polarity. The solenoid matcher uses a positive field. |
| Magnet length | `length_m` | 0.0001–10 m |
| Magnet spacing | `spacing_m` | 0–100 m between adjacent quadrupoles of a doublet or triplet |
| Warm gap and end gap | `warm_gap_m`, `end_gap_m` | 0–100 m each. Direction-specific distances override these defaults. |
| Cavity gap and second cavity gap | `gap_m`, `gap2_m` | 0–100 m each. The second value applies to alternating gaps within the group. |
| Module entrance, exit and gap | `module_in_m`, `module_out_m`, `module_gap_m` | 0–100 m each for external modules |
| Magnet to module and module to magnet | `magnet_to_module_m`, `module_to_magnet_m` | 0–100 m each. Internal magnets use the corresponding magnet–cavity distances. |

Enable transverse optics for `kind`, `target_deg`, `reverse`, `length_m` and `spacing_m`. The first three require matched strengths. Check the [lattice layout](beam-and-lattice.md) before scanning a gap that may be absent.

### Energy, RF controls and analytic geometry

| Parameter | Key | Accepted values and effect |
| --- | --- | --- |
| Transition β | `transition_beta` | Strictly between 0 and 1. Converted energy must satisfy the section bounds. |
| Transition energy | `target_mev` | 0.00001–100,000,000 MeV per particle, intermediate sections only |
| RF frequency | `frequency_mhz` | 0.01–100,000 MHz. A supplied map retains its sampled spatial profile. |
| RF field scale | `scale` | 0.000001–1. Automatic mode uses it as a ceiling. Fixed mode uses the requested scale. |
| Loaded Q | `ql` | 1–10¹⁴. Requires an RF calibration from R/Q or stored energy. |
| Initial and final phase | `phase_start_deg`, `phase_end_deg` | −89.9999° to 0°. A bucket-area law requires a negative starting phase. |
| Phase step | `phase_step_deg` | 0–90° per cavity toward the end of a linear ramp |
| Advance limit | `advance_limit_deg` | 0.1–179.99° longitudinal advance per period |
| Advance step | `advance_step_deg_m` | 0–10,000°/m. Sets the allowed upward change in longitudinal rate with automatic control. Zero disables this step constraint within the section. |
| Acceptance | `acceptance_pct` | 1–200%. The acceptance laws approach this fraction of their reference over ten period increments. |
| Geometric β | `beta_g` | 0.0001–0.999999 |
| Cells per cavity | `cells` | Integer 1–12 |
| Gradient | `gradient_mv_m` | 0.00001–1,000 MV/m |
| RF mode | `mode_rf` | `pi` or `zero` |
| Tube radius | `radius_m` | 0.00001–1 m |
| Tube fraction | `tube_fraction` | 0–0.8 |
| Input, central and output radius | `input_radius_m`, `central_radius_m`, `output_radius_m` | 0.00001–1 m each |
| Input, central and output fraction | `input_fraction`, `central_fraction`, `output_fraction` | 0–0.8 each |

The rows from **Geometric β** through **Input, central and output fraction** require an analytic field. With an imported map, including the Orion maps, use `scale` to vary drive within the allowed range. Per-tube arrays fix the cell count and corresponding tube dimensions. Individual tube settings override the common value. A fully overridden common axis is rejected.

## Save, reproduce and diagnose a scan

From the repository root after a Mac build, run the following to produce the 180-trial result and export its winning design.

```sh
app=build/LinacLab.app/Contents/MacOS/LinacLab
ex=resources/examples
"$app" --scan "$ex/balance.json" "$ex/counts-beta-grid.json" build/counts.json build/counts.zip
```

The [exported ZIP](files.md) includes the selected `project.json` and full `results.json`. For a parameter grid, `results.json` contains `scan.grid`, the applied specification. Depending on the task, look for `candidates.csv`, `comparisons.csv`, `costs.csv` or `trials.csv`. Keep the original input project as well as the selected project so the baseline can be reproduced.

| Symptom | What to check |
| --- | --- |
| Scan disabled | Complete each row, choose a ranking, check link lengths and remove duplicate axis values. Release fixed replay settings if present. |
| Different values give identical scores | Check period rounding, phase carry, a program or gap override, inactive parameters, and whether the same physical constraint limits both solutions. |
| No feasible designs | Read the first rejection. Start with a single known layout, add one variable at a time and inspect RF limits, phase stability, magnet settings, module length and aperture. |
| Scan appears slow | Reduce the grid while debugging. Time varies with the number of cavities, integration steps, balancing and matching. The automatic model allows up to 1,024 cavities across the machine and 400,000 RF steps per optics period. |
| Results change after opening a saved file | Confirm which baseline and grid you opened. A saved winner stores the selected inputs. Another single design run recomputes it without the scan history. |

**Implementation and checks** · [Grid editor](../../ui/optimize.cpp) · [Task dispatch](../../ui/tasks.cpp) · [Search and pricing](../../engine/scan.cpp) · [Input validation](../../engine/project.cpp) · [RF studies](../../engine/studies.cpp) · [Optimization tests](../../tests/optics.cpp) · [RF tests](../../tests/synthesis.cpp)
