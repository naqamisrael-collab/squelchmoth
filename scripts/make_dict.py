#!/usr/bin/env python3
"""Pack the CMU Pronouncing Dictionary for Sylph: Resources/voice/sqdict.bin.gz.

  python3 scripts/make_dict.py <path to cmudict.dict>

Layout before gzip: uint32 count, count x uint32 offsets (from the start of the blob), then for each word, sorted by
bytes: the word in lower case, a zero, one byte per sound (the SqTract::Ph number in the low six bits; on a vowel 0x40 = main stress, 0x80 = lesser stress), 0xFF. First pronunciation only.
An unstressed AH is the neutral vowel (AX). The dictionary's licence is in docs/legal/THIRD-PARTY-NOTICES.txt."""
import sys, struct, gzip, re
PH = "AA AE AH AO AW AY EH ER EY IH IY OW OY UH UW AX B CH D DH F G HH JH K L M N NG P R S SH T TH V W Y Z ZH".split()
IDX = {p: i for i, p in enumerate(PH)}
words = {}
for line in open(sys.argv[1], encoding="latin-1"):
    line = line.split("#")[0].strip()
    if not line: continue
    w, *ph = line.split()
    if "(" in w: continue                                   # an alternative: the first one stands
    w = w.lower()
    if not re.fullmatch(r"[a-z'.-]+", w): continue
    out = []
    for p in ph:
        m = re.fullmatch(r"([A-Z]+)([0-2]?)", p)
        base, stress = m.group(1), m.group(2)
        v = IDX["AX"] if base == "AH" and stress == "0" else IDX[base]
        out.append(v | (0x40 if stress == "1" else 0x80 if stress == "2" else 0))        # 2.29: the stress rides in the top two bits of a vowel
    words.setdefault(w, bytes(out))
keys = sorted(words, key=lambda s: s.encode())
body = bytearray(); offs = []
head = 4 + 4 * len(keys)
for k in keys:
    offs.append(head + len(body)); body += k.encode() + b"\0" + words[k] + b"\xff"
blob = struct.pack("<I", len(keys)) + b"".join(struct.pack("<I", o) for o in offs) + bytes(body)
with gzip.GzipFile("Resources/voice/sqdict.bin.gz", "wb", compresslevel=9, mtime=0) as f: f.write(blob)
print(len(keys), "words,", len(blob), "bytes,", "gzip", __import__("os").path.getsize("Resources/voice/sqdict.bin.gz"))
