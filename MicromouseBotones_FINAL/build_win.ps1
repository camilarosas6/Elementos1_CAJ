# Compila el proyecto en Windows con las herramientas de la extension
# "Raspberry Pi Pico" de VS Code (carpeta %USERPROFILE%\.pico-sdk).
$ErrorActionPreference = "Stop"
Set-Location -Path $PSScriptRoot

$Root = Join-Path $env:USERPROFILE ".pico-sdk"
if (-not $env:PICO_SDK_PATH)       { $env:PICO_SDK_PATH = Join-Path $Root "sdk\2.3.1" }
if (-not $env:PICO_TOOLCHAIN_PATH) { $env:PICO_TOOLCHAIN_PATH = Join-Path $Root "toolchain\13_2_Rel1" }
$Picotool = Join-Path $Root "picotool\2.3.1\picotool"
$env:PATH = "$env:PICO_TOOLCHAIN_PATH\bin;$Picotool;$env:PATH"

function Find-Tool($name, $base) {
    $cmd = Get-Command $name -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    $found = Get-ChildItem -Path $base -Recurse -Filter "$name.exe" -ErrorAction SilentlyContinue |
             Select-Object -First 1
    if ($found) { return $found.FullName }
    throw "No se encontro $name. Instala las herramientas de la extension Raspberry Pi Pico."
}

$Cmake = Find-Tool "cmake" (Join-Path $Root "cmake")
$Ninja = Find-Tool "ninja" (Join-Path $Root "ninja")

if (-not (Test-Path (Join-Path $env:PICO_SDK_PATH "pico_sdk_init.cmake"))) {
    throw "No se encontro el Pico SDK en $env:PICO_SDK_PATH"
}

& $Cmake -S . -B build -G Ninja "-DCMAKE_MAKE_PROGRAM=$Ninja" -DPICO_BOARD=pico2_w
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $Cmake --build build
exit $LASTEXITCODE
