# Projects, field files and batch runs

[Manual](README.md) · [RF inputs](rf.md) · [Results](results.md) · [Compatibility](comparison.md)

**Keep the input project, search grid and exported design separately.** The first reproduces your starting machine, the second describes what may change, and the third preserves the chosen solution. An optimized project alone cannot reconstruct your starting point.

## Choose a file

| File | How to use it | What travels with it |
| --- | --- | --- |
| Project JSON | **File → Open project or deck…** or **Save project as…** | Beam, sections, controls, embedded maps, programs and any explicit replay settings |
| Grid JSON | **Optimization → Parameter grid → Import** or **Export** | Candidate values, order, links, ranking and any pricing rules in the grid |
| Axial CSV, TXT, DAT or EDZ | **File → Import field for this section…** | A sampled one-dimensional axial profile. Review frequency, scale and aperture separately. |
| Program CSV | **File → Import section program…** | Ordered coordinates and operating targets. Check interpolation and matching after import. |
| GenLinWin text project | **File → Inspect or edit a GenLinWin file…** | Inspection, supported numeric edits to a copy, or partial conversion to a new project |
| Annotated lattice DAT | **Open project or deck…** after extracting a complete design ZIP | Installed geometry and fixed drives reconstructed with adjacent EDZ files |
| Results JSON or CSV | Inspect outside the app or compare with a new run | Calculated outputs. Choose `project.json` in the ZIP to edit inputs. |

A `.dat` file can contain a deck or an axial table. The menu action determines which reader runs. Opening a ZIP directly is unsupported. Extract its contents to one folder.

> **Before sharing** — A project with a map contains the actual samples, even after the original file is moved. An export includes the maps again in several formats. Check project names, source data, plot captions, attachments and all nested archives. Use the [synthetic Orion profiles](../../examples/Orion/README.md) for reproducible reports.

## Project schema, version 1

For a working template open [the first proton linac](../../lessons/first-linac/First%20proton%20linac.json). Choose **Edit → Advanced project JSON…** to inspect and validate an entire project. Save a separate copy before changing structures that affect many fields. Field names are case-sensitive. Use finite JSON numbers, decimal points, booleans and arrays. Remove unknown keys. Maximum JSON input size is 128 MiB.

