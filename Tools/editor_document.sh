#!/bin/sh
# The Editor's document over the command port: open, save, save as, the dirty
# refusal and discard, a failed open and a failed save leaving everything as
# it was, a swap of the session right after the frame a capture was submitted
# in, the console and a quit that is refused while the document is dirty.
# Works on copies under the out-dir, never on repository files; the script
# exits 1 on the first step that fails.
#
# The loop runs (no --hold): the verbs that change the session answer when a
# frame has run them.
#
# usage: Tools/editor_document.sh [out-dir] [exe] [port]
#
# Debug builds only (the port). Run from the repository root; python3 reads
# the JSON.
set -u

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
. "$REPO_ROOT/Tools/port.sh"
cd "$REPO_ROOT" || exit 1

OUT="${1:-captures/editor-document}"
EXE="${2:-build/bin/Debug/Editor}"
PORT="${3:-27550}"
SCENE_FILE=Engine/Render/Sample/Playground/Playground.json
BACKLOT=Content/Backlot/Backlot.json
SPHERE=dielectric-2-sphere

mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
A="$OUT/a.json"
B="$OUT/b.json"
cp "$SCENE_FILE" "$A"
cp "$A" "$OUT/a.before.json"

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

# frames_pass [count]: that many frames of the running loop ended
frames_pass() {
    PASS_TO=$(($(port_frame) + ${1:-1}))
    port_rpc wait_frame "{\"frame\":$PASS_TO}" >/dev/null || exit 1
}

scene_path() {
    port_get scene path
}

scene_dirty() {
    port_get scene dirty
}

console_errors() {
    port_get console error
}

# why <verb> <json args>: the error the port answered, empty when it did not
# fail
why() {
    ANSWER=$(curl -s -m 30 -X POST "$PORT_URI" -d "{\"cmd\":\"$1\",\"args\":$2}") || fail "the port answered $1"
    printf '%s' "$ANSWER" | python3 -c '
import json, sys
answer = json.load(sys.stdin)
print("" if answer.get("ok") else answer.get("error"))
'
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

port_use "$PORT"
if port_rpc ping '{}' >/dev/null 2>&1; then
    echo "port $PORT already answers; close what holds it first" >&2
    exit 1
fi
(
    unset CROWY_DEBUG
    CROWY_WINDOW_DISPLAY=1 CROWY_COMMAND_PORT="$PORT" exec "$EXE" "$A"
) >/dev/null 2>&1 &
APP_PID=$!
trap 'app_kill' EXIT
port_wait 120 || exit 1
frames_pass 3

# 1. the scene it was launched on
[ "$(scene_path)" = "$(port_quote "$A")" ] || fail "scene.path is $A after launch (got $(scene_path))"
[ "$(scene_dirty)" = false ] || fail "scene.dirty is false after launch"
ok "scene reports $A, clean"

# 2. nothing changed, so a save writes the same bytes
port_rpc save_scene '{}' >/dev/null || fail "save_scene answered"
cmp -s "$A" "$OUT/a.before.json" || fail "save_scene of an unchanged scene left a.json as it was"
ok "save_scene of an unchanged scene leaves the file as it was"

# 3. open Backlot: the start cut, and the editor's targets back
port_rpc open_scene "{\"path\":\"$BACKLOT\"}" >/dev/null || fail "open_scene $BACKLOT answered"
[ "$(scene_path)" = "\"$BACKLOT\"" ] || fail "scene.path is $BACKLOT (got $(scene_path))"
START=$(python3 - "$BACKLOT" <<'PY'
import json, sys
actors = json.load(open(sys.argv[1]))["actors"]
cameras = [a for a in actors if any(c["type"] == "CameraComponent" for c in a["components"])]
print(json.dumps(min(cameras, key=lambda a: a["id"])["transform"]["position"]))
PY
)
frames_pass 3
SHOWN=$(port_get sceneCamera position) || fail "sceneCamera answered"
python3 - "$START" "$SHOWN" <<'PY' || fail "sceneCamera is at the start cut $START (got $SHOWN)"
import json, sys
want, got = json.loads(sys.argv[1]), json.loads(sys.argv[2])
sys.exit(0 if all(abs(w - g) < 1e-3 for w, g in zip(want, got)) else 1)
PY
ok "sceneCamera holds the start cut $START"
OBJECTS=$(port_rpc list_objects '{}') || fail "list_objects answered"
printf '%s' "$OBJECTS" | python3 -c '
import json, sys
text = sys.stdin.read()
sys.exit(0 if all(json.dumps(name) in text for name in ("editor", "gizmo", "sceneCamera")) else 1)
' || fail "list_objects holds editor, gizmo and sceneCamera ($OBJECTS)"
ok "list_objects holds editor, gizmo and sceneCamera"

# 4. save as: the opened file's bytes, and the path moved
port_rpc save_scene_as "{\"path\":\"$B\",\"overwrite\":true}" >/dev/null || fail "save_scene_as answered"
cmp -s "$B" "$BACKLOT" || fail "save_scene_as wrote Backlot's bytes"
[ "$(scene_path)" = "$(port_quote "$B")" ] || fail "scene.path moved to $B (got $(scene_path))"
ok "save_scene_as writes Backlot's bytes and moves scene.path"

# 5. an edit makes it dirty; open is refused, discard brings the value back
port_rpc open_scene "{\"path\":\"$A\"}" >/dev/null || fail "open_scene $A answered"
frames_pass 3
port_set editor selected "$SPHERE"
[ "$(port_get editor selected)" = "\"$SPHERE\"" ] || fail "$SPHERE selected"
SAVED_AT=$(port_get selection position)
port_set selection position '[7.0, 7.0, 7.0]'
frames_pass 2
[ "$(scene_dirty)" = true ] || fail "a write through selection makes scene.dirty true within two frames"
PATH_BEFORE=$(scene_path)
REFUSED=$(why open_scene "{\"path\":\"$SCENE_FILE\"}")
case "$REFUSED" in
*save_scene*discard*) ;;
*) fail "open_scene of a dirty scene is refused with a reason naming save_scene and discard (got '$REFUSED')" ;;
esac
[ "$(scene_path)" = "$PATH_BEFORE" ] || fail "scene.path stands after the refusal"
[ "$(scene_dirty)" = true ] || fail "the refusal left the scene dirty"
ok "a write through selection is dirty; open_scene is refused: $REFUSED"
port_rpc discard '{}' >/dev/null || fail "discard answered"
frames_pass 3
[ "$(scene_dirty)" = false ] || fail "discard leaves scene.dirty false"
port_set editor selected "$SPHERE"
[ "$(port_get selection position)" = "$SAVED_AT" ] || fail "discard brought $SPHERE back to $SAVED_AT"
port_rpc open_scene "{\"path\":\"$BACKLOT\"}" >/dev/null || fail "open_scene works once discarded"
[ "$(scene_path)" = "\"$BACKLOT\"" ] || fail "scene.path is $BACKLOT after the open"
ok "discard answers, the scene is clean with $SPHERE at $SAVED_AT, open_scene works"

