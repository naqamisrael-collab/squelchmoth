#!/bin/bash
# One soak run on a Mac. $1 = plain | scribble | gmalloc, the rest goes to soak_ci.py. Needs $APP. Writes into out/.
MODE="$1"; shift
SUP="$HOME/Library/Application Support/Squelchmoth"
BIN="$APP/Contents/MacOS/Squelchmoth"
pkill -x Squelchmoth 2>/dev/null; sleep 2
rm -f "$SUP/local-link.txt" "$SUP/running.flag" "$SUP/Last crash report.txt" "$HOME/Library/Squelchmoth/local-link.txt"
case "$MODE" in
  plain)    "$BIN" > "out/app-$MODE.log" 2>&1 & ;;
  scribble) MallocScribble=1 MallocPreScribble=1 MallocCheckHeapStart=1 MallocCheckHeapEach=2000 MallocCheckHeapAbort=1 MallocErrorAbort=1 "$BIN" > "out/app-$MODE.log" 2>&1 & ;;
  gmalloc)  DYLD_INSERT_LIBRARIES=/usr/lib/libgmalloc.dylib MALLOC_PROTECT_BEFORE=0 MALLOC_FILL_SPACE=1 "$BIN" > "out/app-$MODE.log" 2>&1 & ;;
esac
sleep 20
screencapture -x "out/screen-$MODE-start.png" 2>/dev/null || true
python3 tests/soak/soak_ci.py "$@" > "out/soak-$MODE.log" 2>&1
code=$?
echo "soak exit code: $code" >> "out/soak-$MODE.log"
tail -25 "out/soak-$MODE.log"
screencapture -x "out/screen-$MODE-end.png" 2>/dev/null || true
sleep 3
ls -la "$SUP" 2>/dev/null | head -30 >> "out/soak-$MODE.log"
[ -f "$SUP/Last crash report.txt" ] && cp "$SUP/Last crash report.txt" "out/crash-report-$MODE.txt"
pkill -x Squelchmoth 2>/dev/null; sleep 3; pkill -9 -x Squelchmoth 2>/dev/null
sleep 8
n=0
for f in $(ls -t "$HOME/Library/Logs/DiagnosticReports/"Squelchmoth* 2>/dev/null | head -3); do n=$((n+1)); head -c 200000 "$f" > "out/system-crash-$MODE-$n.txt"; rm -f "$f"; done
head -c 400000 "out/app-$MODE.log" > "out/app-$MODE.head.log"; tail -c 200000 "out/app-$MODE.log" > "out/app-$MODE.tail.log"; rm -f "out/app-$MODE.log"
exit 0
