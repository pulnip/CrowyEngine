# The Editor's document over the command port: open, save, save as, the dirty
# refusal and discard, a failed open and a failed save leaving everything as
# it was, a swap of the session right after the frame a capture was submitted in, the
# console and a quit that is refused while the document is dirty.
# Works on copies under the out-dir, never on repository files; the script
# throws on the first step that fails.
#
# The loop runs (no --hold): the verbs that change the session answer when a
# frame has run them.
#
# usage: Tools/editor_document.ps1 [-Out captures\editor-document] [-Exe build\bin\Debug\Editor.exe] [-Port 27550]
#
# Debug builds only (the port). Run from the repository root.
param(
    [string]$Out = "captures\editor-document",
    [string]$Exe = "build\bin\Debug\Editor.exe",
    [int]$Port = 27550
)

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "port.ps1")
Set-PortNumber $Port

$repoRoot = Split-Path -Parent $PSScriptRoot
$Exe = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Exe)
$sceneFile = "Engine\Render\Sample\Playground\Playground.json"
$backlot = "Content\Backlot\Backlot.json"
$sphere = "dielectric-2-sphere"
$null = New-Item -ItemType Directory -Force -Path $Out
$Out = (Resolve-Path $Out).Path
$a = Join-Path $Out "a.json"
$b = Join-Path $Out "b.json"
Copy-Item (Join-Path $repoRoot $sceneFile) $a -Force
Copy-Item $a (Join-Path $Out "a.before.json") -Force

function Assert-That([bool]$Condition, [string]$What) {
    if (-not $Condition) {
        throw "FAIL: $What"
    }
    Write-Host "ok: $What"
}

function Test-SameBytes([string]$First, [string]$Second) {
    $left = [IO.File]::ReadAllBytes($First)
    $right = [IO.File]::ReadAllBytes($Second)
    if ($left.Length -ne $right.Length) {
        return $false
    }
    for ($i = 0; $i -lt $left.Length; ++$i) {
        if ($left[$i] -ne $right[$i]) {
            return $false
        }
    }
    return $true
}

