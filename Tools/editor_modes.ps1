# The Editor's three modes over the command port, with no hand on the mouse:
# a scripted run (--port-input, held) takes each mode with set_mode and then
# with the keys, and reads what read_input and the targets report. Every
# frame is a counted step. The Editor starts in Panel, where the image picks
# at the cursor, holds a handle, and turns and flies the camera only while
# the right button is held; Explore turns and flies the camera and picks at
# the crosshair; Peek picks at the cursor, holds a handle and lets Esc cancel
# it. Esc has one priority for the key and
# the escape verb, Alt peeks and lets go, Ctrl+S and Cmd+S (the key Gui) save,
# and a key held across a change does nothing in the next mode. The captures
# of the three modes stay in the out-dir to be looked at: the crosshair's name,
# the Peek card, the dock.
#
# usage: Tools/editor_modes.ps1 [-Out captures\editor-modes] [-Exe build\bin\Debug\Editor.exe] [-Port 27580] [-Scene Engine\Render\Sample\Playground\Playground.json] [-Target metal-2-sphere]
#
# `Target` names a mesh actor of the scene that no other actor hides from 4 m
# in front of it along +Z. Debug builds only (the port). Run from the
# repository root. The script throws on the first step that fails.
param(
    [string]$Out = "captures\editor-modes",
    [string]$Exe = "build\bin\Debug\Editor.exe",
    [int]$Port = 27580,
    [string]$Scene = "Engine\Render\Sample\Playground\Playground.json",
    [string]$Target = "metal-2-sphere"
)

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "port.ps1")
Set-PortNumber $Port

$repoRoot = Split-Path -Parent $PSScriptRoot
$Exe = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Exe)
# radians per mouse point; meters a second; a step is a tick of 1/60 s
$look = 0.003
$speed = 15
$null = New-Item -ItemType Directory -Force -Path $Out
$Out = (Resolve-Path $Out).Path

# the camera 4 m before the actor, level, looking along +Z
$actor = (Get-Content -Raw $Scene | ConvertFrom-Json).actors | Where-Object { $_.name -eq $Target } | Select-Object -First 1
$aimPosition = @([double]$actor.transform.position[0], [double]$actor.transform.position[1], ([double]$actor.transform.position[2] - 4.0))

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

# the frames a change of mode needs to reach the input gate (the UI's wish is
# read two frames after it is made)
function Step-Settle {
    Step-Frames 4
}

function Push-Input([object[]]$Events) {
    $null = Invoke-Port push_input @{ events = $Events }
}

# a press or a release, in a frame of its own
function Set-Key([string]$Name, [bool]$Down) {
    Push-Input @(@{ key = $Name; down = $Down })
    Step-Frames 1
}

function Tap-Key([string]$Name) {
    Set-Key $Name $true
    Set-Key $Name $false
}

function Set-Button([string]$Name, [bool]$Down) {
    Push-Input @(@{ button = $Name; down = $Down })
    Step-Frames 1
}

# the cursor there, window coordinates
function Move-To($Point) {
    Push-Input @(@{ moveTo = @([double]$Point[0], [double]$Point[1]) })
    Step-Frames 2
}

function Click-At($Point) {
    Move-To $Point
    Set-Button LButton $true
    Set-Button LButton $false
    Step-Frames 2
}

function Test-Mode([string]$Mode) {
    return (Get-PortProperty view mode) -eq $Mode
}

function Set-Mode([string]$Mode) {
    $null = Invoke-Port set_mode @{ mode = $Mode }
    Step-Settle
}

function Assert-Input([bool]$Relative, [bool]$UiMouse, [bool]$UiKeyboard, [string]$What) {
    $status = Invoke-Port read_input
    Assert-That (($status.relativeMouse -eq $Relative) -and ($status.ui.mouse -eq $UiMouse) -and ($status.ui.keyboard -eq $UiKeyboard)) $What
}

# the camera on the actor, level, and nothing selected
function Set-Aim {
    Set-PortProperty sceneCamera position $aimPosition
    Set-PortProperty sceneCamera yaw 0
    Set-PortProperty sceneCamera pitch 0
    Set-PortProperty editor selected ""
    Step-Frames 2
}

function Get-ImageCenter {
    $view = Get-PortProperty view
    return @(($view.x + $view.width / 2), ($view.y + $view.height / 2))
}

# the point of the image in window coordinates, from the viewport's rect
function Get-WindowPoint($Point) {
    $view = Get-PortProperty view
    return @(($view.x + $Point[0]), ($view.y + $Point[1]))
}