| Top-level key | Required content |
| --- | --- |
| `version` | Integer 1 |
| `name` | Printable project name, 1–100 characters with nonblank text. Section names follow the same rule. |
| `beam` | `mass_mev`, signed integer `charge`, `energy_mev` and `current_ma`. See [species and units](beam-and-lattice.md#set-the-beam). |
| `sections` | 1–16 objects in beam order. Each `target_mev` must exceed the preceding target, starting at the injection energy. |
| `substeps` | Integer 1–16 integration substeps per field-map interval |
| `phase_model` | Optional `work` or `slope`. The default uses integrated work. Use **Design** to convert an existing solution. |
| `optics` | Optional object for transverse transport. Omitting the object disables transverse calculation. An empty object uses the optics defaults. |

### Section dictionary

The required controls below describe a section before any optional magnet, power, field or program objects are added. Consult the linked chapters for numeric ranges, defaults and interactions. Lengths in project keys ending in `_m` are in metres even when a screen field uses mm.

| Group | Required keys | Optional extensions |
| --- | --- | --- |
| Identity and cavity | `name`, `target_mev`, `frequency_mhz`, `beta_g`, `gradient_mv_m`, `radius_m` | `cells`, `mode_rf`, `tube_fraction`, `tube_profile`, `map`, `aperture_m` |
| Layout | `cavities`, `modules`, `gap_m`, `tail_m` | `cavity_pattern`, `focusing`, `in_module`, `periods_per_module`, `period_multiple`, `period_count`, `mirror_period`, `macro_periods`, `max_module_m` |
| Spacing | Included in layout | `warm_gap_m`, `end_gap_m`, `gap2_m`, `magnet_to_module_m`, `module_to_magnet_m`, `module_in_m`, `module_out_m`, `module_gap_m` |
| Phase | `phase_start_deg`, `phase_end_deg`, `phase_step_deg` | `phase_law`, `phase_max_deg`, `acceptance_pct`, `phase_reference` |
| RF and stopping | `mode`, `scale`, `advance_limit_deg`, `power_limit_kw` | `finish`, `balance_goal`, `rf`, `program`, `settings`, `magnet_settings` |
| Boundary conditions | No additional required key | `advance_step_deg_m`, `entry_advance_deg_m`, `advance_continuity`, `phase_continuity`, `acceptance_continuity`, `continuity_policy` |

- [Geometry and magnets](beam-and-lattice.md) explains `focusing` and the difference between periods per module and modules per period.
- [RF fields and programs](rf.md) describes tube arrays, `map.length` in metres, signed `map.values` in MV/m, program columns, cavity calibration and drive constraints. The application stores the origin of the map at its entrance.
- [Search grids](optimization.md) use a one-based section prefix such as `1.cavities`. Recheck every prefix after reordering sections.
- For fixed replay, `period_count` is an integer from 1 to 1024. The `settings` array requires `mode` set to `fixed`, one `scale` and `phase_deg` pair per installed cavity, and at most 1024 cavities per section. A `magnet_settings` array requires optics, an explicit count and one record with `quad1_tm`, `quad2_tm` and `solenoid_t` per period.

### Prepare an axial field

Here is a minimal table for checking the importer. It represents a single positive lobe of length 0.10 m. Use it for format checks only.

```csv
z_m,ez_mv_m
0.000,0
0.025,0.5
0.050,1
0.075,0.5
0.100,0
```

The reader expects uniformly increasing positions. Preserve negative lobes. For a working multicell example use Orion’s `section_03_axis.csv` with Bridge. Its 73 samples correspond to 72 intervals. The binary EDZ record occupies 20 + 4 × 73 = 312 bytes. The [field format table](rf.md#import-or-export-a-one-dimensional-field) describes ASCII and binary normalization. Field inputs have an 8 MiB limit. Program CSV has a 512 KiB limit, 2–4 columns and at most 1,024 rows. See the [program example](rf.md#program).

## Inspect or convert a GenLinWin file

The reader accepts text `.gen` files up to 8 MiB. Keep your original file and record which convention you choose. The app never follows external paths in the source.

1. Choose **File → Inspect or edit a GenLinWin file…** and open **Inspect**. Check the particle, stored record numbers, enabled families, geometry, optimization flags and ranges. **Save inspection…** records that inventory even when a conversion cannot be made, provided the source can be parsed.
2. Open **Review**. Choose **Nominal cavity edges** when distances refer to nominal edges. Generated fringes then consume some of those distances. Choose **Full field maps** only when distances are additional drifts outside the complete maps. Compare the reported map, module and period lengths to your source. A short spacing that cannot accommodate the fringes needs physical review.
3. Use **Save report…** to retain the proposed project, dimensions, assumptions and warnings. **Import project** becomes available after a supported conversion. Save the resulting LinacLab project under its own JSON name.
4. Review the optics, longitudinal boundary conditions and limits. Run the nominal design first. Rebuild any adjustment grid and its objective explicitly.

**Conversion limits.** The reader expects ordered enabled records, one to sixteen active sections, type 1 external doublets, supported analytic fields and analytic gradients. It infers RF mode from geometry. An active external gradient or advance file blocks conversion. Import those data manually into a suitable project. The native maximum power becomes a beam-loading cap. Peak-field class, loaded-Q optimization, calibration, costs and adjustment links require separate setup. Converted projects start with transverse optics off, whole periods and one substep per interval. Phase and advance continuity assumptions need review.

### Edit a numeric copy

In **Edit a copy** enter a JSON object containing only changed numeric values. This example sets the beam current to 2.5 mA using the native unit of amperes.

```json
{"header.Ib": 0.0025}
```

Choose **Save edited copy…** and a new filename. Reopen it to review the conversion. Section prefixes here are stored native record numbers, which can differ from the consecutive indices of an imported grid.

| Scope | Supported key groups |
| --- | --- |
| Header | `Input_Eo`, `Output_Eo` in eV per particle, `Input_Phase_Adv` for the entry advance, and `Ib` in A |
| Counts and flags | `NCav`, `NCryo`, `As_multiple_of_lat`, `Adv_Continuity`, `Sync_Phase_Continuity`, `Mirror_period`, `Constant_Accept`, `Old_Accept_def` |
| Phase and limits | `Trans_Beta` for an intermediate section, `Sync_Phase_Beggin`, `Sync_Phase_End`, `Sync_Phase_Max`, `Max_Phase_Adv`, `Max_Phase_Adv_Var`, `Max_Sync_Phase_Var`, `Const_Acceptance_Pc`, `Max_Power` in W, `EaccMax` and `Ana_Eacc` in V/m |
| Geometry | `Cryo_L_Max`, `Drift_Sec`, `Cav_Cav`, `Cav_Cav2`, `Quad_Length`, `Quad_Quad`, `Quad_Cryo`, `Cryo_Quad`, `Cryo_Cav`, `Cav_Cryo`, `Cryo_Cryo`, `Cold_Ouv`, `Hot_Ouv` |
| Analytic tubes | `Ana_Input_Ouv` and `Ana_Input_Length` with equivalent `Central` and `Output` pairs. Lengths use percentages of the geometric half cell. |

Preserve native spellings. Only an existing supported key in the header or an enabled section may change. The editor cannot generate an arbitrary new `.gen` file.

## Design ZIP and replay

**Export design** writes the completed solution. The archive can contain the following files, depending on which calculation ran.

| Item | Purpose |
| --- | --- |
| `project.json` and `results.json` | Editable solution inputs and full numerical output, including available diagnostics |
| `sections.csv`, `periods.csv`, `cavities.csv` | Installed inventory, period and cavity records in beam order |
| `period_layout.csv` | Template elements by pattern step. Coordinates restart within each step. Use the installed period records for global positions. |
| `axis.csv`, `profiles.csv`, `envelope.csv` | Display samples of section fields, transit curves and optional beam envelope. Use the individual section CSV for full axial resolution. |
| `candidates.csv`, `comparisons.csv`, `costs.csv`, `trials.csv` | Written when the corresponding result array is populated. See results JSON for nested summaries. |
| `section_NN.edz` and `section_NN_axis.csv` | One pair per section, numbered from 01. EDZ samples use single precision. |
| `section_NN_program.csv` | Input program when present |
| `lattice.dat` | TraceWin-style element cards with section annotations, explicit synchronous phases and geometry-100 field maps |

Extract the complete ZIP, open `lattice.dat` and run. The deck uses millimetres for element dimensions. Replay expects a UTF-8 annotated lattice up to 8 MiB with beam information, section headers, consistent element cards and a terminal `END`. Keep plain EDZ files beside the deck. The reader ignores external field-map paths, rejects symlinks and requires simple map basenames. Arbitrary accelerator decks and alternative tuning commands may be unsupported.

The replay holds cavity settings and period counts fixed. **Edit → Release replay settings…** can remove those controls and per-period magnet settings from the current fixed section or all fixed sections. Field maps and focusing controls remain. Review the focusing mode before recalculating. Prefer the original project JSON when you want the exact analytic inputs and operating program.

Supplying particle, beam and optics settings to an external tracking code is a separate step. Check card definitions, reference phases, length units, field normalization and magnet signs in that code. Successful replay within LinacLab establishes internal consistency only.

## Command-line reference

Run these examples from the repository root after building. Use `app=build/LinacLab` for a single-configuration Linux build. On Windows use the corresponding executable in the Release folder with PowerShell quoting.

```sh
app=build/LinacLab.app/Contents/MacOS/LinacLab
lesson=lessons/first-linac
out=$(mktemp -d)
"$app" --run "$lesson/First proton linac.json" "$out/baseline.json"
"$app" --scan "$lesson/First proton linac.json" "$lesson/grid.json" "$out/winner.json" "$out/winner.zip"
unzip -q "$out/winner.zip" -d "$out/solved"
"$app" --replay "$out/solved/lattice.dat" "$out/replay.json"
echo "$out"
```

| Invocation | Effect |
| --- | --- |
| `--run PROJECT OUTPUT [ZIP]` | Calculate an editable project |
| `--scan PROJECT GRID OUTPUT [ZIP]` | Evaluate the grid and write the selected result, candidates and optional winning bundle |
| `--replay DAT OUTPUT [ZIP]` | Read a fixed lattice and solve it using adjacent maps |
| `LinacLab PROJECT` | Open a file in the desktop application |
| `--orion`, `--orion-optimized`, `--orion-alternate` | Open the baseline, pattern winner or count winner |
| `--structure [PROJECT]`, `--phase-advance [PROJECT]` | Request the corresponding view. An Orion switch can take the place of the path. Without a selection these commands use the 350 MeV example. |
| `--transit` | Open the transit preview for the 350 MeV example |
| `--smoke`, `--capture DIRECTORY` | Developer regression or illustrated regression. Use a fresh directory. With a desktop build, `QT_QPA_PLATFORM=offscreen` allows these checks without showing a window. |
| `--icons DIRECTORY` | Developer utility for generating icon and control images in an existing or newly created directory |

The three batch operations write JSON to the specified output file. The optional ZIP is a separate argument. Provide distinct paths for every input and output because the batch writer can replace existing files. The parent directory must exist. Errors go to standard error with a nonzero exit status. Check the exit code before using any earlier file at the same path.

**Expected check.** The lesson scan selects trial 3 and gives 18 cavities in 6 periods. On the release Mac build, the winning energy was 30.000000006 MeV and the deck replay gave 30.000000044 MeV. Both lengths were 12.544934 m at the displayed precision. Compare with a tolerance because the EDZ format rounds its samples.

[Validation](../../engine/project.cpp) · [File dialogs](../../ui/files.cpp) · [Native conversion](../../engine/native.cpp) · [Archive format](../../engine/bundle.cpp) · [Deck reader](../../engine/replay.cpp) · [Command dispatch](../../main.cpp)
