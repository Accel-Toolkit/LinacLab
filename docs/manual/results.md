# Results, plots and diagnostics

[Manual](README.md) · [Optimization](optimization.md) · [Export and replay](files.md)

Start with **Results → Checks**. Read the warnings, identify the section that set each limit, then open **Data tables → Sections**. Verify each exit against its target before comparing length or cost. The summary rounds values. Use the result JSON or CSV when comparing close solutions.

## What the five cards mean

| Card | Definition | Common interpretation error |
| --- | --- | --- |
| Exit energy | Final reference kinetic energy per particle in MeV | A whole-period solution can exceed the target. Check the computed exit before comparing designs. |
| Total length | Modeled length in metres including section tails and final drifts | A building footprint must also allow for any hardware and spaces omitted from the model. |
| RF cavities | Number of installed RF elements. Hover to see periods and modules. | Cavity cells, cavities, periods and cryomodules have separate counts. |
| Peak beam load | Largest power transfer to the beam by any one cavity in kW | The RF source can require more forward power. Check the [power model](rf.md). |
| Min. clearance | Smallest modeled aperture margin in mm at the selected envelope multiple | A negative value means the chosen beam envelope crosses the modeled aperture. Particle loss is outside the calculation. |
| Transit time | Appears in the fifth position when optics is off. Total reference flight time in ns. | The transit time factor is a separate, dimensionless quantity. |

## Read phase advance in both units

1. Open **File → Examples → Orion · 174 MeV proton linac**. Run the baseline without applying an optimization.
2. Choose **Results → Plots → Phase advance per period**. Keep **All sections** and **Midpoint** selected. Toggle **Horizontal X**, **Vertical Y** and **Longitudinal Z** separately. Matched transverse traces can coincide.
3. Choose **Bridge** in the section selector. Click a point to pin it. Opening **Data tables** selects that period. The table has its own filter. In **Periods**, compare successive rows by `start_m`, `end_m` and `length_m`. Include the complete focusing period in the length.
4. Return to **Plots** and choose **Phase advance per metre**. The same period boundaries are used in both views. The horizontal position of the default point is the mean of the two boundary positions.

![The Orion baseline has alternating long and short periods in Bridge](../media/phase-period.png)

For any of X, Y or Z, the reported rate is the phase advance of that period divided by its own length. In Bridge a solenoid precedes a sequence of one, two, then one cavity over three periods. The programmed transverse rate decreases smoothly. The longer second period still accumulates a larger angle.

| Bridge period | Length (m) | Transverse rate (°/m) | Advance (°/period) |
| --- | ---: | ---: | ---: |
| First | 0.799 | 48.00 | 38.33 |
| Second | 1.242 | 47.25 | 58.69 |

The values are independently rounded. Use full precision from `periods.csv` to check the division.

![The same baseline in degrees per metre shows the programmed transverse rate](../media/phase-rate.png)

The longitudinal angle comes from the local RF and drift transport. Changing period length, particle speed, synchronous phase, amplitude constraints, a frequency boundary or a final energy trim can change the rate as well as the angle. To diagnose a jump, compare `limit` and `scale` in **Periods**, then the individual phases and gains in **Cavities**. Verify that the plotted results belong to the intended run. A local phase-advance plot alone cannot establish global stability.

### Check one row by hand

In the [first lesson](../../lessons/first-linac/README.md), open the shortest saved project and run it. The first period spans 2.0741556 m. Its horizontal angle of 50° gives 24.1062°/m. Its longitudinal angle of 84.99998° gives 40.9805°/m. Its active limit is **Phase advance**. The plotted midpoint is at 1.03708 m.

## Plot reference

The plot menu includes a preset when the necessary numeric data exist. A missing preset can mean you need to enable optics, supply RF parameters or run a particular study. Use **X**, **Y** and **Overlay** for other numeric columns from that dataset. Matching units share a vertical scale. Check both scales when units differ.

