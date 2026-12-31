#!/bin/sh
# The Editor's Play over the command port: a round trip that leaves the
# document byte for byte, the document refusing changes while it plays, Stop
# and Play in any order, an open that stops a Play, the Play drawing what the
# Game draws, and a hundred tab changes in a hundred frames of a held Play
# drawing two pictures in alternation, and a quit with the Play running.
# Works on copies under the out-dir, never on repository files; the script
# exits 1 on the first step that fails.
#
# The loop runs (no --hold) except in step 7: the verbs that change
# the session answer when a frame has run them.
#
# usage: Tools/editor_play.sh [out-dir] [exe] [port] [scene]
#
# `scene` is a scene file of the repository, Playground's by default. Debug
# builds only (the port). Run from the repository root; python3 reads the
# JSON, and ImageCompareCheck and Game are built next to the exe.
set -u

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
. "$REPO_ROOT/Tools/port.sh"
cd "$REPO_ROOT" || exit 1

OUT="${1:-captures/editor-play}"
EXE="${2:-build/bin/Debug/Editor}"
PORT="${3:-27560}"
SCENE_FILE="${4:-Engine/Render/Sample/Playground/Playground.json}"
TOOL="$(dirname "$EXE")/ImageCompareCheck"
GAME="$(dirname "$EXE")/Game"
for built in "$TOOL" "$GAME"; do
    if [ ! -x "$built" ]; then
        echo "the run needs $built; build it first" >&2
        exit 1
    fi
done

mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
START="$OUT/start.json"
A="$OUT/a.json"
B="$OUT/b.json"
T="$OUT/t.json"
cp "$SCENE_FILE" "$START"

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

# frames_pass [count]: that many frames of the running loop ended
frames_pass() {
    PASS_TO=$(($(port_frame) + ${1:-1}))
    port_rpc wait_frame "{\"frame\":$PASS_TO}" >/dev/null || exit 1
}

# why <verb> <json args>: the error the port answered, empty when it did not
# fail
why() {
    ANSWER=$(curl -s -m 60 -X POST "$PORT_URI" -d "{\"cmd\":\"$1\",\"args\":$2}") || fail "the port answered $1"
    printf '%s' "$ANSWER" | python3 -c '
import json, sys
answer = json.load(sys.stdin)
print("" if answer.get("ok") else answer.get("error"))
'
}

# captures_done: every queued capture is on disk, and none failed
captures_done() {
    WAITED=0
    while [ "$(port_rpc ping '{}' | port_field capturesPending)" != 0 ]; do
        WAITED=$((WAITED + 1))
        [ "$WAITED" -le 600 ] || fail "a capture is still pending after 30 s"
        sleep 0.05
    done
}

# millis: the clock, in milliseconds
millis() {
    python3 -c 'import time; print(int(time.time() * 1000))'
}

