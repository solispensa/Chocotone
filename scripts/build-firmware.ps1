# Chocotone Dual-Target Firmware Build Script (Classic ESP32 + ESP32-S3)
# Compiles Chocotone_v1.6.0_beta for both Classic ESP32 and ESP32-S3 using arduino-cli
# (with Huge APP 3MB/1MB SPIFFS partition scheme) and updates firmware/ binaries + index.json.

param(
    [string]$SketchDir = "Chocotone_v1.6.0_beta",
    [string]$ArduinoCli = "",
    [string]$ArduinoConfig = "$env:USERPROFILE\.arduinoIDE\arduino-cli.yaml"
)

$ErrorActionPreference = "Stop"

$manifest = Get-Content -Path "manifest.json" | ConvertFrom-Json
$VERSION = $manifest.version
$ESP32_BIN_NAME = "chocotone_v${VERSION}_esp32.bin"
$S3_BIN_NAME    = "chocotone_v${VERSION}_esp32s3.bin"

Write-Host "=== Chocotone Dual-Chip Firmware Builder ===" -ForegroundColor Cyan
Write-Host "Version : $VERSION" -ForegroundColor Yellow
Write-Host "Sketch  : $SketchDir" -ForegroundColor Yellow
Write-Host ""

# Auto-detect arduino-cli if not passed explicitly
if (-not $ArduinoCli) {
    $cmd = Get-Command "arduino-cli" -ErrorAction SilentlyContinue
    if ($cmd) {
        $ArduinoCli = $cmd.Source
    } else {
        $candidates = @(
            "$env:USERPROFILE\Downloads\arduino-cli_1.4.0_Windows_64bit\arduino-cli.exe",
            "$env:LOCALAPPDATA\Programs\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe",
            "$env:ProgramFiles\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe"
        )
        foreach ($c in $candidates) {
            if (Test-Path $c) { $ArduinoCli = $c; break }
        }
    }
}

if (-not $ArduinoCli -or -not (Test-Path $ArduinoCli)) {
    Write-Host "Error: arduino-cli.exe not found. Pass -ArduinoCli <path> or add arduino-cli to PATH." -ForegroundColor Red
    exit 1
}

$cfgArgs = @()
if (Test-Path $ArduinoConfig) {
    $cfgArgs = @("--config-file", $ArduinoConfig)
}

$buildEsp32 = Join-Path $env:TEMP "chocotone_build_esp32"
$buildS3    = Join-Path $env:TEMP "chocotone_build_esp32s3"
$sketchIno  = Split-Path $SketchDir -Leaf

Write-Host "[1/3] Compiling Classic ESP32 (PartitionScheme=huge_app)..." -ForegroundColor Green
& $ArduinoCli compile @cfgArgs --fqbn "esp32:esp32:esp32:PartitionScheme=huge_app" --warnings default --build-path $buildEsp32 $SketchDir
if ($LASTEXITCODE -ne 0) { throw "Classic ESP32 build failed with exit code $LASTEXITCODE" }

Write-Host ""
Write-Host "[2/3] Compiling ESP32-S3 (PartitionScheme=huge_app, USBMode=default, CDCOnBoot=default)..." -ForegroundColor Green
& $ArduinoCli compile @cfgArgs --fqbn "esp32:esp32:esp32s3:PartitionScheme=huge_app,USBMode=default,CDCOnBoot=default" --warnings default --build-path $buildS3 $SketchDir
if ($LASTEXITCODE -ne 0) { throw "ESP32-S3 build failed with exit code $LASTEXITCODE" }

Write-Host ""
Write-Host "[3/3] Copying binaries to firmware/..." -ForegroundColor Green
Copy-Item -Path (Join-Path $buildEsp32 "$sketchIno.ino.bin") -Destination "firmware\$ESP32_BIN_NAME" -Force
Copy-Item -Path (Join-Path $buildEsp32 "$sketchIno.ino.bootloader.bin") -Destination "firmware\bootloader_esp32.bin" -Force
Copy-Item -Path (Join-Path $buildEsp32 "$sketchIno.ino.partitions.bin") -Destination "firmware\partitions_esp32.bin" -Force

Copy-Item -Path (Join-Path $buildS3 "$sketchIno.ino.bin") -Destination "firmware\$S3_BIN_NAME" -Force
Copy-Item -Path (Join-Path $buildS3 "$sketchIno.ino.bootloader.bin") -Destination "firmware\bootloader_esp32s3.bin" -Force
Copy-Item -Path (Join-Path $buildS3 "$sketchIno.ino.partitions.bin") -Destination "firmware\partitions_esp32s3.bin" -Force

Write-Host "  -> firmware\$ESP32_BIN_NAME" -ForegroundColor Green
Write-Host "  -> firmware\$S3_BIN_NAME" -ForegroundColor Green

# Update firmware/index.json preserving rich metadata
$newEntry = [ordered]@{
    version     = $VERSION
    file        = $ESP32_BIN_NAME
    file_s3     = $S3_BIN_NAME
    label       = "Recommended - Studio HUD, 8 Fonts, USB Host/DAW & S3 Support"
    editor      = "../chocotone_midi_editor.html"
    editorLabel = "Open Chocotone MIDI Editor (v1.6)"
    chips       = @("ESP32", "ESP32-S3")
}

$otherVersions = @()
if (Test-Path "firmware\index.json") {
    $existing = Get-Content -Path "firmware\index.json" | ConvertFrom-Json
    $otherVersions = @($existing.versions | Where-Object { $_.version -ne $VERSION })
}

$indexObj = [ordered]@{
    latest   = $VERSION
    versions = @($newEntry) + $otherVersions
}
$indexObj | ConvertTo-Json -Depth 5 | Set-Content -Path "firmware\index.json" -Encoding UTF8

Write-Host "Updated: firmware\index.json" -ForegroundColor Green
Write-Host ""
Write-Host "=== DUAL-CHIP BUILD COMPLETE ===" -ForegroundColor Cyan
