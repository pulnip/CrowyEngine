# The Editor's dock over the command port, blind: a scripted run (--port-input,
# held) opens Backlot, takes Explore (the Editor starts in Panel) and checks
# that SceneView matches the picture Game draws of Backlot, on the Scene tab
# and, at tolerance 0, on the Game tab of a Play held at its first frame; then
# it takes Panel mode, which shows the dock, and checks where the viewport sits
# in the window, then takes Explore, which hides it, and checks that the
# viewport is the whole window. A second run starts on Playground, takes
# Explore and opens Backlot with open_scene, which must draw the same
# pictures. The captures of the window and of SceneView stay in the out-dir to
# be looked at; the panels and the Inspector's selection are only seen there.
#
# usage: Tools/editor_dock.ps1 [-Out captures\editor-dock] [-Exe build\bin\Debug\Editor.exe] [-Port 27570] [-Scene Content\Backlot\Backlot.json]
#
# Debug builds only (the port). Run from the repository root; ImageCompareCheck
# and Game are built next to the exe. The script throws on the first step that
# fails.
param(
    [string]$Out = "captures\editor-dock",
    [string]$Exe = "build\bin\Debug\Editor.exe",
    [int]$Port = 27570,
    [string]$Scene = "Content\Backlot\Backlot.json"
)

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "port.ps1")
Set-PortNumber $Port

$repoRoot = Split-Path -Parent $PSScriptRoot
$Exe = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Exe)
$width = 1280
$height = 720
$tool = Join-Path (Split-Path -Parent $Exe) "ImageCompareCheck.exe"
$game = Join-Path (Split-Path -Parent $Exe) "Game.exe"
foreach ($built in $tool, $game) {
    if (-not (Test-Path $built)) {
        throw "the run needs $built; build it first"
    }
}
$playgroundFile = "Engine\Render\Sample\Playground\Playground.json"
$null = New-Item -ItemType Directory -Force -Path $Out
$Out = (Resolve-Path $Out).Path

function Assert-That([bool]$Condition, [string]$What) {
    if (-not $Condition) {
        throw "FAIL: $What"
    }
    Write-Host "ok: $What"
}

# frames of the held loop
function Step-Frames([int]$Count = 1) {
    $to = ([int](Invoke-Port ping).frame) + $Count
    $null = Invoke-Port run @{ frames = $Count }
    $null = Invoke-Port wait_frame @{ frame = $to }
}

# a verb a held loop answers once a frame has run it, with frames stepped one
# at a time until it does
function Invoke-Stepping([string]$Verb, [hashtable]$Arguments = @{}) {
    $uri = "http://127.0.0.1:$Port/rpc"
    $body = @{ cmd = $Verb; args = $Arguments } | ConvertTo-Json -Depth 4 -Compress
    $job = Start-Job -ScriptBlock {
        param($uri, $body)
        Invoke-RestMethod -Method Post -Uri $uri -Body $body -ContentType "application/json"
    } -ArgumentList $uri, $body
    $deadline = (Get-Date).AddSeconds(10)
    while ($job.State -eq "Running") {
        if ((Get-Date) -gt $deadline) {
            Remove-Job -Job $job -Force
            throw "$Verb is still unanswered after 10 s"
        }
        Step-Frames 1
    }
    $answer = Receive-Job -Job $job -Wait
    Remove-Job $job
    return $answer
}

function Wait-Captures {
    $deadline = (Get-Date).AddSeconds(30)
    while ((Invoke-Port ping).capturesPending -ne 0) {
        if ((Get-Date) -gt $deadline) {
            throw "the capture is still pending after 30 s"
        }
        Start-Sleep -Milliseconds 50
    }
}

# the SceneView target of the next frame, written
function Save-ViewFrame([string]$Path) {
    $frame = @((Invoke-Port capture_frame @{ path = $Path; target = "SceneView" }).frames)[0]
    $null = Invoke-Port run @{ until = $frame }
    $null = Invoke-Port wait_frame @{ frame = $frame }
    Wait-Captures
}

function Test-FillsWindow($View) {
    return $View.visible -and $View.x -eq 0 -and $View.y -eq 0 -and $View.width -eq $width -and $View.height -eq $height
}

