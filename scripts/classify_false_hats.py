import sys,os,collections,subprocess
D=os.environ.get('RD','renders')
tot=collections.Counter()
for rec in sys.argv[1:]:
    out=f'{D}/heard/{rec}.tsv'
    subprocess.run(['/tmp/spectra_build/reference_test'],env=dict(os.environ,SQ_FIXTURE='zzz',SQ_A2M_ONLY='1',SQ_A2M_WAV=f'{D}/gate_{rec}.wav',SQ_A2M_OUT=out),capture_output=True)
    H=[(float(l.split('\t')[1]),l.rstrip('\n').split('\t')[3]) for l in open(out) if l.startswith('hat')]
    ev=[]
    for l in open(f'{D}/gate_{rec}.notes.tsv'):
        if l.startswith('#'): continue
        tr,p,s,ln,v=l.rstrip('\n').split('\t'); ev.append((float(s),tr if tr!='Drums' else {36:'kick',38:'snare',39:'clap',42:'HAT',46:'openhat',49:'crash'}.get(int(p),'drum'+p)))
    end=max(t for t,_ in H)+0.1
    hats=sorted(t for t,k in ev if k=='HAT' and t<end); used=set(); c=collections.Counter(); pos=collections.Counter()
    for t,between in sorted(H):
        j=min(range(len(hats)),key=lambda i:abs(hats[i]-t)) if hats else None
        if j is not None and abs(hats[j]-t)<=0.06 and j not in used: used.add(j); continue
        near=sorted(set(k for s,k in ev if abs(s-t)<=0.04 and k!='HAT'))
        lab='+'.join(near) if near else 'NOTHING within 40 ms'
        c[lab]+=1; tot[lab]+=1
    print(rec,'false',sum(c.values()),dict(c.most_common(7)))
print('TOTAL',sum(tot.values()),tot.most_common(12))
