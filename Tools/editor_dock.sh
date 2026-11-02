#!/bin/sh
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
# usage: Tools/editor_dock.sh [out-dir] [exe] [port] [scene]
#
# Debug builds only (the port). Run from the repository root; python3 reads the
# JSON, and ImageCompareCheck and Game are built next to the exe. The script
# exits 1 on the first step that fails.
set -u

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
. "$REPO_ROOT/Tools/port.sh"
cd "$REPO_ROOT" || exit 1

OUT="${1:-captures/editor-dock}"
EXE="${2:-build/bin/Debug/Editor}"
PORT="${3:-27570}"
SCENE_FILE="${4:-Content/Backlot/Backlot.json}"
WIDTH=1280
HEIGHT=720
GOLDEN="Engine/Scene/Spike/Golden/BacklotSceneSpike.metal.png"
TOOL="$(dirname "$EXE")/ImageCompareCheck"
GAME="$(dirname "$EXE")/Game"
for built in "$TOOL" "$GAME"; do
    if [ ! -x "$built" ]; then
        echo "the run needs $built; build it first" >&2
        exit 1
    fi
done
PLAYGROUND_FILE="Engine/Render/Sample/Playground/Playground.json"

mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
REFERENCE="$OUT/reference.png"

ok() {
    echo "ok: $1"
}

fail() {
    echo "FAIL: $1" >&2
    exit 1
}

# json_is <python expression over v> < json: whether it holds
json_is() {
    python3 -c 'import json, sys; v = json.load(sys.stdin); sys.exit(0 if eval(sys.argv[1]) else 1)' "$1"
}

# rpc_stepping <verb> <args>: a verb a held loop answers once a frame has run
# it, with frames stepped one at a time until it does
rpc_stepping() {
    port_rpc "$1" "$2" >/dev/null &
    STEPPING_PID=$!
    STEPPING_DEADLINE=$(($(millis) + 10000))
    while kill -0 "$STEPPING_PID" 2>/dev/null; do
        if [ "$(millis)" -ge "$STEPPING_DEADLINE" ]; then
            kill -KILL "$STEPPING_PID" 2>/dev/null
            return 1
        fi
        step_frames 1
    done
    wait "$STEPPING_PID"
}

# step_frames [count]: that many frames of the held loop
step_frames() {
    STEP_TO=$(($(port_frame) + ${1:-1}))
    port_rpc run "{\"frames\":${1:-1}}" >/dev/null || exit 1
    port_rpc wait_frame "{\"frame\":$STEP_TO}" >/dev/null || exit 1
}

# millis: the clock, in milliseconds
millis() {
    python3 -c 'import time; print(int(time.time() * 1000))'
}

# snap_view <path>: the SceneView target of the next frame, written
snap_view() {
    SNAP_FRAME=$(port_rpc capture_frame "{\"path\":$(port_quote "$1"),\"target\":\"SceneView\"}" | python3 -c 'import json, sys; print(json.load(sys.stdin)["frames"][0])') || return 1
    port_rpc run "{\"until\":$SNAP_FRAME}" >/dev/null || return 1
    port_rpc wait_frame "{\"frame\":$SNAP_FRAME}" >/dev/null || return 1
    WAITED=0
    while [ "$(port_rpc ping '{}' | port_field capturesPending)" != 0 ]; do
        WAITED=$((WAITED + 1))
        [ "$WAITED" -le 600 ] || return 1
        sleep 0.05
    done
}

# png <bmp>: a PNG beside it, for a reader that cannot open a BMP
png() {
    if command -v sips >/dev/null 2>&1; then
        sips -s format png "$1" --out "${1%.bmp}.png" >/dev/null 2>&1
    fi
}

app_stop() {
    port_rpc run '{}' >/dev/null 2>&1
    port_rpc quit '{}' >/dev/null 2>&1
    WAITED=0
    while kill -0 "$APP_PID" 2>/dev/null; do
        if [ "$WAITED" -ge 300 ]; then
            kill -KILL "$APP_PID" 2>/dev/null
            wait "$APP_PID" 2>/dev/null
            return 1
        fi
        WAITED=$((WAITED + 1))
        sleep 0.1
    done
    wait "$APP_PID" 2>/dev/null
}

