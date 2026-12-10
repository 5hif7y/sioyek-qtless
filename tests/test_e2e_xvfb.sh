#!/usr/bin/env bash
set -euo pipefail

BIN="${1:-./build/sioyek}"
PDF="${2:-./tutorial.pdf}"

if [ ! -x "$BIN" ]; then
  echo "ERROR: binary not found: $BIN" >&2
  exit 1
fi

# 1. Verify zero Qt runtime dependencies
QT_LIBS=$(ldd "$BIN" | grep -ci qt || true)
if [ "$QT_LIBS" -ne 0 ]; then
  echo "FAIL: binary links against $QT_LIBS Qt libraries" >&2
  ldd "$BIN" | grep -i qt >&2
  exit 1
fi
echo "[PASS] 0 Qt libraries linked"

# 2. Verify CLI --help works cleanly
HELP_OUT=$("$BIN" --help)
echo "$HELP_OUT" | grep -q -- "--new-window"
echo "[PASS] --help prints CLI options"

# 3. Headless GUI E2E test under Xvfb (if Xvfb + xdotool are available)
if ! command -v Xvfb >/dev/null 2>&1 || ! command -v xdotool >/dev/null 2>&1; then
  echo "[SKIP] Xvfb/xdotool not installed; skipping GUI E2E"
  exit 0
fi

TMP_HOME=$(mktemp -d /tmp/sioyek_e2e_home.XXXXXX)
DISPLAY_NUM=98
Xvfb :$DISPLAY_NUM -screen 0 1024x768x24 >/tmp/sioyek_e2e_xvfb.log 2>&1 &
XVFB_PID=$!
cleanup() {
  kill "$XVFB_PID" 2>/dev/null || true
  rm -rf "$TMP_HOME" /tmp/sioyek_e2e_xvfb.log /tmp/sioyek_e2e.out /tmp/sioyek_e2e.err
}
trap cleanup EXIT
sleep 1

HOME="$TMP_HOME" XDG_RUNTIME_DIR="$TMP_HOME" DISPLAY=":$DISPLAY_NUM" LIBGL_ALWAYS_SOFTWARE=1 \
  "$BIN" "$PDF" >/tmp/sioyek_e2e.out 2>/tmp/sioyek_e2e.err &
APP_PID=$!
sleep 3

if ! kill -0 "$APP_PID" 2>/dev/null; then
  echo "FAIL: sioyek exited prematurely on startup" >&2
  cat /tmp/sioyek_e2e.err >&2
  exit 1
fi

# Drive real interactive sequences: scroll, TOC ('t' previously crashed with SIGSEGV!),
# command selector (':'), Vim chord hints ('g'), and clean exit.
DISPLAY=":$DISPLAY_NUM" xdotool key --delay 200 \
  Down Down t Escape colon z o o m Escape g Escape
sleep 2

if ! kill -0 "$APP_PID" 2>/dev/null; then
  wait "$APP_PID" || rc=$?
  echo "FAIL: sioyek crashed during interactive key sequence (exit=${rc:-unknown})" >&2
  cat /tmp/sioyek_e2e.err >&2
  exit 1
fi
echo "[PASS] interactive sequence (Down, TOC 't', CommandSelector ':', hints 'g') survived with 0 crashes"

# Close cleanly via window close / quit shortcut (q)
DISPLAY=":$DISPLAY_NUM" xdotool key --delay 150 q
sleep 2
if kill -0 "$APP_PID" 2>/dev/null; then
  kill -TERM "$APP_PID" 2>/dev/null || true
fi
wait "$APP_PID" 2>/dev/null || true

# Check auto.config if generated: must NEVER contain unsubstituted %1 / %2
if [ -f "$TMP_HOME/.local/share/sioyek/auto.config" ]; then
  if grep -qE '%[1-9]' "$TMP_HOME/.local/share/sioyek/auto.config"; then
    echo "FAIL: auto.config contains unsubstituted %1/%2 placeholders!" >&2
    cat "$TMP_HOME/.local/share/sioyek/auto.config" >&2
    exit 1
  fi
  echo "[PASS] auto.config persisted without placeholder corruption"
fi

echo "ALL E2E TESTS PASSED"
