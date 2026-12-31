# finds visual studio, then configures, builds and tests one preset; the same script runs on github
param(
    [ValidateSet('dev', 'asan', 'release')][string]$Preset = 'dev',
    [switch]$SkipTests
)
$ErrorActionPreference = 'Stop'

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) { throw 'Visual Studio was not found. Install the "Desktop development with C++" workload.' }
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 Microsoft.VisualStudio.Component.VC.CMake.Project -property installationPath
if (-not $vs) { throw 'Visual Studio is missing the C++ tools or CMake. Install the "Desktop development with C++" workload.' }

# brings the compiler environment into this process only
$vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
cmd /d /c "`"$vcvars`" >nul 2>nul && set" | ForEach-Object {
    if ($_ -match '^([^=]+)=(.*)$') { Set-Item -LiteralPath "env:$($Matches[1])" -Value $Matches[2] }
}
$tools = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake'
$env:PATH = "$tools\CMake\bin;$tools\Ninja;$env:PATH"

function Invoke-Step([string]$Program, [string[]]$Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Program failed with code $LASTEXITCODE" }
}

Push-Location (Split-Path $PSScriptRoot)
try {
    Invoke-Step cmake @('--preset', $Preset)
    Invoke-Step cmake @('--build', '--preset', $Preset)
    if (-not $SkipTests) { Invoke-Step ctest @('--preset', $Preset) }
} finally { Pop-Location }
