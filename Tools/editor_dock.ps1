# The Editor's dock over the command port, blind: a scripted run (--port-input,
# held) opens Backlot and takes Panel mode, which shows the dock, and checks
# where the viewport sits in the window, then takes Explore, which hides it,
# and checks that the viewport is the whole window. The Editor starts in
# Panel, so the run begins by taking Explore. The captures of the window and of
# SceneView stay in the out-dir to be looked at; the Inspector's selection is
# only seen there.
#
# usage: Tools/editor_dock.ps1 [-Out captures\editor-dock] [-Exe build\bin\Debug\Editor.exe] [-Port 27570] [-Scene Content\Backlot\Backlot.json]
#
# Debug builds only (the port). Run from the repository root. The script throws
# on the first step that fails.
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
        $process = Start-Process -FilePath $Exe -ArgumentList @("`"$Scene`"", "--port-input", "--hold") -PassThru -WorkingDirectory $repoRoot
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

$process = $null
try {
    $process = Start-App
    Step-Frames 3

    # 1. Explore hides the dock: the viewport is the window
    $null = Invoke-Port set_mode @{ mode = "Explore" }
    Step-Frames 5
    $view = Get-PortProperty view
    Assert-That (Test-FillsWindow $view) "before the dock the viewport fills the ${width}x$height window"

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
