#!/usr/bin/env python3
# Session-switch soak, driven through the program's own local link (the same tools Claude uses).
# Builds a session of third-party plug-ins, a plain one and a built beat, then opens them in turn during playback.
# usage: soak_ci.py <rounds> [--beat] [--slow]      exit 0 = the program is still running at the end, 3 = it went away
import glob, json, os, re, subprocess, sys, time, urllib.request

ROUNDS = int(sys.argv[1]) if len(sys.argv) > 1 else 8
BEAT = '--beat' in sys.argv
SLOW = 8 if '--slow' in sys.argv else 1
DEADLINE = 60 * next((int(x.split('=')[1]) for x in sys.argv if x.startswith('--minutes=')), 40)
import threading
def _watchdog():
    time.sleep(DEADLINE); print('RESULT: OUT OF TIME after %d minutes (alive: %s)' % (DEADLINE // 60, alive()), flush=True); os._exit(6)
threading.Thread(target=_watchdog, daemon=True).start()
HOME = os.path.expanduser('~')
LINKS = [HOME + '/Library/Application Support/Squelchmoth/local-link.txt', HOME + '/Library/Squelchmoth/local-link.txt', HOME + '/.config/Squelchmoth/local-link.txt']

def alive():
    return subprocess.run(['pgrep', '-x', 'Squelchmoth'], capture_output=True).stdout.strip() != b''

def find_url(wait):
    end = time.time() + wait
    while time.time() < end:
        for f in LINKS:
            if os.path.exists(f):
                m = re.search(r'http://127\.0\.0\.1:[0-9]*/mcp/[A-Za-z0-9_-]*', open(f).read())
                if m: return m.group(0)
        if not alive(): return None
        time.sleep(2)
    return None

URL = find_url(900 if SLOW > 1 else 240)
if URL is None:
    print('NO LINK: the program did not come up (alive: %s)' % alive()); sys.exit(4)
print('link found', flush=True)

def raw(name, args=None, timeout=600):
    req = urllib.request.Request(URL, data=json.dumps({"jsonrpc": "2.0", "id": 1, "method": "tools/call", "params": {"name": name, "arguments": args or {}}}).encode(),
                                 headers={"Content-Type": "application/json", "Accept": "application/json, text/event-stream"})
    try:
        r = urllib.request.urlopen(req, timeout=timeout * SLOW).read().decode('utf-8', 'replace')
        if r.lstrip().startswith('event:') or r.lstrip().startswith('data:'):
            r = [l[5:].strip() for l in r.splitlines() if l.startswith('data:')][-1]
        j = json.loads(r)
        return j.get('result', {}).get('content', [{}])[0].get('text', '') or json.dumps(j)[:300]
    except Exception as e:
        return '!! ' + repr(e)[:200]

def call(name, args=None, show=110):
    t = raw(name, args)
    while t.startswith('STILL WORKING'):
        time.sleep(15); t = raw('last_result')
    if show: print('%-18s -> %s' % (name, t[:show].replace('\n', ' ').replace('\r', '')), flush=True)
    return t

print(call('licence', {}, 90))
eng = call('playback_engine', {}, 0)
try:
    e = json.loads(eng); devs = e.get('available_devices', [])
    print('audio device: %s (%s), available: %s' % (e.get('device'), e.get('device_type'), devs), flush=True)
    for want in ('BlackHole 2ch', 'PulseAudio Sound Server'):
        if want in devs and e.get('device') != want:
            call('playback_engine', {"device": want, "buffer_size": 1024}, 100); break
except Exception as ex:
    print('playback_engine unreadable:', eng[:200])

call('scan_plugins', {}, 120)
listing = {}
for i in range(int(90 * SLOW)):
    time.sleep(10)
    t = raw('list_plugins', {"category": "thirdparty"})
    try: listing = json.loads(t)
    except Exception: listing = {}
    st = str(listing.get('scan_status', ''))
    if 'finished' in st or 'idle' in st or (i > 3 and 'scan' not in st.lower()): break
plugs = listing.get('plugins', [])
print('scan: %s; %d third-party plug-ins' % (listing.get('scan_status'), len(plugs)), flush=True)
for p in plugs[:80]: print('   %s | %s | %s | %s' % (p.get('name'), p.get('maker'), p.get('format'), p.get('kind')))

BAD = ('Net', 'RoundTrip', 'Deferred', 'FilePlayer', 'Scheduled', 'Speech', 'Varispeed', 'Pitch', 'Mixer', 'Spatial', 'Merger', 'Splitter', 'Converter', 'glBars', 'ProM', 'HAL', 'Voice', 'Sound Isolation')
ok = [p for p in plugs if not any(b.lower() in str(p.get('name', '')).lower() for b in BAD)]
inst = [p['name'] for p in ok if p.get('kind') == 'instrument'][:2]
pref = ['AUMatrixReverb', 'AUDelay', 'AUGraphicEQ', 'AUDynamicsProcessor', 'AUPeakLimiter', 'AUDistortion', 'AUReverb2', 'AUParametricEQ', 'AUFilter', 'AULowpass']
eff_all = [p['name'] for p in ok if p.get('kind') == 'effect']
eff = [n for n in pref if n in eff_all] + [n for n in eff_all if n not in pref]
eff = eff[:5]
print('instruments used: %s; effects used: %s' % (inst, eff), flush=True)
if not inst and not eff:
    print('NO THIRD-PARTY PLUG-INS FOUND - nothing to test'); sys.exit(5)

TAG = time.strftime('%H%M%S')
PLAIN, TP, BEATS = 'Soak plain ' + TAG, 'Soak third party ' + TAG, 'Soak beat ' + TAG
two = lambda a, b: [{"pitch": a, "start_beat": 0, "length_beats": 2, "velocity": 100}, {"pitch": b, "start_beat": 2, "length_beats": 2, "velocity": 100}]
call('new_session', {"name": PLAIN})
call('add_track', {"kind": "instrument", "instrument": "Mothsynth", "name": "Lead"})
call('create_midi_clip', {"track": "Lead", "start_bar": 1, "bars": 2, "notes": two(60, 64)}, 60)
call('save_session', {})
call('new_session', {"name": TP})
tracks = []
for k, n in enumerate(inst):
    nm = 'TP inst %d' % (k + 1)
    call('add_track', {"kind": "instrument", "instrument": n, "name": nm}, 160); tracks.append(nm)
    call('create_midi_clip', {"track": nm, "start_bar": 1, "bars": 2, "notes": two(60 - 12 * k, 67 - 12 * k)}, 60)
if not tracks:
    call('add_track', {"kind": "instrument", "instrument": "Mothsynth", "name": "TP inst 1"}); tracks.append('TP inst 1')
    call('create_midi_clip', {"track": "TP inst 1", "start_bar": 1, "bars": 2, "notes": two(60, 67)}, 60)
for k, n in enumerate(eff):
    call('insert_plugin', {"track": 'master' if k == 4 else tracks[k % len(tracks)], "plugin": n}, 140)
call('save_session', {})
names = [TP, PLAIN]
if BEAT:
    call('new_session', {"name": BEATS})
    call('build_beat', {"style": "pain rap", "seed": 7, "write": True, "bars": 24, "listen": False}, 90)
    call('save_session', {}); names = [TP, BEATS, TP, PLAIN]

gone = None
for i in range(ROUNDS):
    for j, nm in enumerate(names):
        if not alive(): gone = (i, nm); break
        t = call('open_session', {"name": nm}, 80)
        call('transport', {"action": "play_from_start"}, 0); time.sleep(3 if nm != PLAIN else 1.5)
        if nm == TP and eff and i % 3 == 1 and j == 0:
            call('open_plugin_window', {"track": tracks[0], "plugin": eff[0]}, 60)
    if gone: break
    if i % 3 == 0: print('round %d: %s' % (i + 1, raw('system_usage', {})[:150].replace('\n', ' ')), flush=True); raw('support_report', {})
time.sleep(2)
if gone or not alive():
    print('RESULT: THE PROGRAM WENT AWAY (round %s, opening %s)' % ((gone[0] + 1, gone[1]) if gone else ('end', '-'))); sys.exit(3)
print('RESULT: still running after %d rounds (%d session switches)' % (ROUNDS, ROUNDS * len(names)))
print(call('crash_recovery', {"action": "status"}, 400))
sys.exit(0)
