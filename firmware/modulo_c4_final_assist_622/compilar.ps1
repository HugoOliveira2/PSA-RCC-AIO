param([string]$ArduinoRoot = "${env:ProgramFiles(x86)}\Arduino")
$ErrorActionPreference = 'Stop'
$builder = Join-Path $ArduinoRoot 'arduino-builder.exe'
if (-not (Test-Path -LiteralPath $builder)) { throw 'Informe -ArduinoRoot com a IDE Arduino 1.8.x.' }
$build = Join-Path $PSScriptRoot '../.build/modulo_c4_final_assist_622'
New-Item -ItemType Directory -Force -Path $build | Out-Null
& $builder -compile -hardware (Join-Path $ArduinoRoot 'hardware') `
    -tools (Join-Path $ArduinoRoot 'tools-builder') `
    -tools (Join-Path $ArduinoRoot 'hardware/tools/avr') `
    -built-in-libraries (Join-Path $ArduinoRoot 'libraries') `
    -fqbn arduino:avr:uno -warnings all -build-path $build `
    (Join-Path $PSScriptRoot 'modulo_c4_final_assist_622.ino')
if ($LASTEXITCODE -ne 0) { throw 'Falha na compilacao Uno.' }
Copy-Item -LiteralPath (Join-Path $build 'modulo_c4_final_assist_622.ino.hex') `
    -Destination (Join-Path $PSScriptRoot 'modulo_c4_final_assist_622.hex') -Force
