# Builds the whole game from this repository, ready to open in Unreal. Close Unreal first.
#
#   powershell -ExecutionPolicy Bypass -File Tools\setup.ps1              everything, or whatever isn't done yet
#   powershell -ExecutionPolicy Bypass -File Tools\setup.ps1 -Check       only look whether this PC has what it needs
#   powershell -ExecutionPolicy Bypass -File Tools\setup.ps1 -From house  do this step and the ones after it again
#
# Also: -Engine and -Blender say where those are, -NoTests leaves the tests out, and -UnrealArguments is given to Unreal as it is.
# For example -UnrealArguments "-DDC=Warm" keeps what Unreal prepares apart from its usual cache, like on a new PC.
#
# The steps: download, mannequin, compile, faces, models, heads, import, clothes, house, tests.
# Each one writes its log to Saved\Setup. The last line is SETUP_OK or SETUP_FAILED.
param([string]$Engine, [string]$Blender, [string]$From, [string]$UnrealArguments, [switch]$Check, [switch]$NoTests)
$ErrorActionPreference = "Stop"
$root = (Resolve-Path "$PSScriptRoot\..").Path
$project = "$root\SawHimselfOut.uproject"
$work = "$root\Saved\Setup"
$scripts = "$root\Tools".Replace("\", "/")  # Unreal reads a backslash in these as the start of a special character.
$steps = "download", "mannequin", "compile", "faces", "models", "heads", "import", "clothes", "house", "tests"

function Stop-Setup([string]$Why) {
    Write-Output "SETUP_FAILED $Why"
    exit 1
}

function Start-Tool([string]$Name, [string]$Program, [string]$Arguments) {
    # No window, and everything it says goes to a log.
    $p = Start-Process -FilePath $Program -ArgumentList $Arguments -PassThru -WindowStyle Hidden -WorkingDirectory $root `
        -RedirectStandardOutput "$work\$Name.log" -RedirectStandardError "$work\$Name.errors.log"
    $null = $p.Handle  # Without this, Windows PowerShell forgets the exit code.
    [pscustomobject]@{ Name = $Name; Process = $p }
}

function Complete-Tool($Tool, [string]$Wanted, [int]$Times = 1) {
    $Tool.Process.WaitForExit()
    $log = "$work\$($Tool.Name).log"
    $found = @(Select-String -Path $log -Pattern "$Wanted.*" -CaseSensitive | ForEach-Object { $_.Matches[0].Value } | Select-Object -Unique)
    if ($found.Count -lt $Times) {
        $clues = Select-String -Path $log, "$work\$($Tool.Name).errors.log" -Pattern "Error:|error [A-Z]+\d+|Traceback|Fatal error" |
            Where-Object { $_.Line -notmatch "CDO Constructor" } | Select-Object -First 8  # Those are files that a later step makes.
        $clues | ForEach-Object { Write-Output ("    " + $_.Line.Trim()) }
        Stop-Setup "in $($Tool.Name), exit code $($Tool.Process.ExitCode). It never said $Wanted. The whole story is in $log"
    }
    $found | ForEach-Object { Write-Output "    $_" }
}

function Start-Blender([string]$Name, [string]$Script, [string]$Rest = "") {
    Start-Tool $Name $Blender "--background --factory-startup --python-exit-code 1 --python `"$root\Tools\$Script`" $Rest"
}

function Start-Unreal([string]$Name, [string]$Arguments) {
    Start-Tool $Name "$Engine\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "`"$project`" $Arguments -unattended -nosplash -nopause -RenderOffscreen -stdout -FullStdOutLogOutput $UnrealArguments"
}

# What this PC needs

$missing = @()
if (-not $Engine) {
    $places = @("$HOME\Epic Games\UE_5.9")
    foreach ($drive in Get-PSDrive -PSProvider FileSystem) {
        $places += "$($drive.Root)Program Files\Epic Games\UE_5.9", "$($drive.Root)Epic Games\UE_5.9", "$($drive.Root)UE_5.9"
    }
    $Engine = $places | Where-Object { Test-Path "$_\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" } | Select-Object -First 1
}
$mannequins = "$Engine\Templates\TemplateResources\High\Characters\Content\Mannequins"
if (-not $Engine -or -not (Test-Path "$Engine\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")) {
    $missing += "Unreal Engine 5.9, from the Epic Games launcher. If it is in an unusual folder, add -Engine `"D:\Folder\UE_5.9`""
} else {
    if (-not (Test-Path $mannequins)) { $missing += "Unreal's templates. In the Epic Games launcher, open the options of Unreal 5.9 and add Templates and Feature Packs" }
    if (-not (Test-Path "$Engine\Engine\Plugins\MetaHuman\MetaHumanCharacter\Content\Face\SKM_Face.uasset")) {
        $missing += "Unreal's MetaHuman files. In the Epic Games launcher, open the options of Unreal 5.9 and add everything called MetaHuman"
    }
}
if (-not $Blender) {
    $Blender = Get-ChildItem "$env:ProgramFiles\Blender Foundation\Blender *\blender.exe" -ErrorAction SilentlyContinue |
        Sort-Object { [version]($_.Directory.Name -replace "[^\d.]", "") } -Descending | Select-Object -First 1 -ExpandProperty FullName
}
if (-not $Blender -or -not (Test-Path $Blender)) {
    $missing += "Blender 5.3, from blender.org. If it is in an unusual folder, add -Blender `"D:\Folder\blender.exe`""
}
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere) -or -not (& $vswhere -products * -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath)) {
    $missing += "Visual Studio with the workload Game development with C++, from visualstudio.microsoft.com"
}
$drive = Get-PSDrive ($root.Substring(0, 1))
if ($drive.Free -lt 15GB) { $missing += "15 GB of free space on drive $($drive.Name):" }
if ($From -and $From -notin $steps) { $missing += "a step that exists. -From can be: $($steps -join ', ')" }
if ($missing) {
    Write-Output "This PC still needs:"
    $missing | ForEach-Object { Write-Output "  - $_" }
    Stop-Setup "nothing was changed"
}
Write-Output "Unreal:  $Engine"
Write-Output "Blender: $Blender"
if ($Blender -notmatch "Blender 5\.3") { Write-Output "         (made with Blender 5.3, so another version may give errors)" }
if ($Check) { Write-Output "SETUP_OK this PC has what it needs"; exit 0 }
if (Get-CimInstance Win32_Process -Filter "Name like 'UnrealEditor%'" | Where-Object { $_.CommandLine -and $_.CommandLine.Contains($root) }) {
    Stop-Setup "this project is open in Unreal. Close it and try again"
}

