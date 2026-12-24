# Every sample of the recorded library, measured again: is its map (pitch_keycenter, tune) the pitch it really sounds?
# The builder's autocorrelation took a fifth or a second for the fundamental on a few samples; this reads each one with
# a harmonic sum around the note its file is named for, and rewrites the map where it is wrong. usage: retune.py [write]
import re,subprocess,numpy as np,glob,os,sys
SR=44100; WRITE=len(sys.argv)>1 and sys.argv[1]=='write'
def read(p):
    raw=subprocess.run(['ffmpeg','-v','error','-i',p,'-ac','1','-ar',str(SR),'-f','f32le','-'],capture_output=True).stdout
    return np.frombuffer(raw,dtype=np.float32)
def cents(x,midi,span=90):
    a=int(0.08*SR); seg=x[a:a+int(0.7*SR)]
    if len(seg)<4096: seg=x[:max(4096,len(x))]
    seg=seg-seg.mean(); S=np.abs(np.fft.rfft(seg*np.hanning(len(seg)),1<<19)); fr0=SR/(1<<19); L=np.log1p(S/(S.max()+1e-12)*200)
    exp=440*2**((midi-69)/12); best=(-1,0)
    for c in np.arange(-span,span+0.5,1.0):
        f=exp*2**(c/1200); sc=0
        for h,w in ((1,1.0),(2,0.8),(3,0.6),(4,0.4),(5,0.3)):
            i=f*h/fr0
            if i<len(L)-1: sc+=w*L[int(round(i))]
        if sc>best[0]: best=(sc,c)
    return best[1],best[0]
changed=0
for sfz in sorted(glob.glob('*.sfz')):
    out=[]; rep=[]
    for line in open(sfz).read().split('\n'):
        m=re.search(r'sample=(\S+)\s.*pitch_keycenter=(-?\d+) tune=(-?\d+)',line)
        if not m: out.append(line); continue
        smp,kc,tune=m.group(1),int(m.group(2)),int(m.group(3)); N=int(re.search(r'_(\d{3})_',smp).group(1))
        x=read(smp); c,score=cents(x,N)
        # is the named note believable? compare the harmonic sum there with the best within a fourth either side
        wide=max(cents(x,N+k,50)[1] for k in (-7,-5,-2,2,5,7))
        implied=(kc-N)*100-tune            # what the map says the sample's pitch is, cents from the named note
        new_tune=int(round(-c))
        if abs(implied-c)>6:
            rep.append(f"   {smp}: map says {implied:+d} cents from its name, measured {c:+.0f} (confidence {score/wide:.2f}) -> keycenter {N} tune {new_tune:+d}")
            if score>=wide*0.98:
                line=re.sub(r'pitch_keycenter=-?\d+ tune=-?\d+',f'pitch_keycenter={N} tune={new_tune}',line); changed+=1
            else: rep[-1]+='   (NOT changed: the named note is not the strongest reading)'
        out.append(line)
    print(sfz, len(rep),'regions off'); print('\n'.join(rep))
    if WRITE: open(sfz,'w').write('\n'.join(out))
print('changed',changed, '(written)' if WRITE else '(dry run)')
