# RF fields, phase and power

[Manual](README.md) · [Beam and lattice](beam-and-lattice.md) · [Optimization](optimization.md) · [Results](results.md)

Select a section in **RF & fields**. The controls describe one cavity family and its operating rules. Each installed cavity in that section uses the same field shape. The reference particle can see a different amplitude, phase and energy gain in every period.

| If you want to… | Open |
| --- | --- |
| Define a cavity or use an axial map | [Field model](#field-model) |
| Find the velocity for peak voltage | [Transit time factor](#transit-time-factor) |
| Set maximum gradient, phase law, power and matching constraints | [Phase and limits](#phase-and-limits) |
| Check surface fields or choose loaded Q | [RF power](#rf-power) |
| Vary gradient or focusing along a section | [Program](#program) |
| Interpret entry phase and change conventions | [Tracking and phase conventions](#tracking-and-phase-conventions) |
| Estimate energy and arrival time sensitivity | [RF amplitude errors](#rf-amplitude-errors) |

**A quick check.** Open the [first proton linac](../../lessons/first-linac/First%20proton%20linac.json). Choose **View → Transit time factor** and click **Auto**. Expect a peak of **0.769048 at β ≈ 0.167991**, with 1.54959 MV and 6.99954 MV/m at that sample. The design uses geometric β = 0.12 and a 5 MV/m nominal gradient. Geometric β sets gap spacing. The field integral determines the voltage maximum.

## Field model

### Analytic cavities

| Control | Meaning and accepted range |
| --- | --- |
| Frequency | RF frequency in MHz, 0.01–100,000. Use hertz in the formulas below. |
| Geometric β | Design velocity divided by the speed of light, 0.0001–0.999999. |
| Gradient | Nominal gradient `gradient_mv_m`, 0.00001–1,000 MV/m. The operating gradient is the nominal value multiplied by field scale. |
| Cells per cavity | 1–12 accelerating gaps, default 2. |
| Mode | **π mode** alternates polarity. **Zero mode** puts successive gaps a full design wavelength apart with equal polarity. |
| Tube radius | Bore radius in mm, 0.01–1,000. The JSON key `radius_m` is in metres. |
| Tube fraction | 0–0.8. A larger value narrows a gap at fixed pitch. |

With speed of light c, frequency f, geometric velocity ratio βg and N gaps, define d = βg c / (2f). The analytic model requires d ≥ 0.6 mm. Gap centers are separated by p d, with p = 1 in π mode and p = 2 in zero mode. The active length is Lₐ = [1 + p(N − 1)] d. With a common tube fraction t the gap width is (1 − t) d. The default field spans Lₐ plus 75 mm at each end. The full span counts toward the installed length.

The [field generator](../../engine/fields.cpp) smooths the axial response of the gaps using cylindrical bore attenuation. A spatial harmonic of wave number k receives a factor 1/I₀(|k|r), with bore radius r and modified Bessel function I₀. Two π-mode gaps with zero tube fraction have a dedicated quadrature. For multiple gaps, the normalizer searches for a high-voltage velocity ratio R = β/βg starting at 1. It scales the sampled shape to a voltage of G Lₐ R at the selected ratio, where G is the nominal gradient. A single gap uses R = 1. The continuous preview uses cubic interpolation, so its peak can differ slightly from the normalization calculation.

**Separate tube dimensions** enables input, central and output radii and fractions. Each interior tube uses the central settings. Unset dimensions inherit the common values. The two tubes touching gap j set its left and right half widths independently. This model approximates field smoothing for unequal radii using a tapered bore. Check results against a field solution before using them for hardware decisions.

- Set **Fringe per end** in mm. Leaving it blank uses the greater of 75 mm and eight times the largest radius. An explicit fringe must be at least four times that radius and at most 10 m.
- For fully individual tubes, use the section’s advanced JSON editor. In `tube_profile`, specify `radii_m` and/or `fractions` arrays in beam order. Each array requires N + 1 entries. Remove the corresponding input, central and output keys when using an array. **Edit tube arrays** reopens the editor.
- In **Sections → Spacing & placement**, **Cold bore radius** overrides the optical aperture. Otherwise the code uses the smallest separate tube radius or the common radius. Try the [asymmetric three-gap example](../../resources/examples/tubes.json).

### Import or export a one-dimensional field

1. Set the frequency, geometric β, cell count and mode for the cavity. Set **Gradient** to the gradient represented by the field at unit scale.
2. Choose **Import 1D map…**. Check the displayed sample count and length. Review **Cold bore radius**. Import removes the separate tube profile and preserves its clear radius if no aperture override exists.
3. Inspect the transit curve. Use **Export axis CSV…** to review every sample or **Export EDZ…** for binary exchange. These exports contain the section field at unit drive. The project stores imported samples directly. Review the project and exports before sharing.
4. **Use analytic field** removes the embedded map and regenerates a field from the analytic inputs. Keep a saved copy if you need to recover the original profile.

> **Calibration matters.** A map supplies signed electric fields in MV/m at unit drive. Changing **Gradient** updates the operating gradient label, programmed gradient cap and surface field estimate. The map samples stay unchanged. To apply a lower physical field, reduce **Field scale**. Check the unit-drive calibration first, particularly for normalized or dimensionless input data.

| Input format | Layout |
| --- | --- |
| Axial table | UTF-8, comma or whitespace separated. Supply increasing, uniformly spaced z in m and signed Ez in MV/m. Optional headers are `z_m,ez_mv_m`, `z[m],Ez[MV/m]` or `z[m],E[MV/m]`. Empty lines and text after `#` are ignored. |
| ASCII EDZ | First line contains the interval count n and length in m. The next line gives the normalization. Follow with n + 1 samples, one per line. |
| Binary EDZ | Little-endian signed 32-bit interval count, 64-bit floating-point length and normalization, then n + 1 single-precision values. Export writes normalization 1. |

Both EDZ readers divide each sample by the finite, nonzero normalization. The axial table uses the distance from first to last point, discards the original z offset and checks positions to 10⁻⁶ of one grid spacing. Input files can occupy up to 8 MiB. Use 2–100,001 finite samples, a length of 10⁻⁶–100 m and a nonzero maximum absolute field up to 10⁶ MV/m. Match the [Orion reference maps](../../examples/Orion/README.md) against their generating equations to check units and polarity.

## Transit time factor

Choose **RF & fields → Transit time factor** before a run. The plot uses the selected section’s unit-drive field at constant particle velocity. **Geometric β**, **Frequency**, **Cells per cavity** and the analytic **Gradient** edit the actual section. For an imported map, the frequency changes the transit phase. Geometric β, cell count and mode enter the active length calculation while the sampled shape and map length stay fixed.

- **Auto** samples 128 intervals from 0.3 βg to min(1, 2 βg), includes βg and refines an interior maximum locally.
- Edit **Start β**, **End β** or **Step Δβ** to use a common custom grid across section previews. Require 0 < start < end ≤ 1, positive step and at most 4,097 points. Both endpoints appear, so the last interval can be shorter. Use a finer grid around narrow peaks or zeros.
- Choose **TTF**, **Voltage** or **E₀T** in **Plot**. The dot and cards mark the highest sample. Hover for values, drag to zoom, or click **Reset** to restore the axes. Select a row under **Table** and return to the plot to locate it.
- **Export** saves all samples as CSV or the plot as PNG, SVG or PDF. After **Run design**, compare sections under **Results → Plots → Transit time factor**. The results use automatic grids independent of the preview selection.

![Transit factors from two analytic cavity families plotted against velocity](../media/transit.png)

The [preview calculation](../../engine/synpower.h) integrates the signed cubic field profile E(z) of length L. Let ω = 2πf and measure z from the entrance. The voltage uses the magnitude of a complex integral. The denominator for TTF uses the absolute field integral so opposing gap polarities do not cancel the normalization.

```text
V(β) = |∫₀ᴸ E(z) exp[i ωz/(βc)] dz|        MV
Vabs =  ∫₀ᴸ |E(z)| dz                      MV
TTF  = V(β) / Vabs                         dimensionless
E₀T  = V(β) / Lₐ                          MV/m
```

The **Cavities** table uses the actual accelerating trajectory. Its `ttf` equals work voltage / (field scale × Vabs). Velocity can change substantially within a cavity. Compare the constant-speed preview and tracked value with that difference in mind.

## Phase and limits

### Set gradient and operating limits

For a 5 MV/m analytic family with a 4 MV/m maximum, set **Gradient** to 5 and **Field scale** to 0.8. For a map calibrated at 5 MV/m, use the same scale. The bound applies to every cavity in the family. A [program](#program) can impose a lower ceiling for selected periods. Surface field estimation is optional.

| Control | Use |
| --- | --- |
| RF field | **Automatic** searches for a feasible common scale in each period. **Fixed** applies the supplied scale and selects full periods. An explicit replay supplies individual phases and scales. |
| Field scale | 10⁻⁶–1 for the section. Explicit fixed replay settings allow scales up to 100. |
| Beam power | Maximum per cavity, 10⁻⁶–10⁹ kW. With positive current magnitude I in mA, gain ΔW in MeV per particle and charge number q, beam load is I ΔW / abs(q) in kW. Zero current gives zero load. |
| Phase advance | Maximum longitudinal phase advance per focusing period, 0.1–179.99°. |
| Advance step | Limit on the absolute change in longitudinal advance per metre between consecutive periods, 0–10,000°/m. Zero disables the ordinary step constraint. |
| Entry advance | Initial reference rate, 0–10,000°/m. Set a positive value to enforce continuity at injection. A supplied positive reference takes precedence at the start of a section. |

The [automatic solver](../../engine/syncontrols.h) tries the cap, searches downwards for a feasible drive if needed and refines the upper edge by bisection. The search samples more densely when reflected power or detuned forward power can impose a lower bound. Inspect `limit` in the period table for the active constraint. A failure to find a feasible scale describes the numerical search and its settings. It cannot rule out every narrow feasible interval.

Fixed operation can report warnings for phase stability, power and other exceeded limits while continuing the run. Check **Results → Checks** even when the energy target is reached. A stopped reference particle or unresolved trajectory still halts the calculation.

Under **Sections → Structure → End condition**, **Full periods** can overshoot. **Trim last** reduces the final period drive or the last required group of periods if the target was already reached inside that group. **Balance RF** tries several drive shapes across up to the larger of four periods and the required period multiple, bounded by the installed length. It tests uniform reduction, a taper and, for **Peak load**, leveling based on positive nominal peak loads. Candidates are checked again on the changed orbit. **Fewest cavities** in this control favors a short adjustment at the end of the existing lattice. To vary installed counts, use [Optimization](optimization.md).

### Select the phase law

Use degrees between −89.9999° and 0° for **Initial phase**, **Final phase** and the optional **Phase limit**. A limit of −18° permits −25° and excludes −15°. The two acceptance laws use **Final phase** as the upper phase bound when the limit is blank.

| Law | How the code generates a schedule |
| --- | --- |
| Linear ramp | Start at the initial phase. Move toward the final value by **Phase step** (0–90°) per cavity, then hold the final phase. Zero step keeps the initial phase. |
| Phase acceptance | Use one phase per period. For entrance momenta p₀ at the section and pⱼ at period j, the unclipped target is φ₀ (p₀/pⱼ)³⁄⁴ Fⱼ. The final phase must be at least the initial phase. |
| Bucket area | Use a negative initial phase to establish a positive reference area A₀, or carry an area from the previous section. Solve for a common phase in each period to reach A₀ Fⱼ. |

**Acceptance** ranges from 1 to 200%. With j = 0 for the first period, Fⱼ = 1 + (Acceptance/100 − 1) min(j/10, 1). A setting of 90% reaches 0.9 in the eleventh period. At 100%, the phase-acceptance law still changes with momentum.

The [bucket calculation](../../engine/syncontrols.h) combines the period’s effective cavity voltage phasors and divides their resultant magnitude times abs(q) by period length. It uses this constant gradient and the entrance momentum in a smooth longitudinal separatrix model. The period table reports full phase width in degrees, energy half-height in MeV and area in MeV·ns. Area matching records the target and percentage error. Errors above 0.002% in magnitude invoke the conflict policy. These values describe the smooth model only. Particle capture and loss require additional analysis.

### Cross a section boundary

**Carry over** is available after the first section. **None** uses the new initial phase. **Phase** takes the preceding cavity’s solved synchronous phase. **Reference → RF degrees** keeps the angle, while **Time** multiplies it by the new frequency divided by the old. For example, −20° at 200 MHz becomes −40° at 400 MHz with **Time**. **Bucket area** uses the previous period’s area as the reference for the bucket-area law.

**Enforce advance continuity** requests the entry rate or the preceding stable period’s rate within 0.01°/m. The ordinary step bound applies after the first period. With a nonzero step and no explicit entry rate, an omitted `advance_continuity` key can still use the previous section’s rate for the step check. Explicitly set it to false in JSON to suppress that fallback.

**On conflict → Reject** treats an infeasible transition as a constraint failure. **Warn** records notes for phase clipping, advance mismatch or area mismatch. Other hard caps still apply. An automatic drive reduction can satisfy an upper bound and still miss the lower side of a continuity band. Check the reported advance change, target and any trim near that boundary.

## RF power

### Calibrate the cavity

Choose **Cavity calibration → Input**. **Disabled** removes the calibration, loaded-Q settings, detuning and associated forward and reflected limits. Beam loading remains available. The surface model is independent.

| Input | Interpretation |
| --- | --- |
| R / Q | Supply the reference ratio in Ω, 10⁻¹²–10¹². At unit drive calculate U₀ = Vref² / [ω (R/Q)ref] using the constant-speed voltage in volts. Avoid a transit null at the reference velocity. |
| Stored energy | Supply U₀ directly in joules, 10⁻¹²–10¹², for the map at unit drive. |
| Reference β | Defaults to geometric β. Range 0 < β ≤ 1. This sets Vref for calibration. |
| Detuning | Signed frequency offset Δf in Hz bounded by ±1% of RF frequency. Default zero. |
| Forward limit and Reflected limit | Optional positive caps up to 10¹² kW per cavity. Clear a limit to disable it. |

**Loaded Q → Fixed** uses one value for the section. **Scan** tries 2–256 logarithmically spaced values, including the lower and upper bounds, and chooses the smallest reflected power **for each cavity**. Use 1 ≤ lower < upper ≤ 10¹⁴, with the same overall range for a fixed value. Ties keep the first value. Switching from scan to fixed initializes the fixed Q to the geometric mean. A separate [parameter grid](../../resources/examples/loaded-q-grid.json) with a `ql` axis tries a common fixed Q for the selected section at each design trial.

The [RF calculation](../../engine/synpower.h) always uses the work phase φ and tracked work voltage V. Use volts, amperes, hertz and joules below. With field scale a, U = U₀ a² and B = ωU. The reported cavity R/Q is V²/B and can differ from the reference ratio as the particle velocity changes.

```text
x = (V I / B) cos φ
y = 2 Δf/f + (V I / B) sin φ
Forward power   = B Qₗ [(x + 1/Qₗ)² + y²] / 4000    kW
Reflected power = B Qₗ [(x − 1/Qₗ)² + y²] / 4000    kW
```

**Check the power balance.** Run [RF and section transitions](../../resources/examples/transitions.json). In **Results → Data tables → Cavities**, the first cavity has Qₗ ≈ 1,995,262 and a scale of 0.732592. Subtracting 0.000958 kW reflected from 4.717288 kW forward gives 4.716330 kW beam loading. The relation follows from the steady-state equations. They omit wall losses, filling transients and amplifier reserve.

### Optional peak surface field

**Surface field → Disabled** lets you control gradient without specifying a peak field. **Peak ratio** accepts a positive value up to 10⁶. **β fit** uses the ratio k₁/βg + k₂ βg − 1.02. Both coefficients lie in 0–100 and the result must be positive. The predicted surface field is the ratio times the scaled gradient. Set a positive **Peak limit** up to 10¹² MV/m to constrain the result, or leave it blank to report the estimate alone. The first cavity in the power example uses a ratio of 2.5 and gives 9.15739 MV/m. A one-dimensional axial map cannot independently determine the surface peak.

## Program

Use **Create program…**, **Edit program…** or **Import CSV…** to vary limits and focusing targets along one section. In **Table**, choose **Sample by**, enable controls, double-click values and use **Add row** or **Remove row**. Click **Apply** after checking the coordinates. Use **Remove program** to restore the section controls.

Sampling occurs once at the entrance of each period. Use exactly one coordinate in the first column. Add one to three control columns, with no duplicate headings.

| CSV header | Type and range |
| --- | --- |
| `period` | Section-local period number, integer 1–1,024. |
| `s_m` | Distance from the section entrance, 0–10⁸ m. |
| `energy_mev` | Particle kinetic energy at the period entrance, 10⁻⁵–10⁸ MeV. |
| `beta` | Particle velocity ratio strictly between 0 and 1. |
| `gradient_mv_m` | Ceiling of 10⁻⁵–1,000 MV/m. In automatic mode the scale cap becomes the smaller of the section scale and this ceiling divided by nominal gradient. |
| `advance_deg_m` | Longitudinal ceiling of 10⁻⁶–10,000°/m. **Match programmed advance** also requests agreement within 0.01°/m. |
| `transverse_deg` | Transverse target of 1–175° per period. |
| `transverse_deg_m` | Alternative transverse target of 10⁻⁶–10,000°/m. After multiplying by the period length, the target must be 1–175°. |

Use at most one transverse column. It requires enabled optics, **Matched** focusing and no fixed per-period magnet settings. Programs cannot coexist with individual replay drives. For energy and velocity coordinates, a change in upstream acceleration can change which rows contribute to each period.

**Linear** interpolates between adjacent rows. **Hold** uses the latest row whose coordinate has been reached. Outside the range, either choice uses the nearest endpoint. Provide 1–1,024 rows with strictly increasing coordinates in a UTF-8 CSV up to 512 KiB. Use the exact lowercase headers and numeric values. CSV preserves the table only. The editor’s **Save copy…** saves JSON with interpolation and matching options. Check these settings again after importing CSV.

Try the [Orion](../../examples/Orion/README.md) **Bridge** section with this two-row table and **Linear** interpolation.

```csv
period,transverse_deg_m
1,48
9,42
```

The first two local periods are global periods 22 and 23 in the baseline. Their prescribed rates decrease from 48 to 47.25°/m, while their lengths increase from 0.798509 to 1.242017 m. The requested angles are therefore 38.33° and 58.69°. Under **Results → Phase advance**, switch units to separate a change in the focusing target from a change in period length. The exported period rows retain `program_*` values for direct checks.

## Tracking and phase conventions

Under **Beam → Tracking**, **Steps per interval** selects 1–16 fourth-order Runge–Kutta steps per pair of neighboring map samples. The [tracker](../../engine/synphysics.h) uses cubic Hermite interpolation with centered interior slopes and one-sided end slopes. Write W for kinetic energy in MeV per particle, M for rest energy in MeV, q for signed charge number, a for field scale and θ for local RF phase in radians.

```text
pc       = √[W(W + 2M)]
β        = pc / (W + M)
dθ/dz    = ω / (βc)
dW/dz    = q a E(z) cos θ
dS/dz    = q a E(z) sin θ
```

The sine integral S starts at zero. Let X = Wout − Win. The phase solver adjusts entrance angle θin to satisfy the selected **Phase model**.

| Phase model | Definition | Associated effective voltage |
| --- | --- | --- |
| Work phase | atan2(S, X) | hypot(X, S) / abs(q) |
| Energy slope | atan2(−∂X/∂θin, X) at fixed incident energy and drive | hypot(X, ∂X/∂θin) / abs(q) |

Derivatives use radians. The table displays phases in degrees. **Entry phase** gives the local cosine phase at the cavity entrance. **RF offset** subtracts ω times the arrival time from that phase and wraps it by a full turn. The tracked work and slope phases can differ because the particle accelerates during transit.

Changing the **Phase model** selector reinterprets existing input angles. To preserve a solved trajectory, save the design first and click **Convert to energy slope** or **Convert to work phase** in **Beam**. The [converter](../../engine/studies.cpp) builds a fixed replay, retaining the cavity scales, period counts and applicable magnet strengths. It removes synthesis programs and sets the input optics explicitly when optics is enabled. It checks RF offsets, energies and times at every cavity. Conversion can fail if the alternate phase is out of range or leads to another solution. Use **Edit → Release replay settings…** to resume automatic design. Review focusing and restore any desired programs from your saved design.

**Longitudinal stability.** The solver propagates the phase–energy Jacobian across the cavity and intervening drifts. For a period matrix A with abs(trace A) < 2, the phase advance in radians is arccos(trace A / 2). Divide its value in degrees by that period’s actual length for °/m. The [synthesis code](../../engine/synthesis.cpp) uses this phase–energy trace for the limit. The additional `advance_zp_deg` and `advance_midpoint_deg` diagnostics use other coordinates or observation planes. A missing angle indicates an unstable or marginal period. Do not treat it as zero advance.

### Resolution and failure checks

| Symptom | What to check |
| --- | --- |
| Half-cycle step, under-resolved injection or matrix determinant error | Increase **Steps per interval** and compare the run with another refinement. Each step must advance less than π radians. Cavity and period determinants are checked against unity with tolerance 0.001. |
| Too many integration steps | Allow at most 200,000 steps per cavity and 400,000 per period with optics enabled. Check the sample count and cavities per period together. Preserve narrow gaps when resampling. |
| No traversable phase or stopped reference particle | Check energy per particle, polarity, field normalization, voltage nulls and the requested phase. Inspect the transit curve near the actual entrance velocity. |
| No feasible scale or a missed advance target | Inspect beam loading, detuning, reflected power, the programmed cap and the final trim. A rate in °/m must be multiplied by the current period length before comparing it with a per-period limit. |
| Unexpected peak after a map change | Check position units, frequency, cell count, geometric β, mode, scale and calibration. Compare full-resolution axis CSV files. Increasing integration steps cannot recover missing field samples. |

## RF amplitude errors

Open **Optimization → RF studies**. Set **Trials** (1–100,000), **RMS error (%)** (0–100), **Distribution** and **Random seed** (signed 32-bit integer). The defaults are 32 trials, 0.5% RMS, Gaussian and seed 17. **JSON** lets you save these settings separately. Click **Run study**.

Each trial holds the nominal drive offsets and lattice fixed. Every cavity independently receives a multiplier 1 + ε. The Gaussian uses the requested fractional RMS as σ. The uniform distribution spans ±√3 σ. A nonpositive amplitude fails that trial. Changes in transit time affect downstream entry phases. The study tracks longitudinal response without retuning, transverse error propagation or space charge.

Inspect **Unperturbed trial** first. Under **RF error trials**, compare energy deviation in MeV, time deviation in ps and maximum absolute entry phase slip in degrees. Inspect the failed cavity and reason on any unsuccessful row. **RF error statistics** uses successful trials only, with sample standard deviations when at least two succeed. Record the failure count alongside the spread. Set RMS error to zero for a repeatability check. Export the design to retain `trials.csv` and the complete result JSON.

[Results and diagnostics](results.md) · [File formats and exchange](files.md) · [Input validation rules](../../engine/project.cpp)
