# Contributing to LinacLab

Begin with the [build instructions](README.md#build-from-source) and run CTest before changing the application. Keep a small, reproducible project that shows the issue.

## Where a change belongs

| Path | Responsibility |
| --- | --- |
| `engine/` | Project validation, geometry, RF tracking, linear transport, scans and bundle exchange |
| `ui/` | Qt widgets, charts, background workers and desktop checks |
| `resources/examples/` | Built-in projects and regression inputs |
| `examples/Orion/` | Synthetic axial fields, a C++ generator and two reproducible searches |
| `docs/manual/` | Desktop controls, equations, parameter and file references |
| `docs/offline/` | [Optional offline manual builder](docs/offline/README.md) |
| `tests/` | C++ regression suites for synthesis, optics, scans and file exchange |
| `lessons/first-linac/` | A four-case optimization that runs in continuous integration |

## Check a change

1. Create a branch for one focused change. Keep figures, equations, units and assumptions together when updating a model.
2. Add a regression case. For numerical changes, state the independent reference, coordinate convention, tolerances and why they are appropriate. Preserve both the previous and new values in the pull request.
3. Run `ctest --test-dir build --output-on-failure`. For UI work, check both themes and a large text size. Capture the affected view with synthetic data.
4. Follow the [first design lesson](lessons/first-linac/README.md) if a change affects the project format, default settings or optimizer. Update the guide when behavior changes.

## Keep the examples reproducible

Use original analytic examples or fields generated from documented equations. Keep facility files, private projects, measured field maps and design reports outside this repository. A saved project may embed all the samples from an imported field. Check the contents of JSON files and exported bundles as well as their names. Use generated examples for screenshots and recordings.

For changes to Orion, run `cmake --build build --target orion_example` and `build/orion_example --check examples/Orion`. The CI check regenerates the five example documents and rejects embedded maps in the analytic examples and first lesson.

## Share a reproducible report

Include the LinacLab version, OS, compiler and Qt version, steps to reproduce, expected result, observed result and units. For a scan include both the input design and the grid. Replace confidential field maps, beam data and identifiable paths with a small synthetic example. Check screenshots, project JSON and exported ZIP contents before sharing.

Please open a draft pull request for changes to physics conventions, defaults or file formats. Explain how existing projects behave after the change. Keep generated binaries and build output out of Git history.