# app_stop: quit asked, 30 s given, the exit status returned
app_stop() {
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

# the exit that the trap makes when a step fails early
app_kill() {
    kill -KILL "$APP_PID" 2>/dev/null
    wait "$APP_PID" 2>/dev/null
}

# the first actor whose name no other actor has
ACTOR=$(python3 - "$START" <<'PY'
import collections, json, sys
actors = json.load(open(sys.argv[1]))["actors"]
names = collections.Counter(a.get("name") for a in actors)
print(next(a["name"] for a in actors if a.get("name") and names[a["name"]] == 1))
PY
)

port_use "$PORT"
if port_rpc ping '{}' >/dev/null 2>&1; then
    echo "port $PORT already answers; close what holds it first" >&2
    exit 1
fi
(
    unset CROWY_DEBUG
    CROWY_WINDOW_DISPLAY=1 CROWY_COMMAND_PORT="$PORT" exec "$EXE" "$START"
) >/dev/null 2>&1 &
APP_PID=$!
trap 'app_kill' EXIT
port_wait 120 || exit 1
frames_pass 3

# 1. the viewport is the window, in Explore: the Editor starts in Panel
port_rpc set_mode '{"mode":"Explore"}' >/dev/null || fail "set_mode Explore answered"
frames_pass 5
[ "$(port_get view visible)" = true ] || fail "view.visible is true after launch"
[ "$(port_get view tab)" = '"Scene"' ] || fail "view.tab is Scene after launch"
[ "$(port_get view playing)" = false ] || fail "view.playing is false after launch"
VIEW=$(port_get view)
printf '%s' "$VIEW" | json_is 'v["x"] == 0 and v["y"] == 0 and v["width"] == 1280 and v["height"] == 720' ||
    fail "the viewport fills the 1280x720 window (got $VIEW)"
ok "the viewport fills the window: $VIEW"

# 2. the round trip: a Play for 120 frames leaves the document as it was
port_rpc save_scene_as "{\"path\":\"$A\",\"overwrite\":true}" >/dev/null || fail "save_scene_as A answered"
BEFORE=$(millis)
port_rpc play '{}' >/dev/null || fail "play answered"
COLD=$(($(millis) - BEFORE))
[ "$(port_get view playing)" = true ] || fail "view.playing is true after play"
[ "$(port_get view tab)" = '"Game"' ] || fail "play shows the Game tab"
port_rpc list_objects '{}' | grep -q '"game"' || fail "list_objects holds game while it plays"
frames_pass 120
[ "$(port_get game ticks)" -gt 0 ] || fail "game.ticks moved in 120 frames"
port_rpc stop '{}' >/dev/null || fail "stop answered"
[ "$(port_get view playing)" = false ] || fail "view.playing is false after stop"
[ "$(port_get view tab)" = '"Scene"' ] || fail "stop shows the Scene tab"
OBJECTS=$(port_rpc list_objects '{}') || fail "list_objects answered"
printf '%s' "$OBJECTS" | python3 -c '
import json, sys
text = sys.stdin.read()
sys.exit(0 if all(json.dumps(name) in text for name in ("editor", "gizmo", "sceneCamera")) and json.dumps("game") not in text else 1)
' || fail "list_objects holds editor, gizmo and sceneCamera, and no game ($OBJECTS)"
port_rpc save_scene_as "{\"path\":\"$B\",\"overwrite\":true}" >/dev/null || fail "save_scene_as B answered"
cmp -s "$A" "$B" || fail "a Play left the scene as it was (a.json and b.json differ)"
ok "a Play of 120 frames and a stop leave the scene byte for byte; the first Play took $COLD ms"

# 3. while it plays the document refuses a change, and the camera is free
port_set editor selected "$ACTOR"
[ "$(port_get editor selected)" = "\"$ACTOR\"" ] || fail "$ACTOR selected"
POSITION=$(port_get selection position)
port_rpc play '{}' >/dev/null || fail "play answered"
REFUSED=$(why set_property "{\"target\":\"selection\",\"path\":\"position\",\"value\":[9.0,9.0,9.0]}")
case "$REFUSED" in
*Play*) ;;
*) fail "a write to selection during a Play is refused with a reason naming Play (got '$REFUSED')" ;;
esac
[ "$(port_get selection position)" = "$POSITION" ] || fail "selection.position stands after the refusal"
port_set editor grab '[10, 10]'
port_get editor status | grep -q Play || fail "a grab during a Play says why it was not taken"
frames_pass 2
[ "$(port_get scene dirty)" = false ] || fail "scene.dirty stays false"
ok "a write to selection is refused ($REFUSED) and the value stands"
CAMERA=$(port_get sceneCamera position)
MOVED=$(printf '%s' "$CAMERA" | python3 -c 'import json, sys; v = json.load(sys.stdin); print(json.dumps([v[0] + 1.5, v[1], v[2]]))')
port_set sceneCamera position "$MOVED"
[ "$(port_get sceneCamera position)" = "$MOVED" ] || fail "sceneCamera.position writes during a Play"
ok "sceneCamera moves during a Play"
TICKS=$(port_get game ticks)
frames_pass 10
[ "$(port_get game ticks)" -gt "$TICKS" ] || fail "game.ticks moves"
port_set game paused true
frames_pass 2
TICKS=$(port_get game ticks)
frames_pass 10
[ "$(port_get game ticks)" = "$TICKS" ] || fail "game.paused stops game.ticks"
port_set game paused false
port_set game timeScale 0.5
[ "$(port_get game timeScale)" = 0.5 ] || fail "game.timeScale reads back"
port_set game ticks 1
[ "$(port_get game ticks)" != 1 ] || fail "game.ticks is read-only"
ok "game.ticks moves, game.paused stops it, game.timeScale reads back"
port_rpc stop '{}' >/dev/null || fail "stop answered"
port_set sceneCamera position "$CAMERA"

