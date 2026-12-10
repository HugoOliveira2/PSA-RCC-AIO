param([string]$VcVars)
$ErrorActionPreference = 'Stop'
if (-not $VcVars) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $installation = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $installation) { throw 'Informe -VcVars com vcvars64.bat do MSVC.' }
    $VcVars = Join-Path $installation 'VC/Auxiliary/Build/vcvars64.bat'
}
$output = Join-Path $PSScriptRoot '../.host-tests/modulo_c4_final_assist_622'
New-Item -ItemType Directory -Force -Path $output | Out-Null
$source = Join-Path $PSScriptRoot 'tests/final.cpp'
$exe = Join-Path $output 'test.exe'
$obj = Join-Path $output 'test.obj'
$command = 'call "' + $VcVars + '" >nul && cl /nologo /std:c++17 /EHsc /W3 /D_CRT_SECURE_NO_WARNINGS /wd4244 /wd4267 /I"' +
    (Join-Path $PSScriptRoot 'tests') + '" "' + $source + '" /Fe:"' + $exe + '" /Fo:"' + $obj + '"'
& $env:ComSpec /d /s /c $command
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar ensaio host.' }
foreach ($case in @('integration','levels','standalone','diagnostic','filters','shutdown','quiet','transport','wrap',
                   'startup','bootfailure','recover','fresh','silentreset','interruptedwrite','persistent','sleeping',
                   'txstall','eepromfailure','recoverywrap','lowcurve','rapid','trace','feedback')) {
    & $exe $case
    if ($LASTEXITCODE -ne 0) { throw "Falha no ensaio host: $case." }
}
$driverSource = Join-Path $PSScriptRoot 'tests/driver/test.cpp'
$driverExe = Join-Path $output 'driver.exe'
$driverObj = Join-Path $output 'driver.obj'
$driverCommand = 'call "' + $VcVars + '" >nul && cl /nologo /std:c++17 /EHsc /W3 /D_CRT_SECURE_NO_WARNINGS /wd4244 /wd4267 /I"' +
    (Join-Path $PSScriptRoot 'tests/driver') + '" "' + $driverSource + '" /Fe:"' + $driverExe + '" /Fo:"' + $driverObj + '"'
& $env:ComSpec /d /s /c $driverCommand
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar teste do driver.' }
& $driverExe
if ($LASTEXITCODE -ne 0) { throw 'Falha no teste do driver.' }