# 6. a missing file: refused, the old document stands, the console says so
PATH_BEFORE=$(scene_path)
ERRORS=$(console_errors)
MISSING=$(why open_scene "{\"path\":\"$OUT/missing.json\"}")
[ -n "$MISSING" ] || fail "open_scene of a missing file fails"
[ "$(scene_path)" = "$PATH_BEFORE" ] || fail "scene.path stands after a failed open"
[ "$(console_errors)" -gt "$ERRORS" ] || fail "the console's error count grew ($ERRORS to $(console_errors))"
ok "open_scene of a missing file fails ($MISSING) and the console counts it"

# 7. a save into a missing directory: refused, nothing moved
port_rpc save_scene_as "{\"path\":\"$B\",\"overwrite\":true}" >/dev/null || fail "save_scene_as answered"
cp "$B" "$OUT/b.before.json"
PATH_BEFORE=$(scene_path)
DIRTY_BEFORE=$(scene_dirty)
LOST=$(why save_scene_as "{\"path\":\"$OUT/nowhere/c.json\"}")
[ -n "$LOST" ] || fail "save_scene_as into a missing directory fails"
[ "$(scene_path)" = "$PATH_BEFORE" ] || fail "scene.path stands after a failed save"
[ "$(scene_dirty)" = "$DIRTY_BEFORE" ] || fail "scene.dirty stands after a failed save"
cmp -s "$B" "$OUT/b.before.json" || fail "the previous file's bytes stand after a failed save"
ok "save_scene_as into a missing directory fails ($LOST); path, dirty and bytes stand"