# 4. stop and play in any order
port_rpc stop '{}' >/dev/null || fail "stop with no Play answers ok"
for round in 1 2 3; do
    port_rpc play '{}' >/dev/null || fail "play $round answered"
    [ "$(port_get view playing)" = true ] || fail "view.playing is true in round $round"
    [ -n "$(why play '{}')" ] || fail "a second play is refused"
    port_rpc stop '{}' >/dev/null || fail "stop $round answered"
    [ "$(port_get view playing)" = false ] || fail "view.playing is false in round $round"
done
ok "stop with no Play answers ok, a second play is refused, play right after stop works"

# 5. an open stops a Play; a dirty document plays and refuses the open
port_rpc play '{}' >/dev/null || fail "play answered"
port_rpc open_scene "{\"path\":\"$A\"}" >/dev/null || fail "open_scene of a clean document answered"
[ "$(port_get view playing)" = false ] || fail "open_scene stopped the Play"
ok "open_scene of a clean document during a Play stops it"
port_set editor selected "$ACTOR"
port_set selection position '[7.0, 7.0, 7.0]'
frames_pass 2
[ "$(port_get scene dirty)" = true ] || fail "scene.dirty is true after a write"
port_rpc play '{}' >/dev/null || fail "play of a dirty document answered"
REFUSED=$(why open_scene "{\"path\":\"$A\"}")
case "$REFUSED" in
*discard*) ;;
*) fail "open_scene of a dirty document is refused naming discard (got '$REFUSED')" ;;
esac
[ "$(port_get view playing)" = true ] || fail "the refused open left the Play running"
ok "a dirty document plays its edits and open_scene is refused with the Play running"
port_rpc stop '{}' >/dev/null || fail "stop answered"
port_rpc discard '{}' >/dev/null || fail "discard answered"
frames_pass 3
[ "$(port_get scene dirty)" = false ] || fail "discard left the scene clean"

# 6. Play = Game: a Play held at its first frame draws what the Game draws
port_rpc save_scene_as "{\"path\":\"$T\",\"overwrite\":true}" >/dev/null || fail "save_scene_as T answered"
port_rpc play '{"paused":true}' >/dev/null || fail "play paused answered"
frames_pass 3
VIEW=$(port_get view)
printf '%s' "$VIEW" | json_is 'v["width"] == 1280 and v["height"] == 720' ||
    fail "the viewport is the Game window's 1280x720 (got $VIEW)"
rm -f "$OUT/play.bmp" "$OUT/game.bmp"
FAILURES=$(port_rpc ping '{}' | port_field captureFailures)
FRAME=$(port_rpc capture_frame "{\"path\":$(port_quote "$OUT/play.bmp"),\"target\":\"SceneView\"}" | python3 -c 'import json, sys; print(json.load(sys.stdin)["frames"][0])') || fail "capture_frame target=SceneView answered"
port_rpc wait_frame "{\"frame\":$FRAME}" >/dev/null || fail "the capture's frame ended"
captures_done
[ "$(port_rpc ping '{}' | port_field captureFailures)" = "$FAILURES" ] || fail "the capture failed"
(
    CROWY_COMMAND_PORT=0 CROWY_WINDOW_DISPLAY=1 "$GAME" "$T" --capture-frame 1 "$OUT/game.bmp" --exit-after-frame 1
) >/dev/null 2>&1 || fail "the Game captured frame 1"
"$TOOL" --convert "$OUT/play.bmp" "$OUT/play.png" >/dev/null || fail "the Play's picture converted"
"$TOOL" --convert "$OUT/game.bmp" "$OUT/game.png" >/dev/null || fail "the Game's picture converted"
"$TOOL" "$OUT/play.png" "$OUT/game.png" --tolerance 0 >/dev/null || fail "the Play draws the Game's picture"
ok "a Play held at its first frame draws the Game's picture at tolerance 0"
port_rpc stop '{}' >/dev/null || fail "stop answered"

