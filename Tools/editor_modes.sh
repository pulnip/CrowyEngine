#!/bin/sh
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
# usage: Tools/editor_modes.sh [out-dir] [exe] [port] [scene] [actor]
#
# `scene` is a scene file of the repository, Playground's by default, and
# `actor` the name of a mesh actor in it that no other actor hides from 4 m
# in front of it along +Z. Debug builds only (the port). Run from the
# repository root; python3 reads the JSON. The script exits 1 on the first
# step that fails.
set -u

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
. "$REPO_ROOT/Tools/port.sh"
cd "$REPO_ROOT" || exit 1

OUT="${1:-captures/editor-modes}"
EXE="${2:-build/bin/Debug/Editor}"
PORT="${3:-27580}"
SCENE_FILE="${4:-Engine/Render/Sample/Playground/Playground.json}"
# radians per mouse point; meters a second; a step is a tick of 1/60 s
LOOK=0.003
SPEED=15
TARGET="${5:-metal-2-sphere}"
# the camera 4 m before the actor, level, looking along +Z
AIM_POSITION=$(python3 - "$SCENE_FILE" "$TARGET" <<'PY'
import json, sys
actors = json.load(open(sys.argv[1]))["actors"]
x, y, z = next(a for a in actors if a.get("name") == sys.argv[2])["transform"]["position"]
print(json.dumps([x, y, z - 4.0]))
PY
)

mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"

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

# json_at <python expression over v> < json: its value as JSON
json_at() {
    python3 -c 'import json, sys; v = json.load(sys.stdin); print(json.dumps(eval(sys.argv[1])))' "$1"
}

# check <python expression> <what>
check() {
    python3 -c "import sys; sys.exit(0 if ($1) else 1)" || fail "$2"
    ok "$2"
}

# step_frames [count]: that many frames of the held loop
step_frames() {
    STEP_TO=$(($(port_frame) + ${1:-1}))
    port_rpc run "{\"frames\":${1:-1}}" >/dev/null || exit 1
    port_rpc wait_frame "{\"frame\":$STEP_TO}" >/dev/null || exit 1
}

# settle: the frames a change of mode needs to reach the input gate (the UI's
# wish is read two frames after it is made)
settle() {
    step_frames 4
}

push_input() {
    port_rpc push_input "{\"events\":$1}" >/dev/null || exit 1
}

# key <name> <true|false>: a press or a release, in a frame of its own
key() {
    push_input "[{\"key\":\"$1\",\"down\":$2}]"
    step_frames 1
}

# tap <key>: a press and a release
tap() {
    key "$1" true
    key "$1" false
}

button() {
    push_input "[{\"button\":\"$1\",\"down\":$2}]"
    step_frames 1
}

# move_to <x> <y>: the cursor there, window coordinates
move_to() {
    push_input "[{\"moveTo\":[$1, $2]}]"
    step_frames 2
}

# click_at <x> <y>: the cursor moved there, then a left click
click_at() {
    move_to "$1" "$2"
    button LButton true
    button LButton false
    step_frames 2
}

read_input() {
    port_rpc read_input '{}'
}

mode_is() {
    [ "$(port_get view mode)" = "\"$1\"" ]
}

# set_mode <mode>: through the verb, then the frames it needs
set_mode() {
    port_rpc set_mode "{\"mode\":\"$1\"}" >/dev/null || fail "set_mode $1 answered"
    settle
}

# expect_input <relativeMouse> <uiMouse> <uiKeyboard> <what>: as Python's
# True and False
expect_input() {
    read_input | json_is "v['relativeMouse'] == $1 and v['ui']['mouse'] == $2 and v['ui']['keyboard'] == $3" ||
        fail "$4 (read_input: $(read_input))"
    ok "$4"
}

selected() {
    port_get editor selected
}

# aim: the camera on the actor, level, and nothing selected
aim() {
    port_set sceneCamera position "$AIM_POSITION"
    port_set sceneCamera yaw 0
    port_set sceneCamera pitch 0
    port_set editor selected ""
    step_frames 2
}

# image_center: the viewport's center, window coordinates
image_center() {
    port_get view | python3 -c 'import json, sys; v = json.load(sys.stdin); print(v["x"] + v["width"] / 2, v["y"] + v["height"] / 2)'
}

# window_point <JSON [x, y] in the image>: where it is in the window
window_point() {
    VIEW=$(port_get view)
    python3 -c 'import json, sys; v = json.loads(sys.argv[1]); p = json.loads(sys.argv[2]); print(v["x"] + p[0], v["y"] + p[1])' "$VIEW" "$1"
}

