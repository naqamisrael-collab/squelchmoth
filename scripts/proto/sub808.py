"""PROTOTYPE, not shipped - a better 808 tracker, measured against the notes actually played.

Run after scripts/score_listener.py (it leaves the Listener's heard kicks in $SQ_RENDER_DIR/heard/).
Three ideas are here, each scored for a note being right in BOTH start (60 ms) and pitch (1 semitone, any octave):

  the shipped run tracker (python copy)          2 %
  + notch the kick's tone, snap starts to kicks  26 %
  read the pitch after each heard kick (ACF)     32-36 %
  the same, by spectrum, kick tone excluded      41 % at 58 % precision
  merged with the run tracker                    41 % at 46 % precision

Why it is not in the engine: the kick-tone estimate (the commonest pitch right after a kick) lands on the 808's OWN
pitch when the kick has no ringing body - on the synthetic reference, and on pluggnb, where it costs ten right notes -
and merged with the run tracker it writes 55 notes for the synthetic's 16, worse than the shipped 48. The next step
is a kick tone that has to DECAY (strong at 10-110 ms, gone by 200-300) before it is believed.
"""
import wave, numpy as np, sys
def load(p):
    w=wave.open(p,'rb'); n=w.getnframes(); sr=w.getframerate(); ch=w.getnchannels(); sw=w.getsampwidth()
    raw=w.readframes(n)
    if sw==3:
        a=np.frombuffer(raw,dtype=np.uint8).reshape(-1,3).astype(np.int32)
        v=(a[:,0]|(a[:,1]<<8)|(a[:,2]<<16)); v=np.where(v>=1<<23, v-(1<<24), v).astype(np.float64)/(1<<23)
    else: v=np.frombuffer(raw,dtype='<i2').astype(np.float64)/32768
    return v.reshape(-1,ch).mean(axis=1), sr
import os, subprocess, shutil
import numpy as np, collections, sys
from scipy import signal
T=os.environ.get('SQ_RENDER_DIR','renders'); SR=22050.0
hz2m=lambda h: 69+12*np.log2(h/440.0); m2hz=lambda m: 440.0*2**((m-69)/12)
def frames_pitch(s, win=2048, step=512, lo=27.5, hi=110.0):
    minLag=int(SR/hi); maxLag=int(SR/25.0); lowest=int(SR/lo)
    n=(len(s)-win-maxLag)//step; out=np.zeros(n); rms=np.zeros(n)
    for k in range(n):
        p=k*step; a=s[p:p+win:2]; rms[k]=np.sqrt(np.mean(s[p:p+win]**2))
    rmax=rms.max()
    for k in range(n):
        if rms[k]<0.12*rmax: continue
        p=k*step; a=s[p:p+win:2]; na=np.dot(a,a)
        acv=np.zeros(maxLag+2)
        for lag in range(minLag,maxLag+1):
            b=s[p+lag:p+lag+win:2]; acv[lag]=np.dot(a,b)/np.sqrt(na*np.dot(b,b)+1e-12)
        best=acv.max(); bl=int(acv.argmax())
        for lag in range(minLag+1,maxLag):
            if acv[lag]>=0.9*best and acv[lag]>=acv[lag-1] and acv[lag]>=acv[lag+1]: bl=lag; break
        if best>0.6 and 0<bl<=lowest: out[k]=hz2m(SR/bl)
    return out, step/SR
def runs_of(m, minlen=4):
    med=m.copy()
    for i in range(1,len(m)-1):
        if m[i-1]>0 and m[i]>0 and m[i+1]>0: med[i]=np.median(m[i-1:i+2])
    R=[]; i=0
    while i<len(med):
        if med[i]<=0: i+=1; continue
        j=i
        while j+1<len(med) and med[j+1]>0 and abs(med[j+1]-med[i])<0.6: j+=1
        if j-i+1>=minlen: R.append([i,j,float(np.median(med[i:j+1]))])
        i=j+1
    return R
def analyse(rec, notch=True, snap=True, minlen=4, verbose=False):
    x,sr=load(f'{T}/gate_{rec}.wav'); x=signal.resample_poly(x,1,2)
    b,a=signal.butter(2,120/(SR/2)); s=signal.lfilter(b,a,signal.lfilter(b,a,x))
    kicks=[float(l.split('\t')[1]) for l in open(f'{T}/heard/{rec}.tsv') if l.startswith('kick')]
    m,dt=frames_pitch(s); kt=None
    if notch:
        # the kick's own tone: the commonest pitch in the frames 40-160 ms after a heard kick
        h=collections.Counter()
        for t in kicks:
            for k in range(int((t+0.04)/dt), int((t+0.16)/dt)+1):
                if 0<=k<len(m) and m[k]>0: h[round(m[k]*2)/2]+=1
        if h:
            kt,c=h.most_common(1)[0]; tot=sum(h.values())
            if c/tot>=0.30:
                bn,an=signal.iirnotch(m2hz(kt)/(SR/2), 4.0); s2=signal.lfilter(bn,an,s); m,dt=frames_pitch(s2)
            else: kt=None
    R=runs_of(m,minlen); notes=[]
    for i,j,p in R:
        st=i*dt; 
        if snap:
            c=[k for k in kicks if -0.20<=k-st<=0.03]
            if c: st=max(c)
        notes.append((st,(j-i+1)*dt,p))
    return notes, kt
