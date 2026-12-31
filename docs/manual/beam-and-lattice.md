# Beam, sections and transverse optics

[Manual](README.md) · [Desktop](desktop.md) · [First design](../../lessons/first-linac/README.md) · [Orion study](../../examples/Orion/README.md) · [Verification](../../VALIDATION.md)

Use **Beam** to set the reference particle and initial distribution. Use **Sections** to define a sequence of RF cavities, magnets and drifts. A **period** is one focusing cell. A **cryomodule** is a cold assembly. One period may contain several cryomodules, or one cryomodule may contain several periods. The distinction determines what you see in the schematic and how the solver counts hardware.

- [Set the beam](#set-the-beam)
- [Build and edit sections](#build-and-edit-sections)
- [Choose a lattice and count cavities](#choose-a-lattice-and-count-cavities)
- [Set spacing and apertures](#set-spacing-and-apertures)
- [Choose how a section ends](#choose-how-a-section-ends)
- [Inspect the schematic](#inspect-the-schematic)
- [Set magnet strengths](#set-magnet-strengths)
- [Read phase advance](#read-phase-advance)
- [Check beam size and clearance](#check-beam-size-and-clearance)
- [Understand the transport calculation](#understand-the-transport-calculation)
- [Diagnose a design](#diagnose-a-design)

## Set the beam

**File → New project** opens a blank four-page form. It creates a first section with an analytic cavity, external focusing, a phase ramp and either matched or disabled transverse optics. The [first design lesson](../../lessons/first-linac/README.md) gives values for every field. After creating the project, choose **Beam** to edit it. **Section sequence** lists each lattice, frequency, geometric β, gradient and target. Click a section name to edit that row.

### Reference particle

| Control | Meaning and accepted input |
| --- | --- |
| Preset | **Proton** sets 938.27208816 MeV and +1. **H⁻** sets 939.2943081 MeV and −1. **Custom ion** leaves the values for you to edit. Presets retain input energy and current. |
| Rest energy | `beam.mass_mev`, 0.001 to 10⁷ MeV per particle, including the full ion mass for an ion beam. |
| Charge | `beam.charge`, signed integer multiple of the elementary charge, −200 to +200 excluding zero. |
| Input energy | `beam.energy_mev`, kinetic energy per particle, 10⁻⁵ to 10⁸ MeV. Multiply an energy in MeV/u by the ion mass in u before entering it. Apply the same convention to section targets. |
| Current | `beam.current_ma`, magnitude of electrical beam current, 0 to 10⁵ mA. Use the charge field for the sign. |

Let $W$ be kinetic energy and $M$ be rest energy in MeV. The code uses $P=pc=\sqrt{W(W+2M)}$, $\gamma=1+W/M$ and $\beta=P/(W+M)$. Here β is the particle speed divided by the speed of light. The cavity’s geometric β and the Twiss β below have separate meanings.

For charge number $q$, beam loading per cavity in kW is $I_{\rm mA}\Delta W_{\rm MeV}/|q|$. At fixed drive, changing the current changes the calculated loading. With automatic RF, a power limit can also alter the selected drive and the installed period count. The linear optics calculation has no space-charge force.

### Transverse optics

Enable **Track transverse optics** for magnet matching, X and Y phase advances, transported beam sizes and aperture checks. Disabling this option removes the project’s `optics` object. Re-enabling it starts with defaults. Use **Undo project change** to recover earlier values. A program with transverse targets or explicit per-period magnet settings requires optics to remain enabled.

| Control | Default and range | Effect |
| --- | --- | --- |
| Input Twiss | **Matched** or **Manual** | Matched uses the first period’s stable local solution in each plane. Manual accepts independent α and β for each plane. |
| Horizontal εₙ and Vertical εₙ | 0.2 mm·mrad each, 10⁻⁸ to 10⁵ | Normalized rms emittance, `optics.emit_x` and `emit_y`. Enter the rms values directly, without the envelope multiplier. |
| Envelope | 4σ, 0.1 to 100 | `n_sigma` sets the multiple of beam size used for clearance. The rms sizes on the plot retain their original scale. |
| Horizontal α and Vertical α | 0 each, −10⁴ to 10⁴ | Dimensionless manual Twiss inputs, `alpha_x` and `alpha_y`. Positive α gives negative position–slope covariance. |
| Horizontal β and Vertical β | 1 m each, 10⁻⁶ to 10⁶ m | Manual Twiss functions, `beta_x_m` and `beta_y_m`. Each value must be positive. |

**Input Twiss** determines the beam entering the first period. **Strength → Matched** in a section determines that section’s magnet settings. You can transport a manually specified beam through automatically matched magnets. The beam propagates continuously across section boundaries, even when the next section has a different local match.

### Tracking

- **Steps per interval** (`substeps`) accepts 1–16 Runge–Kutta steps between adjacent field samples. A map with 49 samples and 4 substeps uses 192 steps per cavity. The mesh limit is 200,000 steps per cavity, and transverse optics allows 400,000 RF steps per period. To check convergence, double the steps and compare energy, phases, extrema and hardware count.
- **Phase model** (`phase_model`) selects **Work phase** or **Energy slope**. Work phase uses the cosine and sine integrals of the field along the accelerating trajectory. Energy slope replaces the sine integral by the negative derivative of the energy gain with respect to entrance phase in radians. Changing the selector gives the existing numbers the selected interpretation.
- **Convert to energy slope** or **Convert to work phase** solves the design, reconstructs the phase in the other convention at each cavity and verifies the orbit by replay. On success, the new project has fixed period counts and cavity drives. With optics enabled it also records manual input Twiss and the individual magnet settings. Save the editable original first. The converted solution omits the synthesis program and several phase and end-condition rules. Conversion can fail if the required phase lies outside the supported branch or replay alters the orbit.

## Build and edit sections

A valid project contains 1–16 sections and can install up to 1,024 cavities across the machine. Click a tab above the schematic to select the active section. Finish an edit by pressing Return or moving focus. Geometry distances shown in **mm** are stored in **metres** in project JSON. For optional fields, clearing an override can restore its inherited value. Enter zero to request a zero-length gap explicitly.

| Action | What changes |
| --- | --- |
| **Add section** | Appends a section with suggested settings from the last section. A preceding map or tube profile can carry over the full section model. Review its settings and target. |
| **Duplicate section** | Inserts a copy after the active tab. Between two existing targets the suggested energy is their midpoint. An appended target increases by the larger of 2 MeV and half the previous target. |
| Drag a tab or use **Edit → Move section left / right** | Reorders section models. Target energies stay at their positions. Recheck phase and acceptance continuity, transition targets and any grid axes identified by section number. |
| **Remove section…** | Deletes the selected section after confirmation. The final remaining section cannot be removed this way. A new first section loses carry settings that require a predecessor. |
| **… → Section JSON** | Edits one section with whole-project validation. Use **Edit → Advanced project JSON…** for changes spanning several sections. |
| **Release replay settings** | Removes explicit RF drives, magnet rows and fixed period counts for the chosen section or all fixed sections. RF returns to automatic. Maps and section focusing controls remain. Review **Strength** before running. |

Both addition and duplication drop explicit replay settings and fixed period counts. To preserve a particular installed design, save a copy before editing it.

### Structure → Accelerating section

| Control | Meaning |
| --- | --- |
| Name | `name`, 1–100 printable characters with at least one non-space character. |
| Target energy | `target_mev`, 10⁻⁵ to 10⁸ MeV per particle. Each target must exceed the preceding target and the first must exceed injection. For an automatic count the incoming energy must also lie below the target. |
| Frequency | `frequency_mhz`, 0.01 to 100,000 MHz. Sets RF phase evolution and the analytic cell-length scale. |
| Geometric β | `beta_g`, 0.0001 to 0.999999. The analytic half-wavelength scale is $\beta_g c/(2f)$ with $f$ in Hz. An imported map keeps its supplied length. |
| Gradient | `gradient_mv_m`, 10⁻⁵ to 1,000 MV/m. Sets the reference gradient for analytic generation, reported scaled gradient and programmed gradient limits. An imported map retains its own field samples. Check its normalization and RF scale before changing this number. |

## Choose a lattice and count cavities

In **Structure → Lattice structure**, select the lattice. The table shows beam order with **Mirror the period** off. An RF group contains one or more cold modules with the requested drifts. Q1 and Q2 identify strength settings. SOL denotes a solenoid.

| Lattice | External period in beam order | Module count per period | Internal option |
| --- | --- | --- | --- |
| Doublet | Q1 → gap → Q2 → RF group | $m$ | Yes |
| Triplet | Q1 → gap → Q2 → gap → Q1 → RF group | $m$ | No |
| FODO | Q1 → RF group → Q2 → RF group | $2m$ | No |
| Solenoid | SOL → RF group | $m$ | Yes |

**External focusing.** Set **Modules / period** to an integer $m$ from 1 to 8. For FODO the field reads **Modules / half period**. Set **Cavities / module** to a single integer 1–16 or a repeating list such as `1-2-1`. Every module within a period receives that period’s count. For FODO with two modules per half and three cavities per module, one period contains four modules and twelve cavities.

**Internal focusing.** Set the lattice to Doublet or Solenoid and the module count to 1. Open **Spacing & placement** and enable **Internal focusing**. Set **Periods / module** to 1–16. Each period places its magnets and cavities inside the assembly. **Cavities / period** now specifies one count for that period. Switching to Triplet or FODO removes the internal grouping.

**Repeating counts.** The editor accepts up to 16 entries, each an integer from 1 through 16. A single number removes the pattern. In JSON, `cavity_pattern` overrides `cavities` and repeats from its first entry at each section entrance. The editor writes the first entry to `cavities`. A locked count indicates explicit replay settings. Release those settings first if you intend to redesign the section.

### Change the number of cavities in one section

In the [Orion baseline](../../examples/Orion/Orion.json), **Capture** has one cavity in each of four periods per module. Its twelve installed periods form three modules with twelve cavities. In **Bridge**, `1-2-1` and three periods per module give four cavities per module. Nine periods yield three modules and twelve cavities.

![Orion Bridge cryomodule with three solenoids and four cavities in a 1-2-1 pattern](../media/bridge.png)

1. Open **File → Examples → Orion · 174 MeV proton linac**. Select **Sections → Bridge → Cryomodule**.
2. Under **Structure**, change **Cavities / period** from `1-2-1` to `1-2-2`. Press Return. Each module gains a cavity in its last period.
3. Leave **Period multiple** at 3 and **End condition** at **Trim last**. Click **Run design**.
4. Under **Results → Data tables → Sections**, check that Bridge still reaches 62 MeV with three modules. The new layout uses 15 cavities in Bridge and 79 in the machine. The module length rises from 2.839 to 3.283 m. The solver reduces RF drive in the final group.
5. Use **Edit → Undo project change** and rerun to restore the 76-cavity baseline before following the phase-advance example below.

## Set spacing and apertures

Open **Sections → Spacing & placement**. The following distances accept 0 to 100,000 mm unless a different range is shown. Enter clear lengths between element faces. Each RF element spans its complete axial field length, including any field extensions.

| Control | JSON key | Placement |
| --- | --- | --- |
| Cavity gap | `gap_m` | Between successive cavities in a module or internal period. No gap follows its final cavity. |
| Alternate gap | `gap2_m` | Replaces the second, fourth and subsequent even gaps. The sequence restarts in each module or internal period. If absent, every gap uses **Cavity gap**. |
| Magnet to module | `magnet_to_module_m` | From the magnet group to the first module, or directly to the first cavity for internal focusing. Inherits **Default warm gap**. |
| Module to magnet | `module_to_magnet_m` | Optional drift after the final module or internal cavity group. Absent means no extra drift. FODO applies the directional pair in each half. |
| Entrance drift and Exit drift | `module_in_m`, `module_out_m` | Cold end spaces inside each external module. Each inherits **Default end gap** independently. |
| Module gap | `module_gap_m` | Warm space between adjacent modules within one external RF group. Inherits **Default warm gap**. |
| Section tail | `tail_m` | Added once after the last period. It affects total length, flight time and envelope transport. The local phase calculation and period length exclude this drift. |
| Default warm gap | `warm_gap_m` | 150 mm when omitted. Applies where the magnet-to-module or module gap lacks an explicit value. |
| Default end gap | `end_gap_m` | 75 mm when omitted. Applies where the external entrance or exit drift lacks an explicit value. |
| Mirror the period | `mirror_period` | Reverses element order within each period, including the directional gaps. The alternating gaps retain their physical lengths. The section sequence and the tail stay in place. |
| Length limit | `max_module_m` | **Metres**, 0–1,000. Blank or zero disables the limit. The solver checks the longest complete module over the repeating layout, including groups that cross a pattern boundary. |
| Cold bore radius | `aperture_m` | 0.01–1,000 mm. Defaults to the cavity radius or the minimum tube-profile radius. Applies to the RF span and cold drifts. |
| Magnet bore radius | `focusing.aperture_m` | 0.01–1,000 mm, default 30 mm. Applies to magnets, warm drifts and section tails. Internal magnets also use this radius. |
| Macro periods | `macro_periods` | Integer 0 or 1, default 1. Exported as the second numeric argument of the `LATTICE` card. Changing it leaves the simulated hardware counts unchanged. |

For an external module, add both cold end drifts, the full RF spans and the actual inter-cavity gaps to obtain its cold length. For an internal module, sum the complete grouped periods including magnets and internal drifts. The **Length limit** applies to this quantity. Compare `module_m` in the section results with the actual module you selected in the drawing when a pattern gives different module lengths.

## Choose how a section ends

With **Fixed periods** blank, synthesis adds periods until the section reaches its target and the count satisfies **Period multiple**. All three end conditions use the current lattice. RF balancing and hardware search answer different questions.

| Control | Solver behavior |
| --- | --- |
| **Full periods** | Keeps full periods at the selected operating settings. The final energy may exceed the target. The next section receives that actual energy. |
| **Trim last** | Selects automatic RF and clears the fixed count for a normal editable section. If the last allowed period crosses the target, its RF scale can fall to reach it. If a required group crosses earlier, the solver reduces the final group’s drives together and checks the constraints again. |
| **Balance RF** | Uses automatic RF and an automatic count. Tests uniform and tapered drive reductions over the last one to `max(4, period_multiple)` periods, bounded by the installed count. Recomputes the trajectory and checks each proposed solution. |
| **Balance goal** | **Fewest cavities** favors adjusting a short final group. The implementation counts reduced-drive periods. **Peak load** considers peak beam loading and can also level the positive loads. Both goals retain the installed hardware count. To change hardware, use [Optimization](optimization.md). |
| **Period multiple** | `period_multiple`, 1–16, defaults to the number of periods per module for internal focusing and 1 otherwise. For internal focusing choose a multiple of the grouping. To finish both a module and a repeating pattern, use a common multiple of the group and cycle lengths if one fits. |
| **Fixed periods** | `period_count`, 1–1,024, in **Spacing & placement**. Hidden in **Balance RF** mode. Specifies the number of periods to install. The solver stops at that count regardless of energy and skips target trimming. Internal modules must be complete. A shortfall or conflict with **Period multiple** can generate a warning. Clear this field to resume automatic counting. |

## Inspect the schematic

![Orion after the pattern search, with five sections, 18 modules, 37 periods and 70 cavities](../media/structure.png)

*The optimized Orion layout. The baseline has 76 cavities. The top ruler spans the complete machine. Each lower row expands independently to fit the window.*

| View | What to inspect |
| --- | --- |
| **Period** | One focusing period, with its magnets and gaps. Use the P selector to inspect positions in the sequence. |
| **Cryomodule** | One cold assembly. Internal magnets appear here. External magnets and warm gaps appear in **Period**. Use the CM selector to change modules. |
| **Full cycle** | A complete repeating cavity pattern. This view appears when the pattern has more than one entry. |
| **Full section** | All installed periods and the section tail. |
| **Entire structure** | Total inventory and length, the common ruler, and one selectable row per section. Click a row or focus the drawing, press Up or Down and then Return or Space to open that section. |

When the installed count is unknown, the selectors show distinct template positions. A fixed period count makes installed positions available immediately. For example, a three-period pattern grouped two periods at a time needs six periods to show all alignments. After a run the selectors use installed counts. If a required count is unknown, choosing **Full section** or **Entire structure** starts a calculation. Editing the project invalidates the earlier automatic counts.

Switching from **Period** to **Cryomodule** selects the containing module or the first module in that period. The reverse selects the first corresponding period. The detail ruler starts at the selected view’s entrance. The schematic numbers cavities from the section entrance. Results tables use machine-wide indices.

Hover over elements for dimensions. Click a cavity to open **RF & fields**, a magnet to open **Structure**, or a drift to open **Spacing & placement**. Use the individual controls to change distances. You can drag section tabs to reorder sections. Each section’s internal ordering follows its lattice template. Magnet colors and cavity outlines are illustrative. Read the signed settings from the results.

## Set magnet strengths

Open **Sections → Structure → Quadrupole focusing** or **Solenoid focusing**. Keep **Track transverse optics** enabled to calculate strengths. With optics off, magnet lengths and spacings still contribute to period length and longitudinal transport.

| Control | Meaning and range |
| --- | --- |
| Strength | **Matched** solves each period for the requested local phase advance. **Fixed** uses the supplied signed settings. Explicit `magnet_settings` rows take precedence during replay. |
| Phase advance | `focusing.target_deg`, default 50°, valid 1–175° per complete focusing period. A transverse program replaces this control with a button that opens the program. |
| Gradient limit and Field limit | `max_gradient_tm`, 10⁻⁵–10,000 T/m, default 80 T/m. `max_field_t`, 10⁻⁵–100 T, default 12 T. A match above the limit fails. Excess supplied strengths generate warnings. |
| Q1 gradient and Q2 gradient | Fixed signed values `quad1_tm` and `quad2_tm`, −10,000 to +10,000 T/m. Defaults +10 and −10 T/m. The outer two magnets of a triplet share Q1. |
| Field | Fixed signed solenoid field `solenoid_t`, −100 to +100 T, default +2 T. |
| Magnet length | `length_m`, 0.1–10,000 mm in the editor, default 200 mm. Applies to each magnet. |
| Magnet spacing | `spacing_m`, 0–100,000 mm, default 100 mm between adjacent quadrupole faces in a doublet or triplet. FODO separation follows the intervening layout. |
| Bore radius | The magnet aperture. Solenoid and FODO show it here. All lattices show **Magnet bore radius** in **Spacing & placement**. |
| Reverse polarity | `reverse`, in **Spacing & placement** for matched quadrupoles. Reverses the signs of the normalized Q1 and Q2 strengths. For fixed magnets enter the desired signs directly. |

Use **RF & fields → Program** to vary the transverse target in `transverse_deg` or `transverse_deg_m`. A rate in degrees per metre is multiplied by the actual length of each period. The resulting angle must lie within 1–175°. The separate `advance_deg_m` column concerns longitudinal motion. See [RF and field controls](rf.md) for program axes and interpolation.

## Read phase advance

Run the design. Choose **Results → Phase advance** or use **View → Phase advance per period** and **View → Phase advance per metre**. Select a section, toggle **Horizontal X**, **Vertical Y** and **Longitudinal Z**, and hover over the same period in both views. The default horizontal coordinate is the period midpoint. Find the corresponding row under **Results → Data tables → Periods**.

![Phase advance per metre across the optimized Orion sections](../media/phase.png)

For each plane, the rate in °/m is the local advance in degrees divided by that period’s length in metres. These are local transfer-matrix diagnostics. Connecting points on a plot does not imply a continuously varying force between periods.

### Check a uniform doublet

Run [First proton linac.json](../../lessons/first-linac/First%20proton%20linac.json) with the original two cavities per module. The first period spans 1.62277 m. Its matched quadrupoles are approximately +5.235 and −5.201 T/m. X and Y both give 50° per period, or 30.81°/m. The longitudinal value is near its separate 85° ceiling. You can check the length independently by adding the two 0.200 m magnets, 0.100 m magnet spacing, 0.150 m warm gap, two 0.075 m cold end gaps, two 0.371385 m RF spans and a 0.080 m cavity gap. The 0.100 m tail enters only once after eight periods.

### Why adjacent periods can alternate

Open the [Orion baseline](../../examples/Orion/Orion.json), run it, then filter the plot to **Bridge**. The first three periods use a `1-2-1` cavity sequence. Its transverse target falls smoothly from 48 to 42°/m over nine periods.

| Machine period | Cavities | Length (m) | X and Y (°/period) | X and Y (°/m) | Z (°/period) | Z (°/m) |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 22 | 1 | 0.798509 | 38.33 | 48.00 | 31.30 | 39.20 |
| 23 | 2 | 1.242017 | 58.69 | 47.25 | 51.67 | 41.60 |
| 24 | 1 | 0.798509 | 37.13 | 46.50 | 27.10 | 33.94 |

The middle period is longer by one 0.348509 m cavity and one 0.095 m gap. Multiplying 47.25°/m by 1.242017 m gives 58.69°. This explains the transverse peak even as the target rate decreases. The longitudinal map also changes with the extra accelerating gap, the phase ramp, drift lengths and the incoming energy. Dividing by length alone need not smooth the Z curve.

For unexpected oscillations, compare cavity count, period length, gradient, phase, entrance energy and active limits at the same indices. Then inspect the envelope and clearance over the complete cycle. A local phase value for one period cannot establish stability over a nonuniform cycle.

## Check beam size and clearance

Open **Results → Plots → Beam envelope** for rms radii and **Aperture margin** for clearance. The **Initial optics** table gives the actual input Twiss values. **Optics summary** lists overall peaks and minimum clearance. **Beam envelope** in **Data tables** gives the local aperture, rms radii, projected emittances and Twiss parameters.

![Rms beam radii through the optimized Orion design](../media/envelope.png)

The solver computes the larger eigenvalue of the covariance of horizontal and vertical positions, including any correlation from solenoids. Its square root is the major rms radius. For local bore radius $a$ and envelope multiplier $n$,

$$
\sigma_{\rm major}^2 =
\frac{\sigma_x^2+\sigma_y^2}{2}
+\sqrt{\left(\frac{\sigma_x^2-\sigma_y^2}{2}\right)^2+\langle xy\rangle^2},
\qquad
{\rm clearance}=a-n\sigma_{\rm major}.
$$

For a 30 mm aperture radius, 4σ envelope and 2 mm major rms radius, the modeled clearance is 22 mm. A negative value triggers a warning. It does not predict a fraction of particles lost. The exported `envelope.csv` may repeat positions at aperture boundaries. At each element the code retains regular samples, its exit and the sampled maxima of the X, Y and major radii. This is a sampled check, with no allowance for assembly tolerances, offsets or halo.

## Understand the transport calculation

The RF solver first determines a reference trajectory. The optics pass uses those cavity drives and a signed local rigidity $B\rho=P/(299.792458q)$ in T·m, with $P$ in MeV. The model assumes a centered, paraxial beam and ideal magnets. It excludes nonlinear transverse fields, space charge, wakefields, misalignments, stochastic scattering and particle loss.

### Linear maps

- For a quadrupole of gradient $G$, the focusing coefficients are $K_x=G/(B\rho)$ and $K_y=-K_x$. For positive $K$ the matrix has diagonal terms $\cos(\sqrt{K}L)$, upper right $\sin(\sqrt{K}L)/\sqrt{K}$ and lower left equal to $-K$ times the upper right. Negative $K$ uses hyperbolic functions with $\sqrt{-K}$. Zero $K$ gives a drift of length $L$.
- For a solenoid, $k_s=B_z/(2B\rho)$ and both Larmor-plane coefficients equal $k_s^2$. The lab-frame covariance also rotates through the magnet. Phase advances use the Larmor-plane maps. Unequal input emittances can produce rotating laboratory projections even with matched Larmor Twiss parameters.
- The axial RF map contributes the same first-order focusing in both planes. The code integrates the accelerating orbit and the momentum-normalized transverse map together with fourth-order Runge–Kutta. It converts the map to mechanical slopes at a field-free exit. The calculation checks the numerical determinant and the exit energy against the longitudinal solution. A one-dimensional field cannot represent arbitrary asymmetric transverse RF forces.

### Local phase and matching

For each plane let $T$ be the product of the element maps through one complete period. In coordinates of position and mechanical slope the determinant can change during acceleration. Write $r=\sqrt{\det T}$ and $h=(T_{11}+T_{22})/(2r)$. A stable local solution requires $|h|<1$. The solver takes $\mu=\arccos h$ for $T_{12}\geq0$ and $2\pi-\arccos h$ otherwise. With μ in radians,

$$
\beta_{\rm Twiss}=\frac{T_{12}}{r\sin\mu},
\qquad
\alpha_{\rm Twiss}=\frac{T_{11}-T_{22}}{2r\sin\mu}.
$$

Matching seeks positive upper-right map entries in both planes. A solenoid search brackets a positive field and bisects the crossing. A quadrupole search adjusts two opposite-polarity strengths with damped Newton steps and several starting points. Each FODO magnet uses the local rigidity at its position, including acceleration through any preceding RF group. A residual above 0.001° fails a match. A failed search can reflect the chosen branch, gradient bound, geometry or requested angle.

The plotted longitudinal angle uses the Jacobian $J$ in RF phase and kinetic energy with fixed drives. The code checks the determinant against unity and uses $\arccos(\mathrm{tr}(J)/2)$ for an absolute trace below two. Outside the stable range a phase is unavailable. The two plotted units use the same period boundaries.

### Propagated beam

For each plane the initial geometric rms emittance in m·rad is $\epsilon=10^{-6}\epsilon_n/(\beta\gamma)$ when the numerical normalized emittance is in mm·mrad. The uncoupled input block for Twiss values $\alpha_t,\beta_t$ is

$$
\Sigma_0=\epsilon
\begin{pmatrix}
\beta_t & -\alpha_t \\
-\alpha_t & (1+\alpha_t^2)/\beta_t
\end{pmatrix}.
$$

The solver propagates a square root of the four-dimensional covariance in $(x,x',y,y')$, equivalent to $\Sigma_{\rm out}=R\Sigma_{\rm in}R^{\mathsf T}$ for the full transfer matrix $R$. Horizontal and vertical projected emittances can change under coupling. A section transition can produce envelope oscillations when the incoming beam and the local periodic Twiss solution differ.

## Diagnose a design

| Symptom | What to check |
| --- | --- |
| Only one cavity is visible | Switch from **Period** to **Cryomodule** or **Full section**. For a variable pattern inspect more than one period. |
| Internal focusing is unavailable | Choose one module per period and a solenoid or doublet. Set the grouping after enabling the option. |
| The target was reached in an earlier section | Check the preceding exit energy. Consider trimming that section or revising its target and allowed stopping points. |
| First period unstable | Check rigidity, charge sign, polarities, units, RF settings and magnet strengths. Manual input Twiss can show transport through an unstable period. It cannot stabilize that period. |
| No magnet match | Verify the requested angle, magnet length, spacing, limits and the length used to convert °/m. For FODO verify the module count in each half. |
| A phase is missing | Check **Track transverse optics**, the selected plane, **Checks** and the period matrix stability. An unavailable angle is distinct from 0°. |
| RF phase steps or determinant checks fail | Check map length and field units, then refine **Steps per interval**. Repeat the calculation to assess convergence. |
| Aperture warning | Locate the minimum clearance in the envelope table. Check the major radius, bore changes, envelope multiple and actual incoming Twiss. Compare the result with an independent optics calculation. |

### Implementation references

[Beam and section controls](../../ui/sections.cpp) · [Section editing](../../ui/inputs.cpp) · [Input validation](../../engine/project.cpp) · [Layout](../../engine/layout.cpp) · [Schematic](../../ui/diagram.cpp) · [Synthesis](../../engine/synthesis.cpp) · [RF balance](../../engine/synbalance.h) · [Transverse transport](../../engine/transverse.cpp) · [Optics tests](../../tests/optics.cpp)
