# verify.ps1 - checks the firmware against the simulator on this PC
# ---------------------------------------------------------------------
#   1. Regenerates bitmaps, sounds, font and sprites from the simulator
#      (only with -Regenerate; it overwrites those five files)
#   2. Draws about 650 frames with the simulator's JavaScript and with the
#      firmware's C++ (faces, switch steps, screens, events, and the
#      minigames played out step by step), and compares them pixel by pixel
#   3. Synthesises every sound both ways and compares them sample by sample
#   4. Runs the device-behaviour scenarios and the calendar tests
#
# Needs Node.js and g++ (MSYS2 UCRT64). Arduino never compiles this folder.
# Usage, from PowerShell:
#   .\verify.ps1                                    uses code/simulator/OLED_Face_Simulator.html
#   .\verify.ps1 -Regenerate                        after changing names, photos, sounds or messages
param(
    [string]$Simulator = "$PSScriptRoot\..\..\simulator\OLED_Face_Simulator.html",
    [switch]$Regenerate
)
$ErrorActionPreference = "Stop"
$fv = (Resolve-Path "$PSScriptRoot\..").Path
$sim = (Resolve-Path $Simulator).Path
$tmp = Join-Path ([IO.Path]::GetTempPath()) "makeup-stand-verify"
New-Item -ItemType Directory -Force $tmp | Out-Null
if (Test-Path "C:\msys64\ucrt64\bin") { $env:PATH = "C:\msys64\ucrt64\bin;$env:PATH" }
$failed = @()

function Build($name, $sources) {
    $ErrorActionPreference = "Continue"      # g++ warnings go to stderr; only the exit code matters
    $srcs = @($sources | ForEach-Object { "$fv\$_" })
    & g++ -std=c++17 -O1 -Wall "-I$fv" "$PSScriptRoot\harness\$name.cpp" @srcs -o "$tmp\$name.exe"
    if ($LASTEXITCODE -ne 0) { throw "g++ failed on $name" }
}

if ($Regenerate) {
    Write-Host "`n== Regenerating assets from $sim"
    node "$PSScriptRoot\gen_assets.js" $sim $fv
}

Write-Host "`n== Frames: firmware vs simulator"
node "$PSScriptRoot\scenes.js" "$tmp\scenes.txt" $sim
node "$PSScriptRoot\ref_render.js" $sim "$tmp\scenes.txt" "$tmp\ref.bin"
Build "render_cpp" @("face_engine.cpp", "expressions.cpp", "text.cpp", "anims.cpp", "games.cpp", "assets.cpp", "bitmaps.cpp")
& "$tmp\render_cpp.exe" "$tmp\scenes.txt" "$tmp\cpp.bin"
node "$PSScriptRoot\compare.js" "$tmp\scenes.txt" "$tmp\ref.bin" "$tmp\cpp.bin" "$tmp\worst_frames.png"
if ($LASTEXITCODE -ne 0) { $failed += "frames" }

Write-Host "`n== Sounds: firmware vs simulator"
Build "synth_cpp" @("synth.cpp", "assets.cpp")
& "$tmp\synth_cpp.exe" "$tmp\synth.bin"
node "$PSScriptRoot\compare_sound.js" $sim "$tmp\synth.bin"
if ($LASTEXITCODE -ne 0) { $failed += "sounds" }

Write-Host "`n== Behaviour scenarios"
Build "device_test" @("device.cpp", "clock_time.cpp", "face_engine.cpp", "expressions.cpp", "text.cpp", "anims.cpp", "games.cpp", "assets.cpp", "bitmaps.cpp")
& "$tmp\device_test.exe"
if ($LASTEXITCODE -ne 0) { $failed += "behaviour" }

Write-Host "`n== Calendar and UK summer time"
Build "clock_test" @("clock_time.cpp")
& "$tmp\clock_test.exe"
if ($LASTEXITCODE -ne 0) { $failed += "clock" }

Write-Host ""
if ($failed.Count) { Write-Host "Needs a look: $($failed -join ', ')  (the worst frames are in $tmp\worst_frames.png)" }
else { Write-Host "All checks passed." }