# moved <before> <after>: the distance between two positions
moved() {
    python3 -c 'import json, math, sys; print(math.dist(json.loads(sys.argv[1]), json.loads(sys.argv[2])))' "$1" "$2"
}

# fly <frames>: FLOWN is the meters the camera flew with W held that long
fly() {
    BEFORE=$(port_get sceneCamera position)
    key W true
    step_frames "$1"
    key W false
    FLOWN=$(moved "$BEFORE" "$(port_get sceneCamera position)")
}

app_stop() {
    port_rpc run '{}' >/dev/null 2>&1
    port_rpc discard '{}' >/dev/null 2>&1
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

# snap <name>: the window as it is, with the UI over it, and a PNG of it
snap() {
    rm -f "${OUT:?}/$1.bmp"
    port_snap "$OUT/$1.bmp" || fail "the window was captured as $1"
    if command -v sips >/dev/null 2>&1; then
        sips -s format png "$OUT/$1.bmp" --out "$OUT/$1.png" >/dev/null 2>&1
    fi
    ok "$1.bmp is in $OUT"
}

port_use "$PORT"
if port_rpc ping '{}' >/dev/null 2>&1; then
    echo "port $PORT already answers; close what holds it first" >&2
    exit 1
fi
(
    unset CROWY_DEBUG
    CROWY_WINDOW_DISPLAY=1 CROWY_COMMAND_PORT="$PORT" exec "$EXE" "$SCENE_FILE" --port-input --hold
) >/dev/null 2>&1 &
APP_PID=$!
trap 'app_kill' EXIT
port_wait 120 || exit 1
settle

# 1. Panel, the default: the UI has the mouse and the keys; Explore after it
# holds the mouse for the camera and leaves the UI neither
mode_is Panel || fail "the Editor starts in Panel"
port_get view | json_is "v['x'] > 0 and v['width'] < 1280" || fail "the first mode shows the dock"
read_input | json_is "v['relativeMouse'] == False and v['ui']['keyboard'] == True" || fail "Panel at the start lets the cursor go and gives the UI the keys ($(read_input))"
ok "the Editor starts in Panel with the dock"

set_mode Explore
mode_is Explore || fail "set_mode Explore answered with Explore"
expect_input True False False "Explore holds the mouse and leaves the UI neither mouse nor keys"
port_get view | json_is "v['visible'] and v['x'] == 0 and v['y'] == 0 and v['width'] == 1280 and v['height'] == 720" ||
    fail "Explore has no panels: the viewport is the window"
ok "Explore shows no panels"

YAW=$(port_get sceneCamera yaw)
push_input '[{"move":[100, 0]}]'
step_frames 1
check "abs($(port_get sceneCamera yaw) - $YAW - 100 * $LOOK) <= 1e-4" "a motion of 100 points turns the camera 0.3 rad with no button"

fly 12
check "abs($FLOWN - 12 / 60 * $SPEED) <= 0.3" "W for 12 frames flies the camera 3 m"

aim
button LButton true
button LButton false
[ "$(selected)" = "\"$TARGET\"" ] || fail "a click in Explore selects what is under the crosshair (got $(selected))"
ok "a click in Explore selects $TARGET under the crosshair"
step_frames 8
snap explore

# 2. Esc: Explore keeps the selection and opens Panel, where Esc clears it and
# then leaves
tap Escape
settle
mode_is Panel || fail "Esc in Explore enters Panel"
[ "$(selected)" = "\"$TARGET\"" ] || fail "Esc in Explore keeps the selection (got $(selected))"
expect_input False True True "Panel gives the UI the mouse and the keys and lets the cursor go"
port_get view | json_is "v['width'] < 1280 and v['x'] + v['width'] <= 1280" || fail "Panel shows the dock"
ok "Esc in Explore keeps the selection and shows the dock"
snap panel
tap Escape
[ "$(selected)" = '""' ] || fail "Esc in Panel with a selection clears it (got $(selected))"
mode_is Panel || fail "Esc in Panel with a selection stays in Panel"
ok "Esc in Panel with a selection clears it and stays in Panel"
tap Escape
settle
mode_is Explore || fail "Esc in Panel with nothing selected returns to Explore"
expect_input True False False "Esc in Panel returns the mouse to the camera"

# 3. the same through the verb
port_set editor selected "$TARGET"
ANSWER=$(port_rpc escape '{}') || fail "escape answered"
printf '%s' "$ANSWER" | json_is "v['action'] == 'EnterPanel' and v['mode'] == 'Panel'" || fail "escape in Explore enters Panel ($ANSWER)"
[ "$(selected)" = "\"$TARGET\"" ] || fail "the escape verb kept the selection"
ANSWER=$(port_rpc escape '{}')
printf '%s' "$ANSWER" | json_is "v['action'] == 'ClearSelection' and v['mode'] == 'Panel'" || fail "escape in Panel clears the selection ($ANSWER)"
[ "$(selected)" = '""' ] || fail "the escape verb cleared the selection"
ANSWER=$(port_rpc escape '{}')
printf '%s' "$ANSWER" | json_is "v['action'] == 'LeavePanel' and v['mode'] == 'Explore'" || fail "escape leaves Panel ($ANSWER)"
ok "the escape verb takes the key's three steps"
settle

# 4. Panel: the image takes the mouse like a Scene View
aim
set_mode Panel
expect_input False True True "Panel gives the UI the mouse and the keys"

# a click on the image picks at the cursor
click_at $(image_center)
[ "$(selected)" = "\"$TARGET\"" ] || fail "a click on the image in Panel selects what is under the cursor (got $(selected))"
ok "a click on the image in Panel selects $TARGET at the cursor"
read_input | json_is "v['ui']['mouse'] == False" || fail "the UI lets the mouse go over the image ($(read_input))"
ok "the UI lets the mouse go over the image"
snap panel-picked

# a click on a panel picks nothing and leaves the selection
port_set editor selected ""
step_frames 2
click_at 600 680
[ "$(selected)" = '""' ] || fail "a click on a panel in Panel picks nothing (got $(selected))"
ok "a click over the console panel is the UI's"

# the gizmo is on the image and a handle drags the actor
port_set editor selected "$TARGET"
step_frames 2
START=$(port_get selection position)
AIM=$(port_get gizmo moveX)
move_to $(window_point "$(printf '%s' "$AIM" | json_at 'v["grab"]')")
button LButton true
[ "$(port_get editor handle)" = '"MoveX"' ] || fail "a press on the gizmo's arrow in Panel holds MoveX (got $(port_get editor handle))"
move_to $(window_point "$(printf '%s' "$AIM" | json_at 'v["reach"]')")
[ "$(port_get selection position)" != "$START" ] || fail "the drag in Panel moved the actor"
# the drag goes on after the cursor leaves the image, and the button's release lets go
move_to 600 680
[ "$(port_get editor handle)" = '"MoveX"' ] || fail "the handle is held while the cursor is off the image"
button LButton false
[ "$(port_get editor handle)" = '"None"' ] || fail "the button's release lets go of the handle"
[ "$(port_get editor selected)" = "\"$TARGET\"" ] || fail "a drag in Panel keeps the selection"
ok "a handle grabbed in Panel drags past the image's edge and is let go with the button"

# Esc cancels a held handle in Panel and the mode stays
port_set selection position "$START"
step_frames 2
move_to $(window_point "$(printf '%s' "$AIM" | json_at 'v["grab"]')")
button LButton true
move_to $(window_point "$(printf '%s' "$AIM" | json_at 'v["reach"]')")
[ "$(port_get selection position)" != "$START" ] || fail "the second drag moved the actor"
tap Escape
[ "$(port_get editor handle)" = '"None"' ] || fail "Esc cancels the handle held in Panel"
[ "$(port_get selection position)" = "$START" ] || fail "the cancel put the actor back"
mode_is Panel || fail "Esc holding a handle stays in Panel"
button LButton false
ok "Esc cancels a handle held in Panel and keeps the mode"

# keys without the right button are the UI's
aim
move_to $(image_center)
fly 12
check "$FLOWN <= 0.001" "W over the image in Panel without the right button flies nowhere"
YAW=$(port_get sceneCamera yaw)
push_input '[{"move":[100, 0]}]'
step_frames 1
check "abs($(port_get sceneCamera yaw) - $YAW) <= 1e-6" "a motion over the image in Panel turns nothing without the right button"

# the right button held turns and flies, and the press that starts it picks nothing
button RButton true
step_frames 2
read_input | json_is "v['relativeMouse'] == True" || fail "an RMB look holds the mouse ($(read_input))"
[ "$(selected)" = '""' ] || fail "the press that starts a look picks nothing (got $(selected))"
YAW=$(port_get sceneCamera yaw)
push_input '[{"move":[100, 0]}]'
step_frames 1
check "abs($(port_get sceneCamera yaw) - $YAW - 100 * $LOOK) <= 1e-4" "a motion with the right button held in Panel turns the camera 0.3 rad"
fly 12
check "abs($FLOWN - 12 / 60 * $SPEED) <= 0.3" "W with the right button held in Panel flies the camera 3 m"
button RButton false
settle
read_input | json_is "v['relativeMouse'] == False and v['ui']['keyboard'] == True" || fail "the right button's release gives the mouse and keys back ($(read_input))"
YAW=$(port_get sceneCamera yaw)
push_input '[{"move":[100, 0]}]'
step_frames 1
check "abs($(port_get sceneCamera yaw) - $YAW) <= 1e-6" "after the release a motion turns nothing"
fly 12
check "$FLOWN <= 0.001" "after the release W flies nowhere"

# Alt in a look does not peek, and Esc has its one priority during it
aim
move_to $(image_center)
button RButton true
key Alt true
settle
mode_is Panel || fail "Alt during a look in Panel does not peek"
key Alt false
tap Escape
settle
mode_is Explore || fail "Esc during a look in Panel with nothing selected leaves Panel"
read_input | json_is "v['relativeMouse'] == True" || fail "the look goes on in Explore ($(read_input))"
button RButton false
set_mode Panel
ok "Alt during a look does not peek and Esc leaves Panel"

# a right press that starts off the image is not a look
move_to 600 680
button RButton true
YAW=$(port_get sceneCamera yaw)
push_input '[{"move":[100, 0]}]'
step_frames 1
check "abs($(port_get sceneCamera yaw) - $YAW) <= 1e-6" "a right press on a panel is not a look"
move_to $(image_center)
settle
read_input | json_is "v['relativeMouse'] == False" || fail "a right press dragged onto the image holds no mouse ($(read_input))"
YAW=$(port_get sceneCamera yaw)
push_input '[{"move":[100, 0]}]'
step_frames 1
check "abs($(port_get sceneCamera yaw) - $YAW) <= 1e-6" "a right press on a panel dragged onto the image is not a look"
button RButton false

# the Game tab runs no handlers
aim
port_rpc set_tab '{"tab":"Game"}' >/dev/null || fail "set_tab Game answered"
settle
click_at $(image_center)
[ "$(selected)" = '""' ] || fail "a click on the Game tab picks nothing (got $(selected))"
port_rpc set_tab '{"tab":"Scene"}' >/dev/null || fail "set_tab Scene answered"
settle
ok "a click on the Game tab in Panel picks nothing"
set_mode Explore

# 5. Peek: the cursor, a click at a known point, the card, the gizmo
aim
set_mode Peek
expect_input False False False "Peek shows the cursor and leaves the UI neither mouse nor keys"
YAW=$(port_get sceneCamera yaw)
push_input '[{"move":[100, 0]}]'
step_frames 1
check "abs($(port_get sceneCamera yaw) - $YAW) <= 1e-6" "a motion in Peek leaves the camera still"
fly 12
check "$FLOWN <= 0.001" "W in Peek flies nowhere"
click_at $(image_center)
[ "$(selected)" = "\"$TARGET\"" ] || fail "a click in Peek selects what is under the cursor (got $(selected))"
ok "a click in Peek selects $TARGET at the cursor"
port_rpc list_objects '{}' | grep -q '"selection"' || fail "the selection target appears"
ok "the selection target appears"
snap peek

# a handle held in Peek is cancelled by Esc and the mode stays
START=$(port_get selection position)
AIM=$(port_get gizmo moveX)
move_to $(window_point "$(printf '%s' "$AIM" | json_at 'v["grab"]')")
button LButton true
[ "$(port_get editor handle)" = '"MoveX"' ] || fail "a press on the gizmo's arrow in Peek holds MoveX (got $(port_get editor handle))"
move_to $(window_point "$(printf '%s' "$AIM" | json_at 'v["reach"]')")
[ "$(port_get selection position)" != "$START" ] || fail "the drag moved the actor"
tap Escape
[ "$(port_get editor handle)" = '"None"' ] || fail "Esc cancels the held handle"
[ "$(port_get selection position)" = "$START" ] || fail "the cancel put the actor back"
mode_is Peek || fail "Esc holding a handle stays in Peek"
button LButton false
ok "Esc cancels a held handle, restores the actor and keeps the mode"

# a drag in Peek ends as a release when the mode changes
move_to $(window_point "$(printf '%s' "$AIM" | json_at 'v["grab"]')")
button LButton true
move_to $(window_point "$(printf '%s' "$AIM" | json_at 'v["reach"]')")
MOVED=$(port_get selection position)
set_mode Explore
[ "$(port_get editor handle)" = '"None"' ] || fail "a change of mode lets go of the held handle"
[ "$(port_get selection position)" = "$MOVED" ] || fail "a change of mode releases the drag where it stands, not back"
button LButton false
ok "a change of mode ends a drag as a release"

# 6. Alt: a press peeks, a release returns
aim
key Alt true
settle
mode_is Peek || fail "Alt pressed enters Peek"
expect_input False False False "Peek by Alt shows the cursor"
key Alt false
settle
mode_is Explore || fail "Alt let go returns to Explore"
expect_input True False False "Alt let go takes the mouse back"

# a Peek set by the verb holds, and a real Alt let go ends it
set_mode Peek
step_frames 10
mode_is Peek || fail "a Peek set by the verb holds"
key Alt true
key Alt false
step_frames 2
mode_is Explore || fail "an Alt let go ends a Peek set by the verb"
ok "a Peek set by the verb holds until set otherwise or an Alt is let go"

# an Alt already down when the verb sets Peek, or pressed before it sets Peek
# again, is the Alt that ends it
set_mode Panel
key Alt true
set_mode Peek
key Alt false
settle
mode_is Explore || fail "an Alt down before set_mode Peek ends it when let go"
key Alt true
settle
mode_is Peek || fail "Alt pressed enters Peek"
set_mode Peek
key Alt false
settle
mode_is Explore || fail "set_mode Peek during an Alt Peek leaves the Alt in charge"
ok "a Peek set by the verb ends with an Alt that was down already"

# no motion before the OS holds the mouse turns the camera
aim
set_mode Peek
port_rpc set_mode '{"mode":"Explore"}' >/dev/null || fail "set_mode Explore answered"
YAW=$(port_get sceneCamera yaw)
push_input '[{"move":[100, 0]}]'
step_frames 1
check "abs($(port_get sceneCamera yaw) - $YAW) <= 1e-6" "the motion of the frame that takes Explore turns nothing"
settle
push_input '[{"move":[100, 0]}]'
step_frames 1
check "abs($(port_get sceneCamera yaw) - $YAW - 100 * $LOOK) <= 1e-4" "a motion once the mouse is held turns the camera"

# 7. a key held across a change does nothing until it is let go
aim
key W true
step_frames 6
key Alt true
settle
key Alt false
settle
BEFORE=$(port_get sceneCamera position)
step_frames 12
check "$(moved "$BEFORE" "$(port_get sceneCamera position)") <= 0.001" "W held through Peek does not fly in Explore"
key W false
fly 12
check "$FLOWN > 1.0" "W pressed again flies"

aim
key W true
tap Escape
settle
mode_is Panel || fail "Esc enters Panel with W held"
tap Escape
settle
BEFORE=$(port_get sceneCamera position)
step_frames 12
check "$(moved "$BEFORE" "$(port_get sceneCamera position)") <= 0.001" "W held through Panel does not fly back in Explore"
key W false
step_frames 2

# 8. Ctrl+S and Cmd+S save and the S flies nowhere
SAVED="$OUT/modes-saved.json"
port_rpc save_scene_as "{\"path\":\"$SAVED\",\"overwrite\":true}" >/dev/null || fail "save_scene_as answered"
EDIT=7.0
for MODIFIER in Ctrl Gui; do
    aim
    port_set editor selected "$TARGET"
    port_set selection position "[$EDIT, $EDIT, $EDIT]"
    step_frames 2
    [ "$(port_get scene dirty)" = true ] || fail "an edit makes the scene dirty before $MODIFIER+S"
    BEFORE=$(port_get sceneCamera position)
    key "$MODIFIER" true
    key S true
    step_frames 12
    key S false
    key "$MODIFIER" false
    step_frames 2
    [ "$(port_get scene dirty)" = false ] || fail "$MODIFIER+S saves the scene"
    check "$(moved "$BEFORE" "$(port_get sceneCamera position)") <= 0.001" "$MODIFIER+S in Explore flies the camera nowhere"
    EDIT=8.0
done
port_set editor selected ""

trap - EXIT
app_stop || fail "Editor quit by itself and exited 0"
echo "editor_modes: all steps passed"