app_kill() {
    kill -KILL "$APP_PID" 2>/dev/null
    wait "$APP_PID" 2>/dev/null
}

# app_start <scene>: the Editor held on that scene, up on the port
app_start() {
    port_use "$PORT"
    if port_rpc ping '{}' >/dev/null 2>&1; then
        echo "port $PORT already answers; close what holds it first" >&2
        exit 1
    fi
    (
        unset CROWY_DEBUG
        CROWY_WINDOW_DISPLAY=1 CROWY_COMMAND_PORT="$PORT" exec "$EXE" "$1" --port-input --hold
    ) >/dev/null 2>&1 &
    APP_PID=$!
    trap 'app_kill' EXIT
    port_wait 120 || exit 1
}

# compare <a.bmp> <b.png> <tolerance> <name>: the BMP against a PNG
compare() {
    "$TOOL" --convert "$1" "${1%.bmp}.png" >/dev/null || fail "$4: the capture converted"
    "$TOOL" "${1%.bmp}.png" "$2" --tolerance "$3" >"$OUT/compare.txt" 2>&1 ||
        fail "$4 differs from $2 at tolerance $3: $(cat "$OUT/compare.txt")"
    ok "$4 matches $2 at tolerance $3"
}

# backlot_pictures <name>: the Explore view of Backlot on the Scene tab and
# on the Game tab of a Play held at its first frame
backlot_pictures() {
    [ "$(port_get view mode)" = '"Explore"' ] || fail "$1: the mode is Explore"
    [ "$(port_get scene path)" != '""' ] || fail "$1: a scene is open"
    port_rpc set_tab '{"tab":"Scene"}' >/dev/null || fail "$1: set_tab Scene answered"
    step_frames 2
    [ "$(port_get view tab)" = '"Scene"' ] || fail "$1: the Scene tab is shown"
    VIEW=$(port_get view)
    printf '%s' "$VIEW" | json_is "v['visible'] and v['x'] == 0 and v['y'] == 0 and v['width'] == $WIDTH and v['height'] == $HEIGHT" ||
        fail "$1: the view reads the whole ${WIDTH}x$HEIGHT window (got $VIEW)"
    rm -f "$OUT/$1-scene.bmp" "$OUT/$1-game.bmp"
    snap_view "$OUT/$1-scene.bmp" || fail "$1: the Scene tab was captured"
    compare "$OUT/$1-scene.bmp" "$REFERENCE" 2 "$1: the Scene tab"
    port_rpc set_tab '{"tab":"Game"}' >/dev/null || fail "$1: set_tab Game answered"
    rpc_stepping play '{"paused":true}' || fail "$1: play answered"
    step_frames 2
    [ "$(port_get view tab)" = '"Game"' ] || fail "$1: the Game tab is shown"
    [ "$(port_get view playing)" = true ] || fail "$1: the Play runs"
    snap_view "$OUT/$1-game.bmp" || fail "$1: the Game tab was captured"
    compare "$OUT/$1-game.bmp" "$REFERENCE" 0 "$1: the Game tab"
    rpc_stepping stop '{}' || fail "$1: stop answered"
    port_rpc set_tab '{"tab":"Scene"}' >/dev/null || fail "$1: set_tab Scene answered"
    step_frames 2
    [ "$(port_get view playing)" = false ] || fail "$1: the Play stopped"
    [ "$(port_get view tab)" = '"Scene"' ] || fail "$1: the Scene tab is back"
}

# 0. the reference: the picture Game draws of the scene at its first frame
rm -f "$OUT/reference.bmp" "$REFERENCE"
(
    CROWY_COMMAND_PORT=0 CROWY_WINDOW_DISPLAY=1 "$GAME" "$SCENE_FILE" --capture-frame 1 "$OUT/reference.bmp" --exit-after-frame 1
) >/dev/null 2>&1 || fail "the Game captured frame 1"
"$TOOL" --convert "$OUT/reference.bmp" "$REFERENCE" >/dev/null || fail "the reference converted"
if [ "$(uname)" = Darwin ] && [ "$SCENE_FILE" = "Content/Backlot/Backlot.json" ]; then
    "$TOOL" "$REFERENCE" "$GOLDEN" --tolerance 2 >"$OUT/compare.txt" 2>&1 ||
        fail "the reference differs from $GOLDEN: $(cat "$OUT/compare.txt")"
    ok "the reference matches $GOLDEN"
