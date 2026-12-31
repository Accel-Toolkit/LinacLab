# Build and verify a portable, dynamically linked Windows x64 release.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$QtRoot,
    [string]$OutputRoot = (Join-Path $PSScriptRoot "out-windows"),
    [string]$Generator = "Visual Studio 17 2022"
)
Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"
if ([Environment]::OSVersion.Platform -ne [PlatformID]::Win32NT) {
    throw "Run this script on a Windows x64 build machine."
}

function Invoke-CheckedTool {
    param([string]$Tool, [string[]]$ToolArgs)
    & $Tool @ToolArgs
    if ($LASTEXITCODE -ne 0) { throw "$Tool exited with code $LASTEXITCODE." }
}

$qt = (Resolve-Path -LiteralPath $QtRoot).Path
$qtBin = Join-Path $qt "bin"
$deploy = Join-Path $qtBin "windeployqt.exe"
foreach ($file in @($deploy, (Join-Path $qt "lib\cmake\Qt6\Qt6Config.cmake"))) {
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing $file. Choose the Qt MSVC x64 kit directory." }
}
$cmake = (Get-Command cmake.exe -CommandType Application).Source
$ctest = (Get-Command ctest.exe -CommandType Application).Source
$root = (New-Item -ItemType Directory -Path $OutputRoot -Force).FullName
$build = Join-Path $root "build"
$stamp = Get-Date -Format "yyyyMMdd-HHmmss-fff"
$release = Join-Path $root "LinacLab-windows-x64-$stamp"
$package = "$release.zip"
$originalPath = $env:PATH
try {
    $env:PATH = "$qtBin;$originalPath"
    Invoke-CheckedTool $cmake @("-S", $PSScriptRoot, "-B", $build, "-G", $Generator, "-A", "x64",
                                "-DCMAKE_PREFIX_PATH=$qt", "-DQt6_DIR=$qt\lib\cmake\Qt6")
    Invoke-CheckedTool $cmake @("--build", $build, "--config", "Release", "--parallel")
    Invoke-CheckedTool $ctest @("--test-dir", $build, "-C", "Release", "--output-on-failure", "--no-tests=error")

    # Use an empty directory per release so an old plugin cannot hide a deployment error.
    [void](New-Item -ItemType Directory -Path $release)
    $exe = Join-Path $release "LinacLab.exe"
    Copy-Item -LiteralPath (Join-Path $build "Release\LinacLab.exe") -Destination $exe
    Invoke-CheckedTool $deploy @("--release", "--no-compiler-runtime", "--dir", $release, $exe)
    # Include the offscreen platform only for the packaged self-test.
    $platforms = Join-Path $release "platforms"
    Copy-Item -LiteralPath (Join-Path $qt "plugins\platforms\qoffscreen.dll") -Destination $platforms -Force

    # Select the redistributable CRT from the same Visual Studio installation as CMake.
    $instance = Get-Content -LiteralPath (Join-Path $build "CMakeCache.txt") |
        Where-Object { $_ -match '^CMAKE_GENERATOR_INSTANCE:[^=]+=' } | Select-Object -First 1
    if (!$instance) { throw "Could not identify the Visual Studio generator installation." }
    $vs = ($instance -split '=', 2)[1]
    $redist = Join-Path $vs 'VC\Redist\MSVC'
    $crt = Get-ChildItem -Path "$redist\*\x64\Microsoft.VC*.CRT" -Directory |
        Sort-Object { [version]$_.Parent.Parent.Name } -Descending | Select-Object -First 1
    if (!$crt) { throw "Missing Visual C++ x64 redistributable files in $redist." }
    Get-ChildItem -LiteralPath $crt.FullName -Filter '*.dll' -File | Copy-Item -Destination $release -Force
    foreach ($name in @("Qt6Core.dll", "Qt6Gui.dll", "Qt6Widgets.dll", "Qt6Svg.dll", "platforms\qwindows.dll",
                        "platforms\qoffscreen.dll", "msvcp140.dll", "vcruntime140.dll")) {
        if (!(Test-Path -LiteralPath (Join-Path $release $name))) { throw "Deployment is missing $name." }
    }
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot "LICENSE") -Destination $release
    if (Test-Path -LiteralPath (Join-Path $qt "LICENSES")) {
        Copy-Item -LiteralPath (Join-Path $qt "LICENSES") -Destination (Join-Path $release "Qt-LICENSES") -Recurse
    }

    # Use a fresh process without the development Qt kit on its DLL or plugin search paths.
    $test = New-Object System.Diagnostics.ProcessStartInfo
    $test.FileName = $exe
    $test.WorkingDirectory = $release
    $test.UseShellExecute = $false
    $test.Arguments = "--smoke"
    $test.EnvironmentVariables["PATH"] = "$env:SystemRoot\System32;$env:SystemRoot"
    $test.EnvironmentVariables["QT_QPA_PLATFORM"] = "offscreen"
    $test.EnvironmentVariables.Remove("QT_PLUGIN_PATH")
    $test.EnvironmentVariables.Remove("QT_QPA_PLATFORM_PLUGIN_PATH")
    $process = [Diagnostics.Process]::Start($test)
    if (!$process.WaitForExit(180000)) {
        $process.Kill()
        throw "Packaged application self-test timed out."
    }
    if ($process.ExitCode -ne 0) { throw "Packaged application self-test failed with code $($process.ExitCode)." }

    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [IO.Compression.ZipFile]::CreateFromDirectory($release, $package, [IO.Compression.CompressionLevel]::Optimal, $true)
    Write-Host "Verified package at $package"
    Get-FileHash -Algorithm SHA256 -LiteralPath $package
} finally {
    $env:PATH = $originalPath
}