# 7b. a save over another existing file: refused unless overwrite, then written
printf 'not a scene' > "$OUT/existing.json"
cp "$OUT/existing.json" "$OUT/existing.before.json"
PATH_BEFORE=$(scene_path)
DIRTY_BEFORE=$(scene_dirty)
KEPT=$(why save_scene_as "{\"path\":\"$OUT/existing.json\"}")
case "$KEPT" in
*overwrite*) ;;
*) fail "save_scene_as over an existing file is refused with a reason naming overwrite (got '$KEPT')" ;;
esac
cmp -s "$OUT/existing.json" "$OUT/existing.before.json" || fail "the existing file's bytes stand after the refusal"
[ "$(scene_path)" = "$PATH_BEFORE" ] || fail "scene.path stands after the refused save"
[ "$(scene_dirty)" = "$DIRTY_BEFORE" ] || fail "scene.dirty stands after the refused save"
port_rpc save_scene_as "{\"path\":\"$OUT/existing.json\",\"overwrite\":true}" >/dev/null || fail "save_scene_as with overwrite answered"
cmp -s "$OUT/existing.json" "$BACKLOT" || fail "save_scene_as with overwrite wrote Backlot's bytes"
[ "$(scene_path)" = "$(port_quote "$OUT/existing.json")" ] || fail "scene.path moved to the overwritten file"
port_rpc save_scene '{}' >/dev/null || fail "save_scene to the open path answered without overwrite"
port_rpc open_scene "{\"path\":\"$BACKLOT\"}" >/dev/null || fail "open_scene $BACKLOT answered"
ok "save_scene_as over an existing file is refused ($KEPT), bytes and path stand; overwrite writes it; save_scene never asks"

# 8. a swap right after the frame a capture was submitted in: the old session
# dies while that capture may still be on the GPU
port_rpc hold '{}' >/dev/null || fail "hold answered"
FAILURES=$(port_rpc ping '{}' | port_field captureFailures)
FRAME=$(port_frame)
SNAP="$OUT/swap.bmp"
rm -f "$SNAP"
port_rpc capture_frame "{\"path\":$(port_quote "$SNAP"),\"frame\":$((FRAME + 1))}" >/dev/null || fail "capture_frame answered"
port_rpc step '{}' >/dev/null || fail "step answered"
port_rpc wait_frame "{\"frame\":$((FRAME + 1))}" >/dev/null || fail "the capture's frame ended"
port_rpc open_scene "{\"path\":\"$SCENE_FILE\"}" >"$OUT/swap-open.json" 2>&1 &
OPEN_PID=$!
sleep 1
port_rpc step '{}' >/dev/null || fail "step answered"
wait "$OPEN_PID" || fail "the open_scene after the capture's frame answered"
WAITED=0
while [ "$(port_rpc ping '{}' | port_field capturesPending)" != 0 ]; do
    WAITED=$((WAITED + 1))
    [ "$WAITED" -le 600 ] || fail "the capture is still pending after 30 s"
    sleep 0.05
done
[ -s "$SNAP" ] || fail "the capture was written"
[ "$(port_rpc ping '{}' | port_field captureFailures)" = "$FAILURES" ] || fail "captureFailures stand"
port_rpc run '{}' >/dev/null || fail "run answered"
frames_pass 3
port_rpc list_objects '{}' | grep -q '"editor"' || fail "editor is back on list_objects"
[ "$(scene_path)" = "\"$SCENE_FILE\"" ] || fail "scene.path is $SCENE_FILE after the swap"
ok "a swap right after a capture's frame: written, no failure, editor back"

# 9. the console's clear
port_set console clear true
[ "$(port_get console lines)" = 0 ] || fail "clear empties the console (lines $(port_get console lines))"
[ "$(console_errors)" = 0 ] || fail "clear zeroes the error count"
[ "$(port_get console clear)" = false ] || fail "clear reads back false"
ok "console clear reads zero"
[ "$(port_get console filter)" = '"Trace"' ] || fail "console.filter starts at Trace (got $(port_get console filter))"
port_set console filter Warn
[ "$(port_get console filter)" = '"Warn"' ] || fail "console.filter reads back Warn (got $(port_get console filter))"
port_set console filter Trace
[ "$(port_get console filter)" = '"Trace"' ] || fail "console.filter reads back Trace (got $(port_get console filter))"
ok "console filter round trips"

# 10. quit is refused while dirty, and works once discarded
port_set editor selected "$SPHERE"
port_set selection position '[8.0, 8.0, 8.0]'
frames_pass 2
[ "$(scene_dirty)" = true ] || fail "scene.dirty is true before the quit"
STAYS=$(why quit '{}')
[ -n "$STAYS" ] || fail "quit while dirty is refused"
sleep 1
kill -0 "$APP_PID" 2>/dev/null || fail "the Editor still runs after the refused quit"
port_rpc discard '{}' >/dev/null || fail "discard answered"
frames_pass 3
trap - EXIT
app_stop || fail "$EXE quit by itself and exited 0 once the scene was clean"
ok "quit is refused while dirty ($STAYS) and ends with exit 0 once discarded"

echo "the document ran: $OUT"