fi

app_start "$SCENE_FILE"
step_frames 3

# 1. Explore hides the dock: the viewport is the window
port_rpc set_mode '{"mode":"Explore"}' >/dev/null || fail "set_mode Explore answered"
step_frames 5
VIEW=$(port_get view)
printf '%s' "$VIEW" | json_is "v['visible'] and v['x'] == 0 and v['y'] == 0 and v['width'] == $WIDTH and v['height'] == $HEIGHT" ||
    fail "the viewport is the whole ${WIDTH}x$HEIGHT window before the dock (got $VIEW)"
ok "before the dock the viewport fills the window: $VIEW"

# 1b. Explore, before anything is selected: Backlot's golden
backlot_pictures backlot

# 2. the dock on: the viewport is a window among the panels
port_rpc set_mode '{"mode":"Panel"}' >/dev/null
step_frames 5
VIEW=$(port_get view)
printf '%s' "$VIEW" | json_is "v['visible'] and v['x'] >= 0 and v['y'] >= 0 and v['width'] > 1 and v['height'] > 1 and v['x'] + v['width'] <= $WIDTH and v['y'] + v['height'] <= $HEIGHT and v['width'] < $WIDTH and v['height'] < $HEIGHT" ||
    fail "the docked viewport is visible, inside the window and smaller than it (got $VIEW)"
ok "the docked viewport: $VIEW"

START=$(millis)
step_frames 100
DOCK_MS=$(($(millis) - START))
ok "100 frames of the dock took $DOCK_MS ms"

ACTOR=$(python3 - "$SCENE_FILE" <<'PY'
import collections, json, sys
actors = json.load(open(sys.argv[1]))["actors"]
names = collections.Counter(a.get("name") for a in actors)
print(next(a["name"] for a in actors if a.get("name") and names[a["name"]] == 1))
PY
)
port_set editor selected "$ACTOR"
[ "$(port_get editor selected)" = "\"$ACTOR\"" ] || fail "$ACTOR selected"
step_frames 3
rm -f "$OUT/dock.bmp" "$OUT/dock-view.bmp"
port_snap "$OUT/dock.bmp" || fail "the back buffer was captured"
snap_view "$OUT/dock-view.bmp" || fail "SceneView was captured"
[ -s "$OUT/dock.bmp" ] && [ -s "$OUT/dock-view.bmp" ] || fail "the captures were written"
png "$OUT/dock.bmp"
png "$OUT/dock-view.bmp"
ok "dock.bmp and dock-view.bmp are in $OUT, $ACTOR selected"

# 3. the dock off: the window again
port_rpc set_mode '{"mode":"Explore"}' >/dev/null
step_frames 5
VIEW=$(port_get view)
printf '%s' "$VIEW" | json_is "v['visible'] and v['x'] == 0 and v['y'] == 0 and v['width'] == $WIDTH and v['height'] == $HEIGHT" ||
    fail "the viewport is the whole window with the dock off (got $VIEW)"
ok "with the dock off the viewport fills the window: $VIEW"

# 4. and on again: the layout comes back
port_rpc set_mode '{"mode":"Panel"}' >/dev/null
step_frames 5
printf '%s' "$(port_get view)" | json_is "v['width'] < $WIDTH and v['height'] < $HEIGHT" ||
    fail "the docked viewport is back after the dock was off"
ok "the dock comes back"

# 5. a load in mid-run: Playground first, then Backlot through open_scene
app_stop || fail "Editor quit by itself and exited 0"
app_start "$PLAYGROUND_FILE"
step_frames 3
port_rpc set_mode '{"mode":"Explore"}' >/dev/null || fail "set_mode Explore answered"
step_frames 5
rpc_stepping open_scene "{\"path\":$(port_quote "$SCENE_FILE")}" || fail "open_scene of Backlot answered"
step_frames 3
port_get scene path | grep -q 'Backlot\.json' || fail "Backlot is the open scene"
backlot_pictures opened

trap - EXIT
app_stop || fail "Editor quit by itself and exited 0"
echo "editor_dock: all steps passed"