function Test-NearAll($Read, $Want, [double]$Tolerance = 1e-3) {
    for ($i = 0; $i -lt $Want.Count; ++$i) {
        if ([math]::Abs([double]$Read[$i] - [double]$Want[$i]) -gt $Tolerance) {
            return $false
        }
    }
    return $true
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
            throw "the capture is still pending after 30 s"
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
        $process = Start-Process -FilePath $Exe -ArgumentList @("`"$a`"") -PassThru -WorkingDirectory $repoRoot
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
    Wait-Frames 3

    # 1. the scene it was launched on
    Assert-That ((Get-PortProperty scene path) -eq $a) "scene reports $a (got $(Get-PortProperty scene path))"
    Assert-That ((Get-PortProperty scene dirty) -eq $false) "scene is clean after launch"

    # 2. nothing changed, so a save writes the same bytes
    $null = Invoke-Port save_scene
    Assert-That (Test-SameBytes $a (Join-Path $Out "a.before.json")) "save_scene of an unchanged scene leaves the file as it was"

    # 3. open Backlot: the start cut, and the editor's targets back
    $null = Invoke-Port open_scene @{ path = $backlot }
    Assert-That ((Get-PortProperty scene path) -eq $backlot) "scene.path is $backlot"
    $actors = (Get-Content (Join-Path $repoRoot $backlot) -Raw | ConvertFrom-Json).actors
    $cameras = @($actors | Where-Object { @($_.components | Where-Object { $_.type -eq "CameraComponent" }).Count -gt 0 })
    $start = @(($cameras | Sort-Object { [int]$_.id } | Select-Object -First 1).transform.position)
    Wait-Frames 3
    $shown = @(Get-PortProperty sceneCamera position)
    Assert-That (Test-NearAll $shown $start) "sceneCamera holds the start cut ($($start -join ', '))"
    $objects = (Invoke-Port list_objects | ConvertTo-Json -Depth 8 -Compress)
    Assert-That (($objects -match '"editor"') -and ($objects -match '"gizmo"') -and ($objects -match '"sceneCamera"')) "list_objects holds editor, gizmo and sceneCamera"

    # 4. save as: the opened file's bytes, and the path moved
    $null = Invoke-Port save_scene_as @{ path = $b; overwrite = $true }
    Assert-That (Test-SameBytes $b (Join-Path $repoRoot $backlot)) "save_scene_as writes Backlot's bytes"
    Assert-That ((Get-PortProperty scene path) -eq $b) "scene.path moved to $b"

    # 5. an edit makes it dirty; open is refused, discard brings the value back
    $null = Invoke-Port open_scene @{ path = $a }
    Wait-Frames 3
    Set-PortProperty editor selected $sphere
    Assert-That ((Get-PortProperty editor selected) -eq $sphere) "$sphere selected"
    $savedAt = @(Get-PortProperty selection position)
    Set-PortProperty selection position @(7.0, 7.0, 7.0)
    Wait-Frames 2
    Assert-That ((Get-PortProperty scene dirty) -eq $true) "a write through selection makes scene.dirty true within two frames"
    $pathBefore = Get-PortProperty scene path
    $refused = Get-Failure open_scene @{ path = $sceneFile }
    Assert-That (($refused -match "save_scene") -and ($refused -match "discard")) "open_scene of a dirty scene is refused with a reason naming save_scene and discard ($refused)"
    Assert-That ((Get-PortProperty scene path) -eq $pathBefore) "scene.path stands after the refusal"
    Assert-That ((Get-PortProperty scene dirty) -eq $true) "the refusal left the scene dirty"
    $null = Invoke-Port discard
    Wait-Frames 3
    Assert-That ((Get-PortProperty scene dirty) -eq $false) "discard leaves scene.dirty false"
    Set-PortProperty editor selected $sphere
    Assert-That (Test-NearAll @(Get-PortProperty selection position) $savedAt 1e-6) "discard brought $sphere back to $($savedAt -join ', ')"
    $null = Invoke-Port open_scene @{ path = $backlot }
    Assert-That ((Get-PortProperty scene path) -eq $backlot) "open_scene works once discarded"

    # 6. a missing file: refused, the old document stands, the console says so
    $pathBefore = Get-PortProperty scene path
    $errors = Get-PortProperty console error
    $missing = Get-Failure open_scene @{ path = (Join-Path $Out "missing.json") }
    Assert-That ($missing -ne "") "open_scene of a missing file fails ($missing)"
    Assert-That ((Get-PortProperty scene path) -eq $pathBefore) "scene.path stands after a failed open"
    Assert-That ((Get-PortProperty console error) -gt $errors) "the console's error count grew"

    # 7. a save into a missing directory: refused, nothing moved
    $null = Invoke-Port save_scene_as @{ path = $b; overwrite = $true }
    Copy-Item $b (Join-Path $Out "b.before.json") -Force
    $pathBefore = Get-PortProperty scene path
    $dirtyBefore = Get-PortProperty scene dirty
    $lost = Get-Failure save_scene_as @{ path = (Join-Path $Out "nowhere\c.json") }
    Assert-That ($lost -ne "") "save_scene_as into a missing directory fails ($lost)"
    Assert-That ((Get-PortProperty scene path) -eq $pathBefore) "scene.path stands after a failed save"
    Assert-That ((Get-PortProperty scene dirty) -eq $dirtyBefore) "scene.dirty stands after a failed save"
    Assert-That (Test-SameBytes $b (Join-Path $Out "b.before.json")) "the previous file's bytes stand after a failed save"

    # 7b. a save over another existing file: refused unless overwrite, then written
    $existing = Join-Path $Out "existing.json"
    [IO.File]::WriteAllText($existing, "not a scene")
    Copy-Item $existing (Join-Path $Out "existing.before.json") -Force
    $pathBefore = Get-PortProperty scene path
    $dirtyBefore = Get-PortProperty scene dirty
    $kept = Get-Failure save_scene_as @{ path = $existing }
    Assert-That ($kept -match "overwrite") "save_scene_as over an existing file is refused with a reason naming overwrite ($kept)"
    Assert-That (Test-SameBytes $existing (Join-Path $Out "existing.before.json")) "the existing file's bytes stand after the refusal"
    Assert-That ((Get-PortProperty scene path) -eq $pathBefore) "scene.path stands after the refused save"
    Assert-That ((Get-PortProperty scene dirty) -eq $dirtyBefore) "scene.dirty stands after the refused save"
    $null = Invoke-Port save_scene_as @{ path = $existing; overwrite = $true }
    Assert-That (Test-SameBytes $existing (Join-Path $repoRoot $backlot)) "save_scene_as with overwrite wrote Backlot's bytes"
    Assert-That ((Get-PortProperty scene path) -eq $existing) "scene.path moved to the overwritten file"
    $null = Invoke-Port save_scene
    $null = Invoke-Port open_scene @{ path = $backlot }

    # 8. a swap right after the frame a capture was submitted in: the old
    # session dies while that capture may still be on the GPU
    $null = Invoke-Port hold
    $failures = (Invoke-Port ping).captureFailures
    $frame = [int](Invoke-Port ping).frame
    $snap = Join-Path $Out "swap.bmp"
    Remove-Item $snap -ErrorAction SilentlyContinue
    $null = Invoke-Port capture_frame @{ path = $snap; frame = $frame + 1 }
    $null = Invoke-Port step
    $null = Invoke-Port wait_frame @{ frame = $frame + 1 }
    $uri = "http://127.0.0.1:$Port/rpc"
    $body = @{ cmd = "open_scene"; args = @{ path = $sceneFile } } | ConvertTo-Json -Depth 4 -Compress
    $job = Start-Job -ScriptBlock {
        param($uri, $body)
        Invoke-RestMethod -Method Post -Uri $uri -Body $body -ContentType "application/json"
    } -ArgumentList $uri, $body
    Start-Sleep -Seconds 1
    $null = Invoke-Port step
    $opened = Receive-Job -Job $job -Wait
    Remove-Job $job
    Assert-That ($opened.ok -eq $true) "the open_scene after the capture's frame answered"
    Wait-Captures
    Assert-That ((Test-Path $snap) -and ((Get-Item $snap).Length -gt 0)) "the capture was written"
    Assert-That ((Invoke-Port ping).captureFailures -eq $failures) "captureFailures stand"
    $null = Invoke-Port run
    Wait-Frames 3
    Assert-That ((Invoke-Port list_objects | ConvertTo-Json -Depth 8 -Compress) -match '"editor"') "editor is back on list_objects"
    Assert-That ((Get-PortProperty scene path) -eq $sceneFile) "scene.path is $sceneFile after the swap"

    # 9. the console's clear
    Set-PortProperty console clear $true
    Assert-That ((Get-PortProperty console lines) -eq 0) "clear empties the console"
    Assert-That ((Get-PortProperty console error) -eq 0) "clear zeroes the error count"
    Assert-That ((Get-PortProperty console clear) -eq $false) "clear reads back false"
    Assert-That ((Get-PortProperty console filter) -eq 'Trace') "console.filter starts at Trace"
    Set-PortProperty console filter 'Warn'
    Assert-That ((Get-PortProperty console filter) -eq 'Warn') "console.filter reads back Warn"
    Set-PortProperty console filter 'Trace'
    Assert-That ((Get-PortProperty console filter) -eq 'Trace') "console.filter reads back Trace"

    # 10. quit is refused while dirty, and works once discarded
    Set-PortProperty editor selected $sphere
    Set-PortProperty selection position @(8.0, 8.0, 8.0)
    Wait-Frames 2
    Assert-That ((Get-PortProperty scene dirty) -eq $true) "scene is dirty before the quit"
    $stays = Get-Failure quit
    Assert-That ($stays -ne "") "quit while dirty is refused ($stays)"
    Start-Sleep -Seconds 1
    Assert-That (-not $process.HasExited) "the Editor still runs after the refused quit"
    $null = Invoke-Port discard
    Wait-Frames 3
    $null = Invoke-Port quit
    Assert-That ($process.WaitForExit(30000)) "the Editor quit by itself"
    Assert-That ($process.ExitCode -eq 0) "the Editor exited 0 once the scene was clean"
    $process = $null
}
finally {
    if ($null -ne $process -and -not $process.HasExited) {
        $process.Kill()
    }
}

Write-Host "the document ran: $Out"
