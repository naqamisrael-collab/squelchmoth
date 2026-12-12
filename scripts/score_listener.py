"""Score the Listener note by note against the notes a render was BUILT from.

The renders come from the self-test: run it once with SQUELCH_TEST_KEEP_RENDERS=<dir> and it keeps each gate
render as gate_<id>.wav with gate_<id>.notes.tsv beside it (every note, in seconds). Point SQ_RENDER_DIR at that
folder, build tests/reference_test (scripts/build_reference_test.sh) and run:  python3 scripts/score_listener.py
"""
import sys, os, subprocess, collections
import pathlib
REPO=pathlib.Path(__file__).resolve().parent.parent
NOTES=str(REPO/'tests'/'truth')                              # the notes each render was built from (committed)
T=os.environ.get('SQ_RENDER_DIR','renders')      # the renders themselves (not committed: 14 MB each)
TOL=0.060
def load_truth(rec):
    ev=collections.defaultdict(list)
    here=f'{T}/gate_{rec}.notes.tsv'                  # a render kept with its own notes (held-out records) wins
    for l in open(here if os.path.exists(here) else f'{NOTES}/gate_{rec}.notes.tsv'):
        if l.startswith('#'): continue
        tr,p,s,ln,v=l.rstrip('\n').split('\t'); p=int(p); s=float(s); v=int(v)
        if tr=='Drums':
            k={36:'kick',38:'snare',39:'clap',42:'hat',46:'openhat',37:'rim',49:'crash',56:'perc'}.get(p,'other')
            ev[k].append((s,v))
        elif tr in ('808','Bass'): ev['sub'].append((s,float(ln),p))      # the bass line, whatever the record calls it
    return ev
def match(truth_t, heard_t):
    truth_t=sorted(truth_t); heard_t=sorted(heard_t); used=[False]*len(heard_t); hit=0
    for t in truth_t:
        best=None
        for j,h in enumerate(heard_t):
            if used[j] or abs(h-t)>TOL: continue
            if best is None or abs(h-t)<abs(heard_t[best]-t): best=j
        if best is not None: used[best]=True; hit+=1
    return hit, len(truth_t), used.count(False)
def render_end(rec):
    # the gate bounces bars 1 to 32, so the audio stops there whatever the tempo. Counting notes up to a fixed
    # 57 seconds scored every note written after the bounce as a miss - a fifth of the snare "misses".
    import re
    bpm=float(re.search(r'built\s+([\d.]+)', open(f'{T}/gate_{rec}.txt').read()).group(1))
    return 32*240.0/bpm - 0.05
def run(rec, end=None):
    end = end or render_end(rec)
    os.makedirs(f'{T}/heard',exist_ok=True); out=f'{T}/heard/{rec}.tsv'
    env=dict(os.environ, SQ_FIXTURE='zzz', SQ_A2M_ONLY='1', SQ_A2M_WAV=f'{T}/gate_{rec}.wav', SQ_A2M_OUT=out)
    subprocess.run(['/tmp/spectra_build/reference_test'],env=env,capture_output=True)
    heard=collections.defaultdict(list)
    for l in open(out):
        k,t,ln,m=l.rstrip('\n').split('\t'); heard[k].append((float(t),float(ln),float(m)))
    tr=load_truth(rec); res={}
    kicks=[t for t,v in tr['kick'] if t<end]
    # the backbeat is a snare, a clap or both at once: one event. Ghosts (vel ~38) are scored apart.
    snares=[]
    for t in sorted([t for t,v in tr['snare'] if t<end and v>=60]+[t for t,v in tr['clap'] if t<end]):
        if not snares or t-snares[-1]>0.03: snares.append(t)
    ghosts=[t for t,v in tr['snare'] if t<end and v<60]
    hats=[t for t,v in tr['hat'] if t<end]
    subs=[s for s,ln,p in tr['sub'] if s<end]
    res['kick']=match(kicks,[t for t,_,_ in heard['kick']])
    hs=[t for t,_,_ in heard['snare']]
    h,n,extra=match(snares,hs)
    # heard snares that match a ghost are not false
    g,_,_=match(ghosts,[x for x in hs if all(abs(x-s)>TOL for s in snares)])
    res['snare']=(h,n,extra-g); res['ghost']=(g,len(ghosts),0)
    res['hat']=match(hats,[t for t,_,_ in heard['hat']])
    res['sub']=match(subs,[t for t,_,_ in heard['sub']])
    # an 808 note is RIGHT when its start is within 60 ms and its pitch is the written note (any octave), and
    # close when it is within a semitone of it
    used=set(); right=close=0
    for s0,ln,p in sorted(x for x in tr['sub'] if x[0]<end):
        c=[(abs(h[0]-s0),j) for j,h in enumerate(heard['sub']) if j not in used and abs(h[0]-s0)<=TOL]
        if not c: continue
        j=min(c)[1]; used.add(j); d=(heard['sub'][j][2]-p+6)%12-6
        right+= (round(heard['sub'][j][2])-p)%12==0; close+= abs(d)<=1.0
    res['subpitch']=(right,close)
    return res
if __name__=='__main__':
    recs=sys.argv[1:] or ['drill-uk','garage-2step','phonk-drift','pluggnb','trap-detroit']
    if recs==['heldout']:        # every kept render that is not one of the five the thresholds were chosen on
        import glob
        recs=sorted(os.path.basename(f)[5:-4] for f in glob.glob(f'{T}/gate_*-s*.wav'))
    tot=collections.defaultdict(lambda:[0,0,0])
    print(f"  {'record':13s} " + "".join(f"{k:>24s}" for k in ('kick','snare','hat','sub (808 onsets)')))
    for r in recs:
        res=run(r); cells=[]
        for k in ('kick','snare','hat','sub'):
            h,n,x=res[k]; cells.append(f"{h:3d}/{n:<3d} +{x:<3d} false".rjust(24))
            for i,v in enumerate((h,n,x)): tot[k][i]+=v
        print(f"  {r:13s} "+"".join(cells)+f"   808 pitch right {res['subpitch'][0]} (within a semitone {res['subpitch'][1]})   ghosts {res['ghost'][0]}/{res['ghost'][1]}")
        tot['subpitch'][0]+=res['subpitch'][0]; tot['subpitch'][1]+=res['subpitch'][1]
    print(f"  {'ALL':13s} "+"".join(f"{tot[k][0]:3d}/{tot[k][1]:<3d} +{tot[k][2]:<3d} false".rjust(24) for k in ('kick','snare','hat','sub')))
    print("  "+"   ".join(f"{k}: recall {100*tot[k][0]/max(1,tot[k][1]):.0f}%  precision {100*tot[k][0]/max(1,tot[k][0]+tot[k][2]):.0f}%" for k in ('kick','snare','hat','sub')))
    print(f"  808 notes right in start AND pitch: {tot['subpitch'][0]} of {tot['sub'][1]} ({100*tot['subpitch'][0]/max(1,tot['sub'][1]):.0f}%), within a semitone {tot['subpitch'][1]} ({100*tot['subpitch'][1]/max(1,tot['sub'][1]):.0f}%)")
