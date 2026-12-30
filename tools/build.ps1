<#
 build.ps1 - one-command configure + build + test for Speedometer.
 Usage (from anywhere):  powershell -File tools\build.ps1 [-Config Debug|Release] [-NoTest]
 Runs vcvars64 (any Visual Studio 2022 with C++, found with vswhere) and that install's own
 CMake and Ninja, configures "Ninja Multi-Config" into
 <repo>\build, builds the chosen config, then runs ctest unless -NoTest.
 Output: build\<Config>\Speedometer.asi
#>
param([string]$Config = 'Debug', [switch]$NoTest)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { Write-Error 'Visual Studio with the C++ tools was not found.'; exit 1 }
$vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
$cm = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake'
$env:PATH = "$cm\CMake\bin;$cm\Ninja;$env:PATH"
# Reuse sources another build on this machine already fetched (offline and faster).
$deps = ''
$have = Join-Path (Split-Path -Parent $repo) 'wardrobe-names\build\_deps'
if ((Test-Path "$have\minhook-src\CMakeLists.txt") -and (Test-Path "$have\googletest-src\CMakeLists.txt")) {
  $deps = " -DFETCHCONTENT_SOURCE_DIR_MINHOOK=`"$have\minhook-src`" -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=`"$have\googletest-src`""
}
$cmd = "`"$vcvars`" >nul && cd /d `"$repo`" && cmake -S . -B build -G `"Ninja Multi-Config`"$deps && cmake --build build --config $Config"
if (-not $NoTest) { $cmd += " && ctest --test-dir build -C $Config --output-on-failure -j 8" }
cmd /c $cmd
exit $LASTEXITCODE