def score(rec, notes, tol_lo=-0.06, tol_hi=0.06):
    truth=[(float(s),float(ln),int(p)) for tr,p,s,ln,v in (l.rstrip('\n').split('\t') for l in open(f'{T}/gate_{rec}.notes.tsv') if l.startswith('808')) if float(s)<57]
    used=[False]*len(notes); both=0
    for s,ln,p in truth:
        c=[j for j,h in enumerate(notes) if not used[j] and tol_lo<=h[0]-s<=tol_hi and abs(((h[2]-p)+6)%12-6)<=1.0]
        if c: used[c[0]]=True; both+=1
    return both,len(truth),used.count(False)

NF=1<<16
def peaks(seg):
    n=len(seg); F=np.abs(np.fft.rfft((seg-seg.mean())*np.hanning(n),NF)); fr=np.fft.rfftfreq(NF,1/SR)
    m=(fr>=28)&(fr<=175); A=F[m]; f=fr[m]; out=[]
    for i in range(1,len(A)-1):
        if A[i]>A[i-1] and A[i]>=A[i+1]: out.append((A[i],f[i]))
    out.sort(reverse=True); return out, np.median(A)
def spectral(rec, t0=0.03, tmax=0.45, excl=1.2, prom=6.0, sub_ratio=0.5, onsets='kick'):
    x,sr=load(f'{T}/gate_{rec}.wav'); x=signal.resample_poly(x,1,2)
    b,a=signal.butter(2,220/(SR/2)); s=signal.lfilter(b,a,x)
    kicks=sorted(float(l.split('\t')[1]) for l in open(f'{T}/heard/{rec}.tsv') if l.startswith('kick'))
    # kick tone: strongest peak in the first 110 ms after each kick; commonest within +-1 semitone
    first=[]
    for t in kicks:
        pk,med=peaks(s[int((t+0.01)*SR):int((t+0.12)*SR)])
        if pk: first.append(hz2m(pk[0][1]))
    kt=None
    if first:
        first=np.array(first); best=(0,None)
        for c in np.arange(24,48,0.25):
            k=np.sum(np.abs(first-c)<=1.0)
            if k>best[0]: best=(k,c)
        if best[0]/len(first)>=0.35: kt=float(np.median(first[np.abs(first-best[1])<=1.0]))
    notes=[]
    for i,t in enumerate(kicks):
        nxt=kicks[i+1] if i+1<len(kicks) else t+1
        a0=int((t+t0)*SR); a1=int(min(nxt-0.01,t+tmax)*SR)
        if a1-a0<int(0.08*SR): continue
        pk,med=peaks(s[a0:a1])
        pk=[(A,f) for A,f in pk if kt is None or abs(hz2m(f)-kt)>excl]
        if not pk or pk[0][0]<prom*med: continue
        A,f=pk[0]
        # the fundamental: a strong peak an octave below wins
        for A2,f2 in pk[1:6]:
            if abs(hz2m(f2)-(hz2m(f)-12))<=0.7 and A2>=sub_ratio*A: f=f2; break
        notes.append((t,(a1-a0)/SR,hz2m(f)))
    return notes,kt

def merged(rec, **kw):
    K,kt=spectral(rec,**kw)
    R=[tuple(map(float,l.split('\t')[1:])) for l in open(f'{T}/heard/{rec}.tsv') if l.startswith('sub')]   # start,len,midi
    kicks=sorted(float(l.split('\t')[1]) for l in open(f'{T}/heard/{rec}.tsv') if l.startswith('kick'))
    keep=[]
    for st,ln,p in R:
        nearK=any(-0.05<=st-k<=0.20 for k in kicks)
        if kt is not None and abs(p-kt)<=1.2 and nearK and ln<0.35: continue      # a kick's tail, not a note
        keep.append([st,ln,p])
    out=[list(n) for n in keep]
    for t,ln,p in K:
        near=[n for n in out if abs(n[0]-t)<=0.12 or (0<=n[0]-t<=0.22)]
        if near:
            n=near[0]; n[1]=max(0.05,n[1]+(n[0]-t)); n[0]=t
            if abs(((n[2]-p)+6)%12-6)>1.0: n[2]=p
            continue
        held=[n for n in out if n[0]<t-0.12 and n[0]+n[1]>t+0.05 and abs(n[2]-p)<=1.0]
        if held: continue
        out.append([t,ln,p])
    return [tuple(n) for n in sorted(out)], kt
if __name__=='__main__':
    recs=['drill-uk','garage-2step','phonk-drift','pluggnb','trap-detroit']
    tot=[0,0,0]; cells=[]
    for r in recs:
        notes,kt=merged(r); hh,n,x=score(r,notes); cells.append(f"{r[:5]} {hh}/{n}+{x}")
        for i,v in enumerate((hh,n,x)): tot[i]+=v
    print(f"  merged with the run tracker: {tot[0]}/{tot[1]} = {100*tot[0]/tot[1]:.0f}%, {tot[2]} false ({100*tot[0]/max(1,tot[0]+tot[2]):.0f}% precise) | "+"  ".join(cells))
    # the synthetic: 16 held notes
    if not os.path.exists(f'{T}/gate_synthetic.wav'): shutil.copy(os.environ.get('SQ_SYNTH_WAV','/tmp/sqm_selftest_reference.wav'), f'{T}/gate_synthetic.wav')
    subprocess.run(['/tmp/spectra_build/reference_test'],env=dict(os.environ,SQ_FIXTURE='zzz',SQ_A2M_WAV=f'{T}/gate_synthetic.wav',SQ_A2M_OUT=f'{T}/heard/synthetic.tsv'),capture_output=True)
    notes,kt=merged('synthetic'); K,_=spectral('synthetic')
    R=[l for l in open(f'{T}/heard/synthetic.tsv') if l.startswith('sub')]
    print(f"  synthetic (16 notes played, held through the kicks): shipped writes {len(R)}, merged writes {len(notes)}; kick tone {kt}; kick-anchored readings {len(K)}")