# 7. a hundred tab changes in a hundred frames of a held Play: two sessions
# drawn, in alternation
CAMERA=$(port_get sceneCamera position)
MOVED=$(printf '%s' "$CAMERA" | python3 -c 'import json, sys; v = json.load(sys.stdin); print(json.dumps([v[0] + 3.0, v[1] + 1.0, v[2]]))')
port_set sceneCamera position "$MOVED"
port_rpc play '{"paused":true}' >/dev/null || fail "play paused answered"
frames_pass 2
port_rpc hold '{}' >/dev/null || fail "hold answered"
FAILURES=$(port_rpc ping '{}' | port_field captureFailures)
FRAME=$(port_frame)
for i in $(seq 1 100); do
    if [ $((i % 2)) = 1 ]; then TAB=Scene; else TAB=Game; fi
    port_rpc set_tab "{\"tab\":\"$TAB\"}" >/dev/null || fail "set_tab $TAB answered"
done
rm -f "$OUT"/tab-*.bmp
# the port queues 50 captures at most, so the run goes in two halves
for half in 0 1; do
    FIRST=$((FRAME + 1 + half * 50))
    port_rpc capture_frame "{\"path\":$(port_quote "$OUT/tab-{frame}.bmp"),\"target\":\"SceneView\",\"from\":$FIRST,\"to\":$((FIRST + 49))}" >/dev/null || fail "capture_frame of 50 frames from $FIRST answered"
    port_rpc run "{\"until\":$((FIRST + 49))}" >/dev/null || fail "run until $((FIRST + 49)) answered"
    port_rpc wait_frame "{\"frame\":$((FIRST + 49))}" >/dev/null || fail "frame $((FIRST + 49)) ended"
    captures_done
done
port_rpc run '{}' >/dev/null || fail "run answered"
[ "$(port_rpc ping '{}' | port_field captureFailures)" = "$FAILURES" ] || fail "a capture failed"
python3 - "$OUT" "$FRAME" <<'PY' || fail "the hundred pictures are two, in alternation"
import hashlib, sys
out, frame = sys.argv[1], int(sys.argv[2])
hashes = [hashlib.sha256(open(f"{out}/tab-{frame + i}.bmp", "rb").read()).hexdigest() for i in range(1, 101)]
if len(set(hashes)) != 2:
    sys.exit(f"{len(set(hashes))} distinct pictures, not 2")
if any(hashes[i] == hashes[i + 1] for i in range(99)) or any(hashes[i] != hashes[i + 2] for i in range(98)):
    sys.exit("the pictures do not alternate")
PY
rm -f "$OUT"/tab-*.bmp
ok "100 set_tab in 100 frames drew exactly two pictures in alternation, no capture failed"
[ "$(port_get view tab)" = '"Game"' ] || fail "the 100th set_tab left the Game tab"
[ "$(port_get view playing)" = true ] || fail "the Play ran through the tab changes"
port_rpc stop '{}' >/dev/null || fail "stop answered"

# 8. the second Play, warm
BEFORE=$(millis)
port_rpc play '{}' >/dev/null || fail "play answered"
WARM=$(($(millis) - BEFORE))
frames_pass 3
ok "play took $COLD ms the first time and $WARM ms the next"

# 9. a quit with the Play running
[ "$(port_get view playing)" = true ] || fail "the Play runs when quit is asked"

trap - EXIT
app_stop || fail "$EXE quit by itself with a Play running and exited 0"

echo "the play ran: $OUT"
