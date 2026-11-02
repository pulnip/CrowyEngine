# The Editor's Play over the command port: a round trip that leaves the
# document byte for byte, the document refusing changes while it plays, Stop
# and Play in any order, an open that stops a Play, the Play drawing what the
# Game draws, a hundred tab changes in a hundred frames of a held Play
# drawing two pictures in alternation, and a quit with the Play running.
# Works on copies under the out-dir, never on repository files; the script
# throws on the first step that fails.
#
# The loop runs (no --hold) except in step 7: the verbs that change
# the session answer when a frame has run them.
#
# usage: Tools/editor_play.ps1 [-Out captures\editor-play] [-Exe build\bin\Debug\Editor.exe] [-Port 27560] [-Scene Engine\Render\Sample\Playground\Playground.json]
#
# Debug builds only (the port). Run from the repository root; ImageCompareCheck
# and Game are built next to the exe.
param(
    [string]$Out = "captures\editor-play",
    [string]$Exe = "build\bin\Debug\Editor.exe",
    [int]$Port = 27560,
    [string]$Scene = "Engine\Render\Sample\Playground\Playground.json"
)

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "port.ps1")
Set-PortNumber $Port

$repoRoot = Split-Path -Parent $PSScriptRoot
$Exe = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Exe)
$tool = Join-Path (Split-Path -Parent $Exe) "ImageCompareCheck.exe"
$game = Join-Path (Split-Path -Parent $Exe) "Game.exe"
foreach ($built in $tool, $game) {
    if (-not (Test-Path $built)) {
        throw "the run needs $built; build it first"
    }
}
$null = New-Item -ItemType Directory -Force -Path $Out
$Out = (Resolve-Path $Out).Path
$start = Join-Path $Out "start.json"
$a = Join-Path $Out "a.json"
$b = Join-Path $Out "b.json"
$t = Join-Path $Out "t.json"
Copy-Item (Join-Path $repoRoot $Scene) $start -Force

# the first actor whose name no other actor has
$actors = (Get-Content $start -Raw | ConvertFrom-Json).actors
$counts = @{}
foreach ($actor in $actors) {
    if ($actor.name) {
        $counts[$actor.name] = 1 + [int]$counts[$actor.name]
    }
}
$selected = ($actors | Where-Object { $_.name -and $counts[$_.name] -eq 1 } | Select-Object -First 1).name

function Assert-That([bool]$Condition, [string]$What) {
    if (-not $Condition) {
        throw "FAIL: $What"
    }
    Write-Host "ok: $What"
}

function Test-SameBytes([string]$First, [string]$Second) {
    return (Get-FileHash $First).Hash -eq (Get-FileHash $Second).Hash
}

# frames of the running loop that ended
function Wait-Frames([int]$Count = 1) {
    $null = Invoke-Port wait_frame @{ frame = ([int](Invoke-Port ping).frame) + $Count }
}

# the error the port answered, empty when the verb did not fail
function Get-Failure([string]$Command, [hashtable]$Arguments = @{}) {
    try {
        $null = Invoke-Port $Command $Arguments
        return ""
    }
    catch {
        return $_.Exception.Message
    }
}

function Wait-Captures {
    $deadline = (Get-Date).AddSeconds(30)
    while ((Invoke-Port ping).capturesPending -ne 0) {
        if ((Get-Date) -gt $deadline) {
            throw "a capture is still pending after 30 s"
        }
        Start-Sleep -Milliseconds 50
    }
}

