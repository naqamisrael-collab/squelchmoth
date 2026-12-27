#!/usr/bin/env python3
"""Rapid session switching against a RUNNING Squelchmoth, through its local link.

The check that found the 2.70.8 fault (a meter left on a closing session's measurer): run it against a build made
with -fsanitize=address and it stops at the first write to freed memory. Run it before every release.

  python3 tests/soak/rapid_switch.py [switches=70] [seed=7] [third-party session name]

It makes two beats, then opens sessions in random order, starts playback on most of them, reads the meters on half,
and waits 0 to 3 seconds between switches. Exit code 0 = the program is still up and answered every call.
"""
import json, os, random, re, subprocess, sys, time, urllib.request

LINK = os.path.expanduser('~/Library/Application Support/Squelchmoth/local-link.txt') if sys.platform == 'darwin' \
       else os.path.expanduser('~/.config/Squelchmoth/local-link.txt')
URL = re.search(r'http://127\.0\.0\.1:[0-9]*/mcp/[A-Za-z0-9_-]*', open(LINK).read()).group(0)

def call(name, args=None, timeout=400):
    req = urllib.request.Request(URL, data=json.dumps({"jsonrpc": "2.0", "id": 1, "method": "tools/call",
                                 "params": {"name": name, "arguments": args or {}}}).encode(),
                                 headers={"Content-Type": "application/json", "Accept": "application/json, text/event-stream"})
    raw = urllib.request.urlopen(req, timeout=timeout).read().decode('utf-8', 'replace')
    if raw.lstrip().startswith(('event:', 'data:')):
        raw = [l[5:].strip() for l in raw.splitlines() if l.startswith('data:')][-1]
    r = json.loads(raw)
    return r.get('result', {}).get('content', [{}])[0].get('text', '') or json.dumps(r)[:200]

def done(t, limit=600):
    t0 = time.time()
    while t.startswith('STILL WORKING'):
        if time.time() - t0 > limit:
            print('HUNG:\n' + t[:4000], flush=True); sys.exit(4)
        time.sleep(10); t = call('last_result')
    return t

def alive():
    return subprocess.run(['pgrep', '-x', 'Squelchmoth'], capture_output=True).stdout.strip() != b''

n = int(sys.argv[1]) if len(sys.argv) > 1 else 70
random.seed(int(sys.argv[2]) if len(sys.argv) > 2 else 7)
tag = time.strftime('%H%M%S'); a, b = 'Rapid A ' + tag, 'Rapid B ' + tag
names = [a, b] + ([sys.argv[3]] if len(sys.argv) > 3 else [])
call('playback_engine', {"host_processors": 2})
call('new_session', {"name": a}); done(call('build_beat', {"style": "pain rap", "seed": 7, "write": True, "listen": False, "bars": 16})); call('save_session')
call('new_session', {"name": b}); done(call('build_beat', {"style": "laid back", "seed": 2, "listen": False, "bars": 16})); call('save_session')
cur = None
for i in range(n):
    if not alive():
        print('THE PROGRAM IS GONE at switch', i, flush=True); sys.exit(3)
    cur = random.choice([x for x in names if x != cur])
    try:
        done(call('open_session', {"name": cur}, timeout=120))
        if random.random() < 0.6: call('transport', {"action": "play", "start_bar": random.choice([1, 3, 5])})
        if random.random() < 0.5: call('get_meters')
    except Exception as e:
        print('switch', i, 'failed:', repr(e)[:200], flush=True); sys.exit(3 if not alive() else 5)
    time.sleep(random.choice([0, 0, 0.3, 1, 3]))
print('%d switches, the program is up' % n if alive() else 'THE PROGRAM IS GONE', flush=True)
sys.exit(0 if alive() else 3)
