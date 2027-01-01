$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$ffmpeg = Join-Path $PSScriptRoot 'out\codecs\ffmpeg.exe'
if (!(Test-Path $ffmpeg)) { throw 'Copy the packaged codecs directory into out first.' }
& .\build.cmd test
if ($LASTEXITCODE) { throw 'build' }
& blood test --all-reaching
if ($LASTEXITCODE) { throw 'Blood' }
$dir=New-Item -Type Directory -Path (Join-Path $PWD ('out\test-'+[guid]::NewGuid()))
Push-Location $dir.FullName
try {
    & $ffmpeg -nostdin -v error -f lavfi -i testsrc2=s=384x216:r=24 -f lavfi -i anullsrc=r=44100:cl=stereo -t 10 -map 0:v -map 1:a -map 1:a -c:v libx264 -preset ultrafast -c:a aac dual.mkv
    if ($LASTEXITCODE) { throw 'ffmpeg' }
    $p=Start-Process ..\PlayerQVTest.exe -ArgumentList '--preview dual.mkv' -PassThru -WindowStyle Hidden
    if (!$p.WaitForExit(25000) -or $p.ExitCode) { throw 'player' }
    if ((Get-Content window.txt) -ne '1 1 1') { throw 'Window frame, title drag or resize hit test failed' }
    $r=(Get-Content playback.txt) -split ' '
    if ($r[0] -ne '1' -or $r[1] -ne '1' -or [int]$r[2] -lt 5000 -or [int]$r[2] -gt 8500 -or $r[3] -ne '0' -or $r[4] -ne '1' -or $r[5] -ne '125' -or $r[6] -ne '111') { throw "Unexpected playback result $r" }
    $gestures=(Get-Content gestures.txt) -split ' '
    if ($gestures[0] -ne '125' -or $gestures[1] -ne '100' -or [int]$gestures[2] -lt 7500 -or $gestures[3] -ne '0' -or [int]$gestures[4] -le 0) { throw "Gesture check: $gestures" }
    $commit=(Get-Content commit.txt) -split ' '
    if ($commit[0] -ne '110' -or [int]$commit[1] -lt 2200 -or [int]$commit[1] -gt 2600 -or $commit[2] -ne '0') { throw "Gesture commit: $commit" }
    if ((Get-Item capture.png).Length -lt 3000) { throw 'Missing frame' }
    Write-Host "Passed. Output in $dir"
} finally { Pop-Location }