function Test-Docked($View) {
    return $View.visible -and $View.x -ge 0 -and $View.y -ge 0 -and $View.width -gt 1 -and $View.height -gt 1 -and
        ($View.x + $View.width) -le $width -and ($View.y + $View.height) -le $height -and
        $View.width -lt $width -and $View.height -lt $height
}

function Start-App([string]$SceneFile) {
    $answers = $true
    try {
        $null = Invoke-Port ping
    }
    catch {
        $answers = $false
    }
    if ($answers) {
        throw "port $Port already answers; close what holds it first"
    }
    $saved = @{}
    foreach ($name in "CROWY_COMMAND_PORT", "CROWY_DEBUG", "CROWY_WINDOW_DISPLAY") {
        $saved[$name] = [Environment]::GetEnvironmentVariable($name)
    }
    $env:CROWY_COMMAND_PORT = "$Port"
    $env:CROWY_WINDOW_DISPLAY = "1"
    [Environment]::SetEnvironmentVariable("CROWY_DEBUG", $null)
    try {
        $process = Start-Process -FilePath $Exe -ArgumentList @("`"$SceneFile`"", "--port-input", "--hold") -PassThru -WorkingDirectory $repoRoot
    }
    finally {
        foreach ($name in $saved.Keys) {
            [Environment]::SetEnvironmentVariable($name, $saved[$name])
        }
    }
    $null = $process.Handle
    try {
        $null = Wait-Port 120
    }
    catch {
        if (-not $process.HasExited) {
            $process.Kill()
        }
        throw
    }
    return $process
}

# a BMP against a PNG at a tolerance
function Assert-Matches([string]$Bmp, [string]$Reference, [int]$Tolerance, [string]$What) {
    $png = [IO.Path]::ChangeExtension($Bmp, ".png")
    & $tool --convert $Bmp $png | Out-Null
    Assert-That ($LASTEXITCODE -eq 0) "$What`: the capture converted"
    $report = & $tool $png $Reference --tolerance $Tolerance 2>&1 | Out-String
    Assert-That ($LASTEXITCODE -eq 0) "$What matches $Reference at tolerance $Tolerance$(if ($LASTEXITCODE -ne 0) { ": $report" })"
}

# the Explore view of Backlot on the Scene tab and on the Game tab of a Play
# held at its first frame
function Test-BacklotPictures([string]$Name) {
    Assert-That ((Get-PortProperty view mode) -eq "Explore") "${Name}: the mode is Explore"
    $null = Invoke-Port set_tab @{ tab = "Scene" }
    Step-Frames 2
    Assert-That ((Get-PortProperty view tab) -eq "Scene") "${Name}: the Scene tab is shown"
    Assert-That (Test-FillsWindow (Get-PortProperty view)) "${Name}: the view reads the whole ${width}x$height window"
    $sceneBmp = Join-Path $Out "$Name-scene.bmp"
    $gameBmp = Join-Path $Out "$Name-game.bmp"
    Remove-Item -Force -ErrorAction SilentlyContinue $sceneBmp, $gameBmp
    Save-ViewFrame $sceneBmp
    Assert-Matches $sceneBmp $reference 2 "${Name}: the Scene tab"
    $null = Invoke-Port set_tab @{ tab = "Game" }
    $null = Invoke-Stepping play @{ paused = $true }
    Step-Frames 2
    Assert-That ((Get-PortProperty view tab) -eq "Game") "${Name}: the Game tab is shown"
    Assert-That ((Get-PortProperty view playing) -eq $true) "${Name}: the Play runs"
    Save-ViewFrame $gameBmp
    Assert-Matches $gameBmp $reference 0 "${Name}: the Game tab"
    $null = Invoke-Stepping stop
    $null = Invoke-Port set_tab @{ tab = "Scene" }
    Step-Frames 2
    Assert-That ((Get-PortProperty view playing) -eq $false) "${Name}: the Play stopped"
    Assert-That ((Get-PortProperty view tab) -eq "Scene") "${Name}: the Scene tab is back"
}

# 0. the reference: the picture Game draws of the scene at its first frame
$referenceBmp = Join-Path $Out "reference.bmp"
$reference = Join-Path $Out "reference.png"
Remove-Item -Force -ErrorAction SilentlyContinue $referenceBmp, $reference
$saved = @{}
foreach ($name in "CROWY_COMMAND_PORT", "CROWY_WINDOW_DISPLAY") {
    $saved[$name] = [Environment]::GetEnvironmentVariable($name)
}
$env:CROWY_COMMAND_PORT = "0"
$env:CROWY_WINDOW_DISPLAY = "1"
try {
    $captured = Start-Process -FilePath $game -ArgumentList @("`"$Scene`"", "--capture-frame", "1", "`"$referenceBmp`"", "--exit-after-frame", "1") -PassThru -Wait -WorkingDirectory $repoRoot
}
finally {
    foreach ($name in $saved.Keys) {
        [Environment]::SetEnvironmentVariable($name, $saved[$name])
    }
}
Assert-That ($captured.ExitCode -eq 0) "the Game captured frame 1"
& $tool --convert $referenceBmp $reference | Out-Null
Assert-That ($LASTEXITCODE -eq 0) "the reference converted"

$process = $null
try {
    $process = Start-App $Scene
    Step-Frames 3

    # 1. Explore hides the dock: the viewport is the window
    $null = Invoke-Port set_mode @{ mode = "Explore" }
    Step-Frames 5
    $view = Get-PortProperty view
    Assert-That (Test-FillsWindow $view) "before the dock the viewport fills the ${width}x$height window"

    # 1b. Explore, before anything is selected: Backlot's pictures
    Test-BacklotPictures "backlot"

    # 2. the dock on: the viewport is a window among the panels
    $null = Invoke-Port set_mode @{ mode = "Panel" }
    Step-Frames 5
    $view = Get-PortProperty view
    Assert-That (Test-Docked $view) "the docked viewport is visible, inside the window and smaller than it ($($view.x), $($view.y), $($view.width)x$($view.height))"

    $watch = [Diagnostics.Stopwatch]::StartNew()
    Step-Frames 100
    Write-Host "ok: 100 frames of the dock took $($watch.ElapsedMilliseconds) ms"

    $actors = (Get-Content -Raw $Scene | ConvertFrom-Json).actors
    $counts = @{}
    foreach ($actor in $actors) {
        if ($actor.name) {
            $counts[$actor.name] = 1 + [int]$counts[$actor.name]
        }
    }
    $name = ($actors | Where-Object { $_.name -and $counts[$_.name] -eq 1 } | Select-Object -First 1).name
    Set-PortProperty editor selected $name
    Assert-That ((Get-PortProperty editor selected) -eq $name) "$name selected"
    Step-Frames 3
    $dock = Join-Path $Out "dock.bmp"
    $dockView = Join-Path $Out "dock-view.bmp"
    Remove-Item -Force -ErrorAction SilentlyContinue $dock, $dockView
    Save-PortFrame $dock
    Save-ViewFrame $dockView
    Assert-That ((Test-Path $dock) -and (Test-Path $dockView)) "dock.bmp and dock-view.bmp are in $Out"

    # 3. the dock off: the window again
    $null = Invoke-Port set_mode @{ mode = "Explore" }
    Step-Frames 5
    $view = Get-PortProperty view
    Assert-That (Test-FillsWindow $view) "with the dock off the viewport fills the window"

    # 4. and on again: the layout comes back
    $null = Invoke-Port set_mode @{ mode = "Panel" }
    Step-Frames 5
    Assert-That (Test-Docked (Get-PortProperty view)) "the docked viewport is back after the dock was off"

    # 5. a load in mid-run: Playground first, then Backlot through open_scene
    $null = Invoke-Port run
    $null = Invoke-Port quit
    $null = $process.WaitForExit(30000)
    Assert-That $process.HasExited "Editor quit by itself"
    $process = Start-App $playgroundFile
    Step-Frames 3
    $null = Invoke-Port set_mode @{ mode = "Explore" }
    Step-Frames 5
    $opened = Invoke-Stepping open_scene @{ path = $Scene }
    Assert-That ($opened.ok -eq $true) "open_scene of Backlot answered"
    Step-Frames 3
    Assert-That ((Get-PortProperty scene path) -match "Backlot\.json") "Backlot is the open scene"
    Test-BacklotPictures "opened"

    $null = Invoke-Port run
    $null = Invoke-Port quit
    $null = $process.WaitForExit(30000)
    Assert-That $process.HasExited "Editor quit by itself"
}
finally {
    if ($null -ne $process -and -not $process.HasExited) {
        $process.Kill()
    }
}

Write-Host "the dock ran: $Out"