function Start-App {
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
        $process = Start-Process -FilePath $Exe -ArgumentList @("`"$start`"") -PassThru -WorkingDirectory $repoRoot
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

# a BMP converted to a PNG, which ImageCompareCheck reads
function Convert-Picture([string]$From, [string]$To) {
    & $tool --convert $From $To | Out-Null
    if ($LASTEXITCODE -ne 0) {
        throw "FAIL: $From converted"
    }
}

$process = $null
try {
    $process = Start-App
    Wait-Frames 3

    # 1. the viewport is the window, in Explore: the Editor starts in Panel
    $null = Invoke-Port set_mode @{ mode = "Explore" }
    Wait-Frames 5
    $view = Get-PortProperty view
    Assert-That (($view.visible -eq $true) -and ($view.tab -eq "Scene") -and ($view.playing -eq $false)) "the Scene tab shows after launch"
    Assert-That (($view.x -eq 0) -and ($view.y -eq 0) -and ($view.width -eq 1280) -and ($view.height -eq 720)) "the viewport fills the 1280x720 window"

    # 2. the round trip: a Play for 120 frames leaves the document as it was
    $null = Invoke-Port save_scene_as @{ path = $a; overwrite = $true }
    $clock = [Diagnostics.Stopwatch]::StartNew()
    $null = Invoke-Port play
    $cold = $clock.ElapsedMilliseconds
    Assert-That ((Get-PortProperty view playing) -eq $true) "view.playing is true after play"
    Assert-That ((Get-PortProperty view tab) -eq "Game") "play shows the Game tab"
    Assert-That ((Invoke-Port list_objects | ConvertTo-Json -Depth 8 -Compress) -match '"game"') "list_objects holds game while it plays"
    Wait-Frames 120
    Assert-That ((Get-PortProperty game ticks) -gt 0) "game.ticks moved in 120 frames"
    $null = Invoke-Port stop
    Assert-That ((Get-PortProperty view playing) -eq $false) "view.playing is false after stop"
    Assert-That ((Get-PortProperty view tab) -eq "Scene") "stop shows the Scene tab"
    $objects = (Invoke-Port list_objects | ConvertTo-Json -Depth 8 -Compress)
    Assert-That (($objects -match '"editor"') -and ($objects -match '"gizmo"') -and ($objects -match '"sceneCamera"') -and ($objects -notmatch '"game"')) "list_objects holds editor, gizmo and sceneCamera, and no game"
    $null = Invoke-Port save_scene_as @{ path = $b; overwrite = $true }
    Assert-That (Test-SameBytes $a $b) "a Play of 120 frames and a stop leave the scene byte for byte; the first Play took $cold ms"

    # 3. while it plays the document refuses a change, and the camera is free
    Set-PortProperty editor selected $selected
    Assert-That ((Get-PortProperty editor selected) -eq $selected) "$selected selected"
    $position = @(Get-PortProperty selection position)
    $null = Invoke-Port play
    $refused = Get-Failure set_property @{ target = "selection"; path = "position"; value = @(9.0, 9.0, 9.0) }
    Assert-That ($refused -match "Play") "a write to selection during a Play is refused with a reason naming Play ($refused)"
    Assert-That ((@(Get-PortProperty selection position) -join ",") -eq ($position -join ",")) "selection.position stands after the refusal"
    Set-PortProperty editor grab @(10, 10)
    Assert-That ((Get-PortProperty editor status) -match "Play") "a grab during a Play says why it was not taken"
    Wait-Frames 2
    Assert-That ((Get-PortProperty scene dirty) -eq $false) "scene.dirty stays false"
    $camera = @(Get-PortProperty sceneCamera position)
    $moved = @(($camera[0] + 1.5), $camera[1], $camera[2])
    Set-PortProperty sceneCamera position $moved
    Assert-That ((@(Get-PortProperty sceneCamera position) -join ",") -eq ($moved -join ",")) "sceneCamera.position writes during a Play"
    $ticks = Get-PortProperty game ticks
    Wait-Frames 10
    Assert-That ((Get-PortProperty game ticks) -gt $ticks) "game.ticks moves"
    Set-PortProperty game paused $true
    Wait-Frames 2
    $ticks = Get-PortProperty game ticks
    Wait-Frames 10
    Assert-That ((Get-PortProperty game ticks) -eq $ticks) "game.paused stops game.ticks"
    Set-PortProperty game paused $false
    Set-PortProperty game timeScale 0.5
    Assert-That ((Get-PortProperty game timeScale) -eq 0.5) "game.timeScale reads back"
    Set-PortProperty game ticks 1
    Assert-That ((Get-PortProperty game ticks) -ne 1) "game.ticks is read-only"
    $null = Invoke-Port stop
    Set-PortProperty sceneCamera position $camera

    # 4. stop and play in any order
    $null = Invoke-Port stop
    foreach ($round in 1..3) {
        $null = Invoke-Port play
        Assert-That ((Get-PortProperty view playing) -eq $true) "view.playing is true in round $round"
        Assert-That ((Get-Failure play) -ne "") "a second play is refused"
        $null = Invoke-Port stop
        Assert-That ((Get-PortProperty view playing) -eq $false) "view.playing is false in round $round"
    }

    # 5. an open stops a Play; a dirty document plays and refuses the open
    $null = Invoke-Port play
    $null = Invoke-Port open_scene @{ path = $a }
    Assert-That ((Get-PortProperty view playing) -eq $false) "open_scene of a clean document during a Play stops it"
    Set-PortProperty editor selected $selected
    Set-PortProperty selection position @(7.0, 7.0, 7.0)
    Wait-Frames 2
    Assert-That ((Get-PortProperty scene dirty) -eq $true) "scene.dirty is true after a write"
    $null = Invoke-Port play
    $refused = Get-Failure open_scene @{ path = $a }
    Assert-That ($refused -match "discard") "open_scene of a dirty document is refused naming discard ($refused)"
    Assert-That ((Get-PortProperty view playing) -eq $true) "the refused open left the Play running"
    $null = Invoke-Port stop
    $null = Invoke-Port discard
    Wait-Frames 3
    Assert-That ((Get-PortProperty scene dirty) -eq $false) "discard left the scene clean"

    # 6. Play = Game: a Play held at its first frame draws what the Game draws
    $null = Invoke-Port save_scene_as @{ path = $t; overwrite = $true }
    $null = Invoke-Port play @{ paused = $true }
    Wait-Frames 3
    $view = Get-PortProperty view
    Assert-That (($view.width -eq 1280) -and ($view.height -eq 720)) "the viewport is the Game window's 1280x720"
    $playBmp = Join-Path $Out "play.bmp"
    $gameBmp = Join-Path $Out "game.bmp"
    Remove-Item $playBmp, $gameBmp -ErrorAction SilentlyContinue
    $failures = (Invoke-Port ping).captureFailures
    $frame = @((Invoke-Port capture_frame @{ path = $playBmp; target = "SceneView" }).frames)[0]
    $null = Invoke-Port wait_frame @{ frame = $frame }
    Wait-Captures
    Assert-That ((Invoke-Port ping).captureFailures -eq $failures) "the capture did not fail"
    $saved = $env:CROWY_COMMAND_PORT
    $savedDisplay = $env:CROWY_WINDOW_DISPLAY
    $env:CROWY_COMMAND_PORT = "0"
    $env:CROWY_WINDOW_DISPLAY = "1"
    try {
        & $game $t --capture-frame 1 $gameBmp --exit-after-frame 1 | Out-Null
    }
    finally {
        $env:CROWY_COMMAND_PORT = $saved
        $env:CROWY_WINDOW_DISPLAY = $savedDisplay
    }
    Assert-That ($LASTEXITCODE -eq 0) "the Game captured frame 1"
    Convert-Picture $playBmp (Join-Path $Out "play.png")
    Convert-Picture $gameBmp (Join-Path $Out "game.png")
    & $tool (Join-Path $Out "play.png") (Join-Path $Out "game.png") --tolerance 0 | Out-Null
    Assert-That ($LASTEXITCODE -eq 0) "a Play held at its first frame draws the Game's picture at tolerance 0"
    $null = Invoke-Port stop

    # 7. a hundred tab changes in a hundred frames of a held Play: two sessions
    # drawn, in alternation
    $camera = @(Get-PortProperty sceneCamera position)
    Set-PortProperty sceneCamera position @(($camera[0] + 3.0), ($camera[1] + 1.0), $camera[2])
    $null = Invoke-Port play @{ paused = $true }
    Wait-Frames 2
    $null = Invoke-Port hold
    $failures = (Invoke-Port ping).captureFailures
    $frame = [int](Invoke-Port ping).frame
    foreach ($i in 1..100) {
        $tab = if ($i % 2 -eq 1) { "Scene" } else { "Game" }
        $null = Invoke-Port set_tab @{ tab = $tab }
    }
    Remove-Item (Join-Path $Out "tab-*.bmp") -ErrorAction SilentlyContinue
    # the port queues 50 captures at most, so the run goes in two halves
    foreach ($half in 0, 1) {
        $first = $frame + 1 + $half * 50
        $null = Invoke-Port capture_frame @{ path = (Join-Path $Out "tab-{frame}.bmp"); target = "SceneView"; from = $first; to = $first + 49 }
        $null = Invoke-Port run @{ until = $first + 49 }
        $null = Invoke-Port wait_frame @{ frame = $first + 49 }
        Wait-Captures
    }
    $null = Invoke-Port run
    Assert-That ((Invoke-Port ping).captureFailures -eq $failures) "no capture failed"
    $hashes = foreach ($i in 1..100) { (Get-FileHash (Join-Path $Out "tab-$($frame + $i).bmp")).Hash }
    Assert-That (@($hashes | Select-Object -Unique).Count -eq 2) "the hundred pictures are exactly two"
    $alternates = $true
    foreach ($i in 0..97) {
        if (($hashes[$i] -eq $hashes[$i + 1]) -or ($hashes[$i] -ne $hashes[$i + 2])) {
            $alternates = $false
        }
    }
    Assert-That ($alternates -and ($hashes[98] -ne $hashes[99])) "the two pictures alternate"
    Remove-Item (Join-Path $Out "tab-*.bmp")
    Assert-That ((Get-PortProperty view tab) -eq "Game") "the 100th set_tab left the Game tab"
    Assert-That ((Get-PortProperty view playing) -eq $true) "the Play ran through the tab changes"
    $null = Invoke-Port stop

    # 8. the second Play, warm
    $clock.Restart()
    $null = Invoke-Port play
    $warm = $clock.ElapsedMilliseconds
    Wait-Frames 3
    Write-Host "play took $cold ms the first time and $warm ms the next"

    # 9. a quit with the Play running
    Assert-That ((Get-PortProperty view playing) -eq $true) "the Play runs when quit is asked"

    $null = Invoke-Port quit
    Assert-That ($process.WaitForExit(30000)) "the Editor quit by itself with a Play running"
    Assert-That ($process.ExitCode -eq 0) "the Editor exited 0"
    $process = $null
}
finally {
    if ($null -ne $process -and -not $process.HasExited) {
        $process.Kill()
    }
}

Write-Host "the play ran: $Out"