| Plot | Default coordinates | What to check |
| --- | --- | --- |
| Beam envelope | Position in m, horizontal and vertical rms sizes in mm | Look for peaks near small apertures. Samples can share a position at element boundaries. |
| Beam energy | Cavity end, kinetic energy in MeV | Each point is a cavity exit. Use `energy_in_mev` for its incoming energy. |
| Phase advance per period | Period midpoint, X/Y/Z in degrees | Compare with the local angle limits. |
| Phase advance per metre | Period midpoint, X/Y/Z in °/m | Inspect rate continuity across a section change. |
| Longitudinal motion | Period end, longitudinal advance | Inspect end-of-period diagnostics in the same dataset. |
| Transverse motion | Period end, X and Y advances | Compare against the requested focusing program. |
| Synchronous phase | Cavity end, degrees | Check the [phase convention](rf.md) and any end trims. |
| Accelerating gradient | Cavity end, MV/m | Compare the achieved gradient and scale with the input limit. |
| Bucket acceptance | Period end, MeV·ns | Inspect the model estimate at an RF transition. |
| Aperture margin | Position, clearance and aperture in mm | Compare the selected envelope multiple with the available radius. |
| Twiss beta | Position, βₓ and βᵧ in m | These lattice functions have dimensions of length. Speed β is dimensionless. |
| Quadrupole strengths | Period end, signed gradients in T/m | Look for the strongest settings and check polarities. |
| Solenoid field | Period end, T | Check the required field against the selected limit. |
| Beam loading | Cavity end, kW | Find the cavity responsible for the peak card. |
| Forward and reflected RF | Cavity end, kW | Requires the relevant cavity power model. |
| Cavity voltage | Cavity end, MV | Use the matching phase and charge when interpreting energy gain. |
| Transit time factor | Speed β, dimensionless factor | All sections compares the same quantity across families. Select one family for a second trace. |
| Field map | Local axial distance in m, signed field in MV/m | Select one section to inspect its profile from the map entrance. |
| RF error trials | Trial index, energy shift in MeV and arrival shift in ps | Inspect outliers and failed trials in the table. |
| Lattice comparison | Row, length in m | Read the lattice kind and feasibility alongside the points. |
| Design candidates | Row, length in m | Switch to objective score, installed cavities or another numeric column. |

![Rms beam envelope for the optimized 70-cavity Orion project](../media/envelope.png)

## Inspect, zoom and export

- **Hover** over a sample to read it. Click a point to pin the readout. Use Left or Right on a focused plot to step through samples. Home and End locate the first and last visible samples in data order.
- **Drag horizontally** to expand a range. Use **+** or **−** around the selected sample. Double-click, press **0** or Escape, or choose **Reset** to restore the full plot. **Scale** sets explicit horizontal and vertical limits.
- **Export plot** offers a 2× PNG, vector SVG, PDF and printing. **Copy visible data** and **Save visible data as TSV** export rows in the selected horizontal range and section, including the active trace columns. A manual vertical crop does not filter those rows.
- **Data tables** supports case-insensitive search across columns, sorting and column reordering. Use the copy button on a contiguous cell selection for tab-separated values. **Save CSV** writes the filtered rows in the displayed order with column names. Clear the filter before exporting a full table.
- **Export design** writes the entire current design and results. Plot zoom and table filters do not restrict that bundle.

## Table and schema index

| Table | Meaning and keys |
| --- | --- |
| Machine summary, Sections | Totals and per-section counts, entrance and exit positions, target and actual exit β and energy. Machine summary is assembled in the interface from the result object. |
| Periods | Period boundaries, installed cavity count, gain, limiting constraint, scales, strengths, clearance and phase data. The longitudinal matrix expands to `m11`, `m12_rad_mev`, `m21_mev_rad` and `m22` in CSV. The longitudinal plot uses `advance_deg`. The alternative `advance_zp_deg` and `advance_midpoint_deg` columns are separate diagnostics. |
| Cavities | Ordered RF settings. `section`, `module` and `period` locate each row. `entry_deg`, `phase_deg` and `offset_deg` describe different phase references. Check `gain_mev` against exit minus entrance energy. |
| Beam envelope, Optics summary, Initial optics | Transport samples, limiting margin and the initial beam used in the calculation. Inspect the initial values when matching is automatic. |
| Axial fields, Transit curves | `axis` contains positions and signed samples. Above 1,024 intervals the plot keeps extrema from groups of samples. For every original sample use the individual `section_NN_axis.csv` file. `profiles` contains each section’s speed grid, TTF, voltage and E₀T. |
| Lattice comparison, Design candidates, Optimization summary | Family results, each tested combination, objective, grid and selected trial. The parameter grid supplies the Optimization summary and trial `index`. Restore the original table order for other search types. Rejected rows can have diagnostic text and no plottable length. |
| RF error inputs, Unperturbed trial, RF error trials, RF error statistics | Study settings, nominal result, individual realizations and summary. Record the seed and distribution before repeating a run. |
| Warnings and notes | The same warning and note messages collected under **Checks**. A warning merits review even if the target energy was reached. |

If you edit the project, the previous result can stay visible with an **Inputs have changed** notice. Run again before exporting. A failed or cancelled calculation can also leave the previous results on screen. Check the numbered status strip after every run.

[Plot and table implementation](../../ui/results.cpp) · [Run state](../../ui/tasks.cpp) · [Bundle writer](../../engine/bundle.cpp)