function Get-Distance($From, $To) {
    $sum = 0.0
    for ($i = 0; $i -lt 3; $i++) {
        $sum += [math]::Pow([double]$To[$i] - [double]$From[$i], 2)
    }
    return [math]::Sqrt($sum)
}

# the meters the camera flew with W held that long
function Get-Flown([int]$Frames) {
    $before = Get-PortProperty sceneCamera position
    Set-Key W $true
    Step-Frames $Frames
    Set-Key W $false
    return Get-Distance $before (Get-PortProperty sceneCamera position)
}

function Get-Selected {
    return Get-PortProperty editor selected
}

# the window as it is, with the UI over it
function Save-Window([string]$Name) {
    $path = Join-Path $Out "$Name.bmp"
    Remove-Item -Force -ErrorAction SilentlyContinue $path
    Save-PortFrame $path
    Assert-That (Test-Path $path) "$Name.bmp is in $Out"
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
    Step-Settle

    # 1. Panel, the default: the UI has the mouse and the keys; Explore after
    # it holds the mouse for the camera and leaves the UI neither
    Assert-That (Test-Mode Panel) "the Editor starts in Panel"
    $view = Get-PortProperty view
    Assert-That ($view.x -gt 0 -and $view.width -lt 1280) "the first mode shows the dock"
    $status = Invoke-Port read_input
    Assert-That ((-not $status.relativeMouse) -and $status.ui.keyboard) "Panel at the start lets the cursor go and gives the UI the keys"

    Set-Mode Explore
    Assert-That (Test-Mode Explore) "set_mode Explore answered with Explore"
    Assert-Input $true $false $false "Explore holds the mouse and leaves the UI neither mouse nor keys"
    $view = Get-PortProperty view
    Assert-That ($view.visible -and $view.x -eq 0 -and $view.y -eq 0 -and $view.width -eq 1280 -and $view.height -eq 720) "Explore shows no panels: the viewport is the window"

    $yaw = Get-PortProperty sceneCamera yaw
    Push-Input @(@{ move = @(100, 0) })
    Step-Frames 1
    Assert-That ([math]::Abs((Get-PortProperty sceneCamera yaw) - $yaw - 100 * $look) -le 1e-4) "a motion of 100 points turns the camera 0.3 rad with no button"

    Assert-That ([math]::Abs((Get-Flown 12) - 12 / 60 * $speed) -le 0.3) "W for 12 frames flies the camera 3 m"

    Set-Aim
    Set-Button LButton $true
    Set-Button LButton $false
    Assert-That ((Get-Selected) -eq $Target) "a click in Explore selects $Target under the crosshair"
    Step-Frames 8
    Save-Window explore

    # 2. Esc: Explore keeps the selection and opens Panel, where Esc clears it
    # and then leaves
    Tap-Key Escape
    Step-Settle
    Assert-That (Test-Mode Panel) "Esc in Explore enters Panel"
    Assert-That ((Get-Selected) -eq $Target) "Esc in Explore keeps the selection"
    Assert-Input $false $true $true "Panel gives the UI the mouse and the keys and lets the cursor go"
    $view = Get-PortProperty view
    Assert-That ($view.width -lt 1280 -and ($view.x + $view.width) -le 1280) "Panel shows the dock"
    Save-Window panel
    Tap-Key Escape
    Assert-That ((Get-Selected) -eq "") "Esc in Panel with a selection clears it"
    Assert-That (Test-Mode Panel) "Esc in Panel with a selection stays in Panel"
    Tap-Key Escape
    Step-Settle
    Assert-That (Test-Mode Explore) "Esc in Panel with nothing selected returns to Explore"
    Assert-Input $true $false $false "Esc in Panel returns the mouse to the camera"

    # 3. the same through the verb
    Set-PortProperty editor selected $Target
    $answer = Invoke-Port escape
    Assert-That ($answer.action -eq "EnterPanel" -and $answer.mode -eq "Panel") "escape in Explore enters Panel"
    Assert-That ((Get-Selected) -eq $Target) "the escape verb kept the selection"
    $answer = Invoke-Port escape
    Assert-That ($answer.action -eq "ClearSelection" -and $answer.mode -eq "Panel") "escape in Panel clears the selection"
    Assert-That ((Get-Selected) -eq "") "the escape verb cleared the selection"
    $answer = Invoke-Port escape
    Assert-That ($answer.action -eq "LeavePanel" -and $answer.mode -eq "Explore") "escape leaves Panel"
    Step-Settle

    # 4. Panel: the image takes the mouse like a Scene View
    Set-Aim
    Set-Mode Panel
    Assert-Input $false $true $true "Panel gives the UI the mouse and the keys"

    # a click on the image picks at the cursor
    Click-At (Get-ImageCenter)
    Assert-That ((Get-Selected) -eq $Target) "a click on the image in Panel selects what is under the cursor"
    Assert-That (-not (Invoke-Port read_input).ui.mouse) "the UI lets the mouse go over the image"
    Save-Window panel-picked

    # a click on a panel picks nothing and leaves the selection
    Set-PortProperty editor selected ""
    Step-Frames 2
    Click-At @(600, 680)
    Assert-That ((Get-Selected) -eq "") "a click over the console panel is the UI's"

    # the gizmo is on the image and a handle drags the actor
    Set-PortProperty editor selected $Target
    Step-Frames 2
    $start = Get-PortProperty selection position
    $aim = Get-PortProperty gizmo moveX
    Move-To (Get-WindowPoint $aim.grab)
    Set-Button LButton $true
    Assert-That ((Get-PortProperty editor handle) -eq "MoveX") "a press on the gizmo's arrow in Panel holds MoveX"
    Move-To (Get-WindowPoint $aim.reach)
    Assert-That ((Get-Distance $start (Get-PortProperty selection position)) -gt 0.0001) "the drag in Panel moved the actor"
    # the drag goes on after the cursor leaves the image, and the button's release lets go
    Move-To @(600, 680)
    Assert-That ((Get-PortProperty editor handle) -eq "MoveX") "the handle is held while the cursor is off the image"
    Set-Button LButton $false
    Assert-That ((Get-PortProperty editor handle) -eq "None") "the button's release lets go of the handle"
    Assert-That ((Get-Selected) -eq $Target) "a drag in Panel keeps the selection"

    # Esc cancels a held handle in Panel and the mode stays
    Set-PortProperty selection position $start
    Step-Frames 2
    Move-To (Get-WindowPoint $aim.grab)
    Set-Button LButton $true
    Move-To (Get-WindowPoint $aim.reach)
    Assert-That ((Get-Distance $start (Get-PortProperty selection position)) -gt 0.0001) "the second drag moved the actor"
    Tap-Key Escape
    Assert-That ((Get-PortProperty editor handle) -eq "None") "Esc cancels the handle held in Panel"
    Assert-That ((Get-Distance $start (Get-PortProperty selection position)) -le 0.0001) "the cancel put the actor back"
    Assert-That (Test-Mode Panel) "Esc holding a handle stays in Panel"
    Set-Button LButton $false

    # keys without the right button are the UI's
    Set-Aim
    Move-To (Get-ImageCenter)
    Assert-That ((Get-Flown 12) -le 0.001) "W over the image in Panel without the right button flies nowhere"
    $yaw = Get-PortProperty sceneCamera yaw
    Push-Input @(@{ move = @(100, 0) })
    Step-Frames 1
    Assert-That ([math]::Abs((Get-PortProperty sceneCamera yaw) - $yaw) -le 1e-6) "a motion over the image in Panel turns nothing without the right button"

    # the right button held turns and flies, and the press that starts it picks nothing
    Set-Button RButton $true
    Step-Frames 2
    Assert-That ((Invoke-Port read_input).relativeMouse) "an RMB look holds the mouse"
    Assert-That ((Get-Selected) -eq "") "the press that starts a look picks nothing"
    $yaw = Get-PortProperty sceneCamera yaw
    Push-Input @(@{ move = @(100, 0) })
    Step-Frames 1
    Assert-That ([math]::Abs((Get-PortProperty sceneCamera yaw) - $yaw - 100 * $look) -le 1e-4) "a motion with the right button held in Panel turns the camera 0.3 rad"
    Assert-That ([math]::Abs((Get-Flown 12) - 12 / 60 * $speed) -le 0.3) "W with the right button held in Panel flies the camera 3 m"
    Set-Button RButton $false
    Step-Settle
    $status = Invoke-Port read_input
    Assert-That ((-not $status.relativeMouse) -and $status.ui.keyboard) "the right button's release gives the mouse and keys back"
    $yaw = Get-PortProperty sceneCamera yaw
    Push-Input @(@{ move = @(100, 0) })
    Step-Frames 1
    Assert-That ([math]::Abs((Get-PortProperty sceneCamera yaw) - $yaw) -le 1e-6) "after the release a motion turns nothing"
    Assert-That ((Get-Flown 12) -le 0.001) "after the release W flies nowhere"

    # Alt in a look does not peek, and Esc has its one priority during it
    Set-Aim
    Move-To (Get-ImageCenter)
    Set-Button RButton $true
    Set-Key Alt $true
    Step-Settle
    Assert-That (Test-Mode Panel) "Alt during a look in Panel does not peek"
    Set-Key Alt $false
    Tap-Key Escape
    Step-Settle
    Assert-That (Test-Mode Explore) "Esc during a look in Panel with nothing selected leaves Panel"
    Assert-That ((Invoke-Port read_input).relativeMouse) "the look goes on in Explore"
    Set-Button RButton $false
    Set-Mode Panel

    # a right press that starts off the image is not a look
    Move-To @(600, 680)
    Set-Button RButton $true
    $yaw = Get-PortProperty sceneCamera yaw
    Push-Input @(@{ move = @(100, 0) })
    Step-Frames 1
    Assert-That ([math]::Abs((Get-PortProperty sceneCamera yaw) - $yaw) -le 1e-6) "a right press on a panel is not a look"
    Move-To (Get-ImageCenter)
    Step-Settle
    Assert-That (-not (Invoke-Port read_input).relativeMouse) "a right press dragged onto the image holds no mouse"
    $yaw = Get-PortProperty sceneCamera yaw
    Push-Input @(@{ move = @(100, 0) })
    Step-Frames 1
    Assert-That ([math]::Abs((Get-PortProperty sceneCamera yaw) - $yaw) -le 1e-6) "a right press on a panel dragged onto the image is not a look"
    Set-Button RButton $false

    # the Game tab runs no handlers
    Set-Aim
    $null = Invoke-Port set_tab @{ tab = "Game" }
    Step-Settle
    Click-At (Get-ImageCenter)
    Assert-That ((Get-Selected) -eq "") "a click on the Game tab picks nothing"
    $null = Invoke-Port set_tab @{ tab = "Scene" }
    Step-Settle
    Set-Mode Explore

    # 5. Peek: the cursor, a click at a known point, the card, the gizmo
    Set-Aim
    Set-Mode Peek
    Assert-Input $false $false $false "Peek shows the cursor and leaves the UI neither mouse nor keys"
    $yaw = Get-PortProperty sceneCamera yaw
    Push-Input @(@{ move = @(100, 0) })
    Step-Frames 1
    Assert-That ([math]::Abs((Get-PortProperty sceneCamera yaw) - $yaw) -le 1e-6) "a motion in Peek leaves the camera still"
    Assert-That ((Get-Flown 12) -le 0.001) "W in Peek flies nowhere"
    Click-At (Get-ImageCenter)
    Assert-That ((Get-Selected) -eq $Target) "a click in Peek selects $Target at the cursor"
    Save-Window peek

    # a handle held in Peek is cancelled by Esc and the mode stays
    $start = Get-PortProperty selection position
    $aim = Get-PortProperty gizmo moveX
    Move-To (Get-WindowPoint $aim.grab)
    Set-Button LButton $true
    Assert-That ((Get-PortProperty editor handle) -eq "MoveX") "a press on the gizmo's arrow in Peek holds MoveX"
    Move-To (Get-WindowPoint $aim.reach)
    Assert-That ((Get-Distance $start (Get-PortProperty selection position)) -gt 0.0001) "the drag moved the actor"
    Tap-Key Escape
    Assert-That ((Get-PortProperty editor handle) -eq "None") "Esc cancels the held handle"
    Assert-That ((Get-Distance $start (Get-PortProperty selection position)) -le 0.0001) "the cancel put the actor back"
    Assert-That (Test-Mode Peek) "Esc holding a handle stays in Peek"
    Set-Button LButton $false

    # a drag in Peek ends as a release when the mode changes
    Move-To (Get-WindowPoint $aim.grab)
    Set-Button LButton $true
    Move-To (Get-WindowPoint $aim.reach)
    $moved = Get-PortProperty selection position
    Set-Mode Explore
    Assert-That ((Get-PortProperty editor handle) -eq "None") "a change of mode lets go of the held handle"
    Assert-That ((Get-Distance $moved (Get-PortProperty selection position)) -le 0.0001) "a change of mode releases the drag where it stands, not back"
    Set-Button LButton $false

    # 6. Alt: a press peeks, a release returns
    Set-Aim
    Set-Key Alt $true
    Step-Settle
    Assert-That (Test-Mode Peek) "Alt pressed enters Peek"
    Assert-Input $false $false $false "Peek by Alt shows the cursor"
    Set-Key Alt $false
    Step-Settle
    Assert-That (Test-Mode Explore) "Alt let go returns to Explore"
    Assert-Input $true $false $false "Alt let go takes the mouse back"

    # a Peek set by the verb holds, and a real Alt let go ends it
    Set-Mode Peek
    Step-Frames 10
    Assert-That (Test-Mode Peek) "a Peek set by the verb holds"
    Set-Key Alt $true
    Set-Key Alt $false
    Step-Frames 2
    Assert-That (Test-Mode Explore) "an Alt let go ends a Peek set by the verb"

    # an Alt already down when the verb sets Peek, or pressed before it sets
    # Peek again, is the Alt that ends it
    Set-Mode Panel
    Set-Key Alt $true
    Set-Mode Peek
    Set-Key Alt $false
    Step-Settle
    Assert-That (Test-Mode Explore) "an Alt down before set_mode Peek ends it when let go"
    Set-Key Alt $true
    Step-Settle
    Assert-That (Test-Mode Peek) "Alt pressed enters Peek"
    Set-Mode Peek
    Set-Key Alt $false
    Step-Settle
    Assert-That (Test-Mode Explore) "set_mode Peek during an Alt Peek leaves the Alt in charge"

    # no motion before the OS holds the mouse turns the camera
    Set-Aim
    Set-Mode Peek
    $null = Invoke-Port set_mode @{ mode = "Explore" }
    $yaw = Get-PortProperty sceneCamera yaw
    Push-Input @(@{ move = @(100, 0) })
    Step-Frames 1
    Assert-That ([math]::Abs((Get-PortProperty sceneCamera yaw) - $yaw) -le 1e-6) "the motion of the frame that takes Explore turns nothing"
    Step-Settle
    Push-Input @(@{ move = @(100, 0) })
    Step-Frames 1
    Assert-That ([math]::Abs((Get-PortProperty sceneCamera yaw) - $yaw - 100 * $look) -le 1e-4) "a motion once the mouse is held turns the camera"

    # 7. a key held across a change does nothing until it is let go
    Set-Aim
    Set-Key W $true
    Step-Frames 6
    Set-Key Alt $true
    Step-Settle
    Set-Key Alt $false
    Step-Settle
    $before = Get-PortProperty sceneCamera position
    Step-Frames 12
    Assert-That ((Get-Distance $before (Get-PortProperty sceneCamera position)) -le 0.001) "W held through Peek does not fly in Explore"
    Set-Key W $false
    Assert-That ((Get-Flown 12) -gt 1.0) "W pressed again flies"

    Set-Aim
    Set-Key W $true
    Tap-Key Escape
    Step-Settle
    Assert-That (Test-Mode Panel) "Esc enters Panel with W held"
    Tap-Key Escape
    Step-Settle
    $before = Get-PortProperty sceneCamera position
    Step-Frames 12
    Assert-That ((Get-Distance $before (Get-PortProperty sceneCamera position)) -le 0.001) "W held through Panel does not fly back in Explore"
    Set-Key W $false
    Step-Frames 2

    # 8. Ctrl+S and Cmd+S save and the S flies nowhere
    $saved = Join-Path $Out "modes-saved.json"
    $null = Invoke-Port save_scene_as @{ path = $saved; overwrite = $true }
    $edit = 7.0
    foreach ($modifier in "Ctrl", "Gui") {
        Set-Aim
        Set-PortProperty editor selected $Target
        Set-PortProperty selection position @($edit, $edit, $edit)
        Step-Frames 2
        Assert-That ((Get-PortProperty scene dirty) -eq $true) "an edit makes the scene dirty before $modifier+S"
        $before = Get-PortProperty sceneCamera position
        Set-Key $modifier $true
        Set-Key S $true
        Step-Frames 12
        Set-Key S $false
        Set-Key $modifier $false
        Step-Frames 2
        Assert-That ((Get-PortProperty scene dirty) -eq $false) "$modifier+S saves the scene"
        Assert-That ((Get-Distance $before (Get-PortProperty sceneCamera position)) -le 0.001) "$modifier+S in Explore flies the camera nowhere"
        $edit = 8.0
    }
    Set-PortProperty editor selected ""

    $null = Invoke-Port run
    $null = Invoke-Port discard
    $null = Invoke-Port quit
    $null = $process.WaitForExit(30000)
    Assert-That $process.HasExited "Editor quit by itself"
}
finally {
    if ($null -ne $process -and -not $process.HasExited) {
        $process.Kill()
    }
}

Write-Host "the modes ran: $Out"
