# GenLinWin topics and verification limits

[Manual](README.md) · [File conversion](files.md#inspect-or-convert-a-genlinwin-file) · [Verification record](../../VALIDATION.md)

This chapter is a guide for readers familiar with GenLinWin. It follows CEA’s [public product overview](https://www.dacm-logiciels.fr/genlinwin) and [software description, Schedule 1, page 8](https://irfu.cea.fr/dacm/logiciels/licencesdacm/GenLinWin_commercial_license.pdf#page=8). Those sources describe the design task, inputs, constraints, transport, outputs and charts. A complete licensed reference manual and paired runs were unavailable for this comparison. Shared terms can have different numerical definitions.

## Find a familiar task

| Task in the published description | Where to start in LinacLab | What to verify |
| --- | --- | --- |
| Select the particle, current and entrance energy | [Beam](beam-and-lattice.md#reference-particle) | Rest and kinetic energies per particle, signed charge, current magnitude |
| Specify successive energy ranges and cavity families | [Sections](beam-and-lattice.md#build-and-edit-sections) | Enter MeV targets directly. To explore β boundaries use a [transition search](optimization.md#optimize-the-transition-between-cavity-families). Compare the realized exit of each section. |
| Choose RF frequency, geometric β and cells | [Cavity geometry](rf.md#analytic-cavities) | Check cell pitch and mode, especially when the source calls equal-polarity operation 2π. |
| Assemble modules and focusing periods | [Lattice and counts](beam-and-lattice.md#choose-a-lattice-and-count-cavities) | Check the order and number of magnets, periods, cavities and modules. Compare explicit distances and the placement of fringes. |
| Generate the field or use a supplied profile | [Field model](rf.md#field-model) | Use the signed on-axis profile at unit drive. Compare the actual integrated voltage and transit curve. Analytic tube fields are approximations. |
| Adjust individual RF settings along the section | [Phase and limits](rf.md#phase-and-limits) | Automatic operation can share an amplitude scale across a period. Check per-cavity phases, drive scales and the chosen finishing rule. |
| Limit field, power and phase advance | [Gradient](rf.md#set-gradient-and-operating-limits) and [power](rf.md#rf-power) | Beam loading, forward power, accelerating gradient and estimated peak surface field are different constraints. Record the active one. |
| Carry acceptance or advance through a transition | [Boundary controls](rf.md#cross-a-section-boundary) | Compare units, boundary planes and phase reference. Record any advisory mismatch. |
| Integrate the accelerating trajectory | [Tracking](rf.md#tracking-and-phase-conventions) | Both descriptions refer to fourth-order Runge–Kutta transport. Check step size, interpolation, phase definition and field endpoints independently. |
| Select counts, cells and changes of family | [Optimization](optimization.md) | Save the exact grid, linked values and candidate order. A finite-grid winner establishes the best tested choice for the stated objective. |
| Inspect curves and save figures | [Plot reference](results.md#plot-reference) | Compare like coordinates and axes. Use the full field export when comparing dense maps. |
| Transfer a design to tracking software | [Deck exchange](files.md#design-zip-and-replay) | Check the exported lattice and fields in the receiving program. External execution remains unverified. |

## LinacLab-specific workflows

- Use the blank-project lesson to build a section and a grid from scratch. The [Orion study](../../examples/Orion/README.md) then exercises independently generated maps, mixed focusing, pattern searches and a comparison of equal-count designs.
- Inspect a single period, an entire module or the installed machine. Follow a point from a plot to the numerical row and compare local advances in degrees per period and degrees per metre.
- Enable the [linear transverse model](beam-and-lattice.md#understand-the-transport-calculation) to examine matching, rms envelopes and aperture clearance. This is a LinacLab model. The CEA descriptions cited above do not establish the same transverse treatment in GenLinWin.
- Run [RF amplitude studies](optimization.md#rf-amplitude-errors) or [linked searches](optimization.md#pair-phase-ramps-with-link) locally. Save machine-readable results for independent analysis.

## Where migration needs work

| Area | Current boundary |
| --- | --- |
| Family handling | Up to 16 active sections. Add, duplicate, reorder or remove a section. There is no inactive-family library inside a project or direct single-family merge from another file. |
| Native files | Inspect, edit supported numeric records in a copy or import a limited subset. There is no general writer for new native projects. External fields, active programs and unsupported period types need manual reconstruction. |
| Search controls | A grid evaluates at most 512 combinations after linking. A background task evaluates candidates sequentially. It supports cancellation. There is no pause or resume operation. |
| Synthesis | The two applications’ optimization order, phase laws, acceptance approximations, engineering calibration and handling of ties have yet to be compared on paired inputs. |
| Output | LinacLab writes `SET_SYNC_PHASE` and `FIELD_MAP 100`. Other deck dialects, alternate tuning cards and arbitrary external beamline elements are outside the supported round trip. |
| Physics | No space charge, multiparticle tracking, asymmetric 3D fields or engineering certification. The current sets beam loading. Use a suitable independent model to assess intense beams and nonlinear effects. |

## How to validate a new design

1. **Fix the reference case.** Record the code revision, precision, beam, map samples, units, RF convention, magnet signs, initial optics and all limits. Use only material you have permission to share. Decide acceptable tolerances for the intended use before looking at differences.
2. **Check one cavity.** Compare a constant-speed transit integral with an analytic or independently integrated value. Then prescribe the actual drive and entrance phase. Compare time, energy and exit phase while increasing substeps and independently refining map sampling.
3. **Check a complete period.** Freeze the drive and strengths. Compare element boundaries, reference energy, longitudinal Jacobian, transverse planes, determinant conventions and envelope radii. Include an accelerating period and a reference with zero acceleration.
4. **Cross a frequency or family boundary.** Match the units and reference plane for time, RF phase, acceptance and advance. Compare the last upstream and first downstream period before changing any limit.
5. **Enable synthesis.** Vary one constraint at a time. Locate the first divergent cavity, note the active bound and examine the effect on the stopping period. Only then compare installed counts.
6. **Verify the search and export.** Enumerate a small grid independently, retain all rejected cases and compare candidate order. Load the exported deck in its intended external code and compare the fixed trajectory before allowing any retuning.

The [current tests](../../VALIDATION.md) establish repeatability, internal round trips and selected analytic checks. Independent machine-level validation and wider platform qualification remain open. A software release can report those boundaries explicitly while providing useful exploratory calculations.