# The work

New-Item -ItemType Directory -Force "$work\done", "$work\previews" | Out-Null
if ($From) { $steps[$steps.IndexOf($From)..($steps.Count - 1)] | ForEach-Object { Remove-Item "$work\done\$_" -ErrorAction SilentlyContinue } }
$sources = "$root\Saved\Sources"
$modelArguments = "-- `"$sources\models`" `"$work\previews`" `"$sources\textures`""

$do = @{
    download  = { Complete-Tool (Start-Blender "download" "download_sources.py" "-- `"$sources`"") "SOURCES_OK" }
    mannequin = {
        $names = @(Get-Content "$root\Tools\mannequin.txt" | Where-Object { $_ })
        foreach ($name in $names) {
            $target = Join-Path "$root\Content\Characters\Mannequins" $name
            New-Item -ItemType Directory -Force (Split-Path $target) | Out-Null
            Copy-Item (Join-Path $mannequins $name) $target -Force
        }
        Write-Output "    MANNEQUIN_OK $($names.Count) files from your own Unreal"
    }
    compile   = {
        $build = Start-Tool "compile" "$env:ComSpec" "/c `"`"$Engine\Engine\Build\BatchFiles\Build.bat`" SawHimselfOutEditor Win64 Development `"-Project=$project`" -WaitMutex`""
        Complete-Tool $build "Result: Succeeded"
    }
    faces     = { Complete-Tool (Start-Unreal "faces" "-EnablePlugins=MetaHuman,MetaHumanCharacter -ExecutePythonScript=`"$scripts/export_faces.py`"") "FACES_OK" }
    models    = {
        $models = Start-Blender "models" "make_models.py" $modelArguments
        $forest = Start-Blender "forest" "make_forest.py" $modelArguments
        $music = Start-Blender "music" "make_music.py"
        Complete-Tool (Start-Blender "sounds" "make_sounds.py") "SOUNDS_OK"
        Complete-Tool (Start-Blender "recordings" "cut_recordings.py") "CUTS_OK"
        Complete-Tool $music "MUSIC_OK"
        Complete-Tool $models "MODELS_OK"
        Complete-Tool $forest "FOREST_OK"
    }
    heads     = { Complete-Tool (Start-Blender "heads" "make_heads.py") "HEADS_OK" }
    import    = {
        # Unreal crashes if the materials are rewritten while the game's classes use them, so they start from nothing.
        if (Test-Path "$root\Content\Materials") { Remove-Item -Recurse -Force "$root\Content\Materials" }
        Complete-Tool (Start-Unreal "import" "-ExecutePythonScript=`"$scripts/import_assets.py`"") "IMPORT_OK"
    }
    clothes   = { Complete-Tool (Start-Unreal "clothes" "-EnablePlugins=GeometryScripting -ExecutePythonScript=`"$scripts/dress_tom.py`"") "DRESS_OK" 3 }
    house     = {
        $house = Start-Unreal "house" "-ExecCmds=`"py $scripts/build_house.py, py $scripts/bake_navigation.py`""
        Complete-Tool $house "(HOUSE|NAV)_OK" 2
    }
    tests     = {
        $tests = Start-Unreal "tests" "-ExecCmds=`"Automation RunTests SawHimselfOut;Quit`""
        $tests.Process.WaitForExit()
        $good = @(Select-String -Path "$work\tests.log" -Pattern "Test Completed. Result=\{Success\}").Count
        $bad = @(Select-String -Path "$work\tests.log" -Pattern "Test Completed. Result=\{Fail\} Name=\{(\w+)\}" | ForEach-Object { $_.Matches[0].Groups[1].Value } | Select-Object -Unique)
        if ($bad) { Stop-Setup "the game was built, but these tests failed: $($bad -join ', '). See $work\tests.log" }
        if ($good -lt 28) { Stop-Setup "the game was built, but only $good tests ran. See $work\tests.log" }
        Write-Output "    TESTS_OK $good passed"
    }
}

$start = Get-Date
foreach ($step in $steps) {
    if ($step -eq "tests" -and $NoTests) { continue }
    if (Test-Path "$work\done\$step") { Write-Output "$step was already done"; continue }
    Write-Output "$step ..."
    $began = Get-Date
    & $do[$step]
    New-Item -ItemType File -Force "$work\done\$step" | Out-Null
    Write-Output ("    {0:mm\:ss}" -f ((Get-Date) - $began))
}
Write-Output ("SETUP_OK after {0:hh\:mm\:ss}. Open SawHimselfOut.uproject and press Play" -f ((Get-Date) - $start))
