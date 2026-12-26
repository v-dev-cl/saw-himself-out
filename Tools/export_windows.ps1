# Makes a version of the game that runs without Unreal, in Builds\Saw Himself Out. Close the editor first.
# Takes about five minutes. -Test makes one that can run the tests, in Builds\Test.
param([string]$Engine = "$HOME\Epic Games\UE_5.9", [switch]$Test)
$ErrorActionPreference = "Stop"
$project = (Resolve-Path "$PSScriptRoot\..\SawHimselfOut.uproject").Path
$builds = Join-Path (Split-Path $project) "Builds"
$kind = if ($Test) { "Development" } else { "Shipping" }
$target = Join-Path $builds $(if ($Test) { "Test" } else { "Saw Himself Out" })
$log = Join-Path (Split-Path $project) "Saved\Logs\Export.log"

New-Item -ItemType Directory -Force $builds, (Split-Path $log) | Out-Null
if (Test-Path "$builds\Windows") { Remove-Item -Recurse -Force "$builds\Windows" }
& "$Engine\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$project" -noP4 -platform=Win64 "-clientconfig=$kind" `
    -build -cook -stage -pak -iostore -compressed -prereqs -nodebuginfo -archive "-archivedirectory=$builds" -unattended -utf8output > $log
if ($LASTEXITCODE -ne 0) { Write-Output "EXPORT_FAILED. The reason is near the end of $log"; exit 1 }
if (Select-String -Path $log -Pattern "fix material usage flag" -Quiet) { Write-Output "EXPORT_FAILED. Something would turn grey. Look for 'usage flag' in $log"; exit 1 }
if (Test-Path $target) { Remove-Item -Recurse -Force $target }
Move-Item "$builds\Windows" $target
Write-Output "EXPORT_OK $target"
