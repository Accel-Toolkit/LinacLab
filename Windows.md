# Windows x64 release

Run the build on a Windows x64 machine. Use Visual Studio 2022 with the **Desktop development with C++** workload, the MSVC x64 build tools and redistributable files, a Windows SDK, CMake 3.21 or later, and a matching **Qt 6.5 or newer MSVC x64** kit. The kit must include Widgets, Core, Concurrent, Print Support, SVG, the platform plugins and the Qt deployment tool. Keep CMake and CTest on the system path.

In PowerShell, open this directory and pass the installed kit folder. Change the example path to the one on your machine.

```powershell
.\windows.ps1 -QtRoot "C:\Qt\6.8.3\msvc2022_64"
```

The script builds Release, runs CTest, and stages the executable, Qt DLLs, plugins and app-local Visual C++ runtime. It launches the staged program with `--smoke` in offscreen mode with the development kit removed from the search path. It creates a timestamped folder and ZIP inside `out-windows` after all checks pass. The console prints a SHA-256 digest. Use a fresh output root after switching compiler or Qt kits.

For Windows CI, set `QT_ROOT_DIR` to the preinstalled kit root and run from this directory. This example uses the temporary workspace provided by a Windows GitHub Actions runner. Collect the resulting ZIP as an artifact.

```powershell
.\windows.ps1 -QtRoot $env:QT_ROOT_DIR -OutputRoot "$env:RUNNER_TEMP\LinacLab"
Get-ChildItem "$env:RUNNER_TEMP\LinacLab\LinacLab-windows-x64-*.zip"
```

For a second check, extract the complete ZIP on a clean Windows machine with no Qt SDK. Launch **LinacLab.exe** inside the extracted folder. Try opening a project from a path containing spaces, changing a lattice, running a calculation, exporting a bundle and reopening the exported deck. Check both themes, high-DPI scaling and print preview. The portable folder must stay together. Sending only the executable omits its DLLs and plugins.

The script produces unsigned builds. Review release notices, redistribution terms for the selected Qt kit and MSVC runtime, and signing requirements before distribution. The package includes LinacLab’s [GPL license](LICENSE) beside the executable. The script also copies the Qt kit’s `LICENSES` directory if supplied.

## Verification status

Development and numerical regression checks ran on macOS. The Windows installer tools, Qt for Windows and a Windows runtime were unavailable on that machine. The Windows build, deployment script and clean-machine checks still need a Windows run.
