# Orion · A five-section proton linac

Orion is a fictional design exercise. All five axial electric fields come from a mathematical model in [generate.cpp](generate.cpp). Every project embeds its own samples, so you can run it offline. The generator and example files are distributed under GPL-3.0-or-later.

**How can two layouts have the same cavity count and length but different aperture margins?** In this exercise, moving a single cavity between focusing periods changes the local beam envelope. The beam starts at 10 MeV and reaches 174 MeV.

## Run the study

1. Choose **File → Examples → Orion · 174 MeV proton linac** or open [Orion.json](Orion.json). Click **Run design**. Check for 76 cavities and a modeled length of 54.206 m.
2. Open **Sections → Bridge**. Switch between **Period**, **Cryomodule** and **Full section**. The pattern `1-2-1` places one cavity after the first solenoid, two after the second and one after the third. Three periods make up a module.
3. Open **Optimization → Parameter grid → Presets**. Choose **Orion • Cavity patterns • 150 trials** and click **Run scan**. The equivalent grid is [Orion patterns.json](Orion%20patterns.json).
4. Under **Results → Data tables → Design candidates**, compare trials 33 and 53. Both use 70 cavities and span 49.553 m. Changing Bridge from `1-2-1` to `2-1-1` increases the minimum modeled clearance from 24.47 to 25.70 mm. The ranking uses cavity count, length and trial order, so the first tied candidate wins.
5. Reopen the baseline. Choose **Orion • Cavity counts • 27 trials** or import [Orion counts.json](Orion%20counts.json). This search varies uniform counts in Ramp, Booster and Exit, holds the Bridge pattern fixed, and minimizes length.

| Project | Selected trial | Cavities | Periods | Modules | Length (m) | Minimum clearance (mm) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [Baseline](Orion.json) | — | 76 | 40 | 19 | 54.206 | 23.24 |
| [Pattern search](Orion%20optimized.json) | 33 of 150 | 70 | 37 | 18 | 49.553 | 24.47 |
| [Count search](Orion%20alternate.json) | 22 of 27 | 72 | 37 | 18 | 50.313 | 21.19 |

All trials met the model constraints. Six layouts tied at 70 cavities in the pattern search. Each winner is optimal only within its own grid. The count search excludes the mixed Ramp and Booster patterns available to the other search.

## Define the beam and cavities

Use a 2.5 mA proton beam with matched input optics and normalized rms emittance of 0.15 mm·mrad in each plane. The clearance check uses a four-sigma envelope. The first three sections place solenoids inside the modules. The final two use external quadrupole doublets. Each section trims the drive at its end to meet the target energy.

| Section | Exit (MeV) | RF (MHz) | Geometric β | Cells | Gradient (MV/m) | Phase ramp | Axial samples |
| --- | ---: | ---: | ---: | ---: | ---: | --- | ---: |
| Capture | 20 | 200 | 0.17 | 2 | 5 | −31° to −23° | 49 |
| Ramp | 36 | 400 | 0.24 | 2 | 6 | −28° to −19° | 49 |
| Bridge | 62 | 400 | 0.31 | 3 | 7 | −25° to −19° | 73 |
| Booster | 108 | 600 | 0.39 | 4 | 8 | −23° to −17° | 97 |
| Exit | 174 | 600 | 0.49 | 5 | 10 | −21° to −15° | 121 |

The phase increases by 1° per cavity until it reaches the final value. All sections impose 82° maximum longitudinal phase advance per period and 25 kW maximum beam loading per cavity.

Under **Results → Phase advance**, compare the two units for Bridge. The programmed transverse target falls from 48 to 42 degrees per metre across nine periods. The first period is approximately 0.799 m long, giving 38.33°. The second period includes an extra cavity and spans 1.242 m, giving 58.69° even though the target rate has decreased to 47.25°/m.

![Transverse and longitudinal phase advance in the Orion lattice](../../docs/media/phase.png)

## How the fields are generated

![Signed axial fields for the five synthetic cavities](../../docs/media/orion-fields.svg)

For RF frequency `f` in hertz and geometric velocity ratio `βg`, the cell length is `d = βg c / (2 f)`, with `c = 299792458 m/s`. Let `j` be the zero-based cell index and `u` the fractional distance from its entrance. Each cell has the same shape, with alternating polarity in π mode.

```text
z       = (j + u) d
Ez(z)   = (−1)^j (3π/4) G sin²(πu)
```

Here `G` is the gradient in the table. A particle at constant speed `βg c` advances by π radians per cell. With the RF crest at cell center, the normalized voltage integrates to `(3π/4) ∫₀¹ sin³(πu) du = 1`. This sets the continuous field normalization. The actual solver tracks changing velocity and phase through sampled fields.

The generator uses 24 intervals per cell and shares boundary samples. It rounds the full cavity length to 10⁻⁹ m and each field sample to 10⁻⁸ MV/m. No external map or reference voltage enters this calculation.

## Reproduce the results and export individual maps

After building LinacLab, run these commands from the repository root on macOS.

```sh
app=build/LinacLab.app/Contents/MacOS/LinacLab
study=examples/Orion
mkdir -p build/orion
"$app" --run "$study/Orion.json" build/orion/baseline.json build/orion/baseline.zip
"$app" --scan "$study/Orion.json" "$study/Orion patterns.json" build/orion/patterns.json
"$app" --scan "$study/Orion.json" "$study/Orion counts.json" build/orion/counts.json
unzip -o build/orion/baseline.zip 'section_*.edz' 'section_*_axis.csv' -d build/orion/maps
```

Files 01 through 05 follow the section order in the table. For example, `section_03.edz` and `section_03_axis.csv` describe Bridge. The CSV columns are position in metres and axial field in MV/m. Binary EDZ stores samples at single precision. To inspect an individual map, select the matching section and choose **RF & fields → Field model → Import 1D map…**. Check the frequency, geometric β and cell count against the table, then open **Transit time factor**.

## Rebuild all five JSON files

Build the optional C++ generator with the same Qt installation used for LinacLab. The first command below builds it, the second recomputes and checks the five JSON documents, and the third writes an independent copy to a fresh directory.

```sh
cmake --build build --target orion_example
build/orion_example --check examples/Orion
build/orion_example build/orion-generated
```

The generator starts from constants and reruns both searches. Verification compares parsed JSON values so indentation and key order do not affect the result.

**Scope.** These synthetic fields illustrate RF tracking, linear optics and finite parameter searches. The model omits space charge, nonlinear forces, engineering interconnections and operating reserves. The numerical results describe this exercise only.
