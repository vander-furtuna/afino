# every program that goes to people says it is Afino, with the same version; signing depends on it
param([string]$Folder = (Join-Path (Split-Path $PSScriptRoot) 'build/release/bin'), [string]$Tag)
$ErrorActionPreference = 'Stop'

$cmake = Get-Content (Join-Path (Split-Path $PSScriptRoot) 'CMakeLists.txt') -Raw
if ($cmake -notmatch 'project\(Afino VERSION (\d+\.\d+\.\d+)') { throw 'The version was not found in CMakeLists.txt.' }
$version = $Matches[1]
if ($cmake -match 'set\(AFINO_PRERELEASE "([^"]+)"') { $version += "-$($Matches[1])" }
if ($Tag -and $Tag -ne "v$version") { throw "The tag is $Tag, but CMakeLists.txt says $version." }

foreach ($name in 'motor.dll', 'afino.exe', 'janela/afino-janela.exe', 'Instalar Afino.exe') {
    $info = (Get-Item -LiteralPath (Join-Path $Folder $name)).VersionInfo
    if ($info.ProductName -ne 'Afino' -or $info.ProductVersion -ne $version) { throw "$name says '$($info.ProductName)' '$($info.ProductVersion)', not 'Afino' '$version'." }
    "$name $version"
}
