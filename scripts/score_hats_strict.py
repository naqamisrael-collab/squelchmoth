import sys,re,collections,os,subprocess
import pathlib
R=os.environ.get('SQ_RENDER_DIR','renders'); N=str(pathlib.Path(__file__).resolve().parent.parent/'tests'/'truth'); TOL=0.030
tot=collections.Counter(); per=os.environ.get('PER')
for rec in sys.argv[1:]:
    bpm=float(re.search(r'built\s+([\d.]+)',open(f'{R}/gate_{rec}.txt').read()).group(1)); end=32*240/bpm-0.05
    out=f'{R}/heard/{rec}.tsv'; os.makedirs(f'{R}/heard',exist_ok=True)
    subprocess.run(['/tmp/spectra_build/reference_test'],env=dict(os.environ,SQ_FIXTURE='zzz',SQ_A2M_ONLY='1',SQ_A2M_WAV=f'{R}/gate_{rec}.wav',SQ_A2M_OUT=out),capture_output=True)
    tf=f'{R}/gate_{rec}.notes.tsv'; tf=tf if os.path.exists(tf) else f'{N}/gate_{rec}.notes.tsv'
    truth=sorted(float(l.split('\t')[2]) for l in open(tf) if not l.startswith('#') and l.split('\t')[0]=='Drums' and int(l.split('\t')[1]) in (42,46) and float(l.split('\t')[2])<end)
    hs=[l.rstrip('\n').split('\t') for l in open(out) if l.startswith('hat')]
    heard=sorted((float(h[1]),h[3].strip()=='1') for h in hs); used=[False]*len(heard); hit=0
    for t in truth:
        best=None
        for j,(h,_) in enumerate(heard):
            if used[j] or abs(h-t)>TOL: continue
            if best is None or abs(h-t)<abs(heard[best][0]-t): best=j
        if best is not None: used[best]=True; hit+=1
    fx=sum(1 for j,(h,e) in enumerate(heard) if e and not used[j]); fo=sum(1 for j,(h,e) in enumerate(heard) if (not e) and not used[j]); ex=sum(1 for h,e in heard if e)
    tot['truth']+=len(truth); tot['hit']+=hit; tot['extras']+=ex; tot['false_extras']+=fx; tot['false_onstep']+=fo
    if per: print(f"{rec:20s} {hit:4d}/{len(truth):<4d} extras {ex:3d} false extras {fx:3d} false on-step {fo:3d}")
print('ALL', dict(tot))
