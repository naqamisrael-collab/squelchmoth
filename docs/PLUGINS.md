# Squelchmoth built-in plugin suite

Squelchmoth ships **the Signature bundle (123 instruments and processors - 27 of them instruments)**, the complete
AirWindows collection (186 effects), 27 drum sound kits and **Cut Lab**, the audio editor. Everything is included,
loads with no extra licence, and can be inserted by name from the Mix window or by Claude (`insert_plugin`).
Names below are exactly what you type.

## The Squelchmoth Signature bundle (123)

Every Signature plugin has its own editor (artwork behind the panel, a live display made for the job), factory
presets and full control from Claude.

| Signature plugin | What it is |
| --- | --- |
| **Mothsynth** | Four-oscillator analogue-style synth: saw/square/sine/noise, resonant filter, two envelopes, LFO, unison |
| **Chrysalis Sampler** | Multi-zone key-mapped sampler for your own sounds |
| **Hive Drums** | The beat-maker drum machine: 27 kits, twelve pads, the Beat Lab channel rack |
| **Moth 808** | 808 bass: punch, click, harmonics, sub, 4x-oversampled drive (tube / tape / hard / fold), tone, glides on overlapping notes (12 presets) |
| **Blossom 2** | Physical-model strings: two coupled waveguide strings per voice, pluck / hammer / bow, material pad, 7 bodies, sympathetic strings, 32 voices (41 presets) |
| **Mothsynth 2** | The flagship analogue-style synth: 3 oscillators + sub + noise, dual filters, 3 envelopes, 2 LFOs, mod matrix, unison, FX (43 presets) |
| **Venom** | Modern trap / drill / dance synth with trance gate, dual filters, mod matrix (44 presets) |
| **Sim Moth** | Simple 3-oscillator analogue synth (40 presets) |
| **Mini Moth** | One-screen ultra-light synth (40 presets) |
| **Mote** (new in 1.14) | The one-oscillator synth: a shape that sweeps sine, triangle, saw and square (width narrows it to a pulse, band-limited at every point), sub one or two octaves down, coloured noise, drive that keeps the level, a filter with six types and three slopes, filter and amp envelopes with exact times, an LFO with fade-in, poly / mono / legato, glide, unison to 8, HD (2x), an 8-slot matrix; L / R meters (29 presets) |
| **Mirrorwing** (new in 1.14) | The flagship synth: four oscillators (morphing shape, width, wavefold, octave / semi / fine, level, pan, unison up to 8 each with detune and spread, FM from the oscillator before, hard sync to osc 1, phase, route to filter 1 / 2 / both), coloured noise, two filters (seven types, three slopes) in series or parallel, four DAHDSR envelopes, four LFOs (six shapes, synced or free, retrigger, fade-in), a 16-slot matrix you fill by dragging a source onto any knob (rings on the knob show the reach), four macros, chorus / delay / reverb, poly / mono / legato, glide, HD; L / R meters (29 presets) |
| **Thump** | Kick drum synth: sweep, click, body, sub, oversampled drive (40 presets) |
| **Dial 10** | Two-operator FM synth in sixteen knobs (42 presets) |
| **Hive Pads** | 64-pad layered sampler with choke groups, Load Kit and slice-to-pads (41 presets) |
| **Rack Channel** | Channel Settings as a MIDI plug-in: polyphony, cut groups, arpeggiator, echo, tracking, layer |
| **Hexwing** | Six-operator FM / RM / subtractive hybrid: per-operator wave, ratio, level, feedback and envelope, 8 algorithms, filter after the operators, 2 LFOs, mod matrix, unison, FX (44 presets) |
| **Toxin FM** | Six-operator FM with a 16-step pitch / gate / accent / slide sequencer, ladder filter, drive and delay (40 presets) |
| **Lantern** | Vintage polysynth: two drifting oscillators, self-oscillating ladder, ensemble, three eras, 8-voice vintage mode (40 presets) |
| **Lantern Exo** | The vintage synth re-imagined: morphing wavetables plus analogue oscillators, dual filters, 32 voices, mod matrix, drift, FX (40 presets) |
| **Larva Bass** | Acid bass: saw / square, diode-style ladder, accent and slide, drive, 16-step sequencer (40 presets) |
| **Sylph** | A singer made from a modelled throat, mouth and nose: type the words and each note sings the next syllable; size from child to bass, air, effort, breath, fry, late vibrato (50 presets) **Flow (2.28):** one held note runs through the words on the tempo grid, a syllable to a step (1/4 to 1/32, triplets, a gate for short syllables), keeping each word's closing consonant - chants, a rapped line on one pitch, stutters; eight Flow presets. **Word stress and Speak (2.29):** every syllable knows its stress (from the dictionary, or digits in a spelling) and where its phrase ends (punctuation). Flow Accent lifts and fills the stressed syllables. Speak: each note says the next whole phrase at speaking lengths, the pitch falling through it, then stops; six Speak presets. **2.31:** begin the words with `es:` and they are read as Spanish, by rule (written accents and Spanish stress included); a word in CAPITALS or between *stars* is leaned on; in Speak a phrase ending in ? rises. |
| **Swarm Choir** | A choir of modelled singers: up to sixteen at once, one to four on a note, six sections, each singer a different size, timing, tuning and vibrato; sings typed words, a chord on one syllable (44 presets) **Harmony (2.25):** one played note sings the chord in the key you set - octaves, third above or below, sixth below, triad above or below, seventh, fifths, or four parts (the played note on top, two parts and a bass under it); ten One Finger presets. **2.31:** Harmony also in Dorian, Mixolydian and Harmonic Minor. |
| **Mimic** | Mouth drums and creatures from a modelled mouth: sixteen beatbox sounds on the usual drum notes and eight creatures from C4, tune / decay / level / pan per pad, close-microphone chain, no latency (44 presets) **Beats (2.27):** WRITE A BEAT puts four bars of one of seventeen written patterns on the track as an ordinary MIDI clip - Boom Bap, Trap, Trap Half-Time, Drill, Jersey Club, House, Garage 2-Step, Drum And Bass, Reggaeton, Afrobeats, Dancehall, Funk, Rock, Slow Jam, Lo-Fi, Phonk, Beatbox Showcase - with a fill every fourth bar; Claude: `mimic` action `beat`. **2.31:** STEP GRID on the face - the bar under the playhead as sixteen steps for ten pads, click to put a hit or take it off, written straight into the track's clip. Hears a beat back from audio (Claude: `mimic` action `from_audio`): kicks, snares, closed and open hats from a recording of one sound at a time. |
| **Thorn Bass** | Electric bass model: plucked string, pick and pickup position, neck / bridge blend, amp, slap, palm mute, fret noise (40 presets) |
| **Carapace** | 16-sound drum synth: membrane, metal, noise, wood and tom models plus the classic two-oscillator engine per sound, choke groups (40 presets) |
| **Live Drum Synth** | Twelve acoustic-leaning kit pieces with pitch, decay, tone, snap and room each, played live from pads (41 presets) |
| **Drum Pad Model** | One physically-modelled drum per instance, keytracked across the keyboard (40 presets) |
| **Thump Live** | Kick synth with drawable pitch, amp and distortion envelopes and a built-in 16-step pattern (41 presets) |
| **Chrysalis 2** | The keyed multi-zone sampler: key / velocity zones, round-robin, loops with crossfade, ADSR, filter, SFZ and SF2 import (54 factory sounds) |
| **Chrysalis SF** | SoundFont (SF2) and SFZ bank player (54 factory sounds, delivered as real SoundFont banks) |
| **Mandible** | Two-deck slicer: transient or grid slicing, slices on keys, per-slice pitch / reverse / level / filter / decay, stretch to tempo, dump to piano roll (51 factory loops) |
| **Mandible Lite** | The quick slicer: drop a loop, pick the resolution, play the slices from C1 (51 factory loops) |
| **Pollen** | The preset-pack instrument: 11 packs on the wavetable + analogue engine, four named macros per sound (163 presets) |
| **Moth Tune** | The flagship vocal tuner. Live engine (under 1 ms) or Studio engine (exact formants); Retune Speed, Humanize, Flex Tune, Classic/Modern, Vibrato Keep, natural vibrato, create vibrato, formant + throat, transpose, MIDI target notes, Auto-Key, 4 harmony voices, and the Graph editor for note-by-note correction |
| **Moth Tune FX 2** | Creative tuning: 24 editable Motion patterns (Hard, Soft or Legato; step, glide, scale steps, latch, hold) plus a six-slot X/Y rack of 21 modules, each slot with its own trigger - see 1.11 below |
| **Apex Dynamics** | Compressor, expander, gate, ducker and upward compressor: lookahead, negative ratios, Smart detection, key filter and key input |
| **Apex Limiter** | True-peak limiter with lookahead and Character, a full BS.1770-4 loudness meter (integrated / short-term / momentary, LRA, true peak) and one-click loudness targets |
| **Apex Multiband** | Up to six bands, minimum or linear phase, flip, solo, auto gain, live spectrum with draggable crossovers |
| **Apex Sub** | Pitch-tracked sub-octave and fifth from any source range or MIDI, six drive types, filters |
| **Apex Triad** | Three-band maximiser: per-band threshold, knee, attack, release and gain with the envelope view, lookahead ceiling (16 presets) |
| **Pulse EQ** | Passive program EQ: the boost-and-cut low end (fitted to the hardware response), bandwidth high boost, high attenuation, peak-dip-peak mid section, tube stage |
| **Silk Ladder** | Four- or two-pole ladder low-pass with envelope follower, resonance and drive |
| **Summit Limiter** (Mastering Suite, new in 1.14) | The flagship true-peak limiter: 10 algorithms (Transparent, Punch, Dense, Smooth, Aggressive, Wide, Bus, Safe, Modern, Clipper), input, ceiling in dBTP, release, lookahead to 10 ms, transient and release linking (by the algorithm or by hand), a band-limit guard and a safety stage so the ceiling holds between samples, gain stage oversampled to 32x, DC filter, TPDF dither (16 / 20 / 24 bit) with gentle or strong noise shaping, unity audition, listen to what's removed; level history and a BS.1770-4 loudness panel (integrated, momentary, short-term, range, true-peak max) against a target; 24 presets |
| **Apex Multiband 2** (Mastering Suite, new in 1.14) | Multiband dynamics: up to six bands; minimum phase (the bands sum to an all-pass, no latency) or linear phase (the bands sum back to the input exactly, about 48 ms latency); per band compress, compress up, expand or expand up, threshold, ratio, range, knee, attack, release, gain, a stereo place (stereo / left / right / mid / side), a side-chain key, solo and bypass; lookahead to 20 ms; five detectors; a live in / out spectrum with every band's gain change drawn as it happens, draggable crossovers and the selected band's transfer curve; 28 presets. The original Apex Multiband stays for older sessions |
| **Sibyl De-Ess** (Vocal Suite, new in 1.14) | De-esser: relative detection (the s measured against the whole voice, so a whisper and a shout are treated alike) or absolute; split (a clean minimum-phase bell across the band - exactly the input when idle) or wide; Track mode that follows the loudest s inside the band; threshold, range, knee, release, lookahead to 15 ms; linked / mid / side; side-chain key; listen to the detection or to exactly what is removed; a live view of the band and the cut, and a scrolling sibilance trace with a draggable threshold; 24 presets |
| **Portcullis Gate** (Mastering Suite, new in 1.14) | Gate / expander / ducker: separate open and close thresholds (hysteresis, so decays never chatter), range, attack, hold and release with linear / smooth / punchy curves, lookahead to 10 ms, a key from the input, the side-chain or MIDI notes (with velocity), a 12 dB/oct key high-pass and low-pass you can listen to, and flip to hear only what it removes; a scrolling gate history where the gate is drawn as iron bars, draggable thresholds, a transfer curve and a portcullis that rises and falls; 24 presets |
| **Kiln** (Color & Space, new in 1.14) | Multiband saturation on the Cinder engine: up to six bands that sum back flat when nothing is driven, each with its own model of the ten, drive, bias, dynamics, mix and output; oversampling to 16x (minimum or linear phase); an LFO (sine / triangle / square / random) and an envelope follower routed by a four-slot matrix to any band's drive or mix, or the global mix; the furnace view shows the heat each band is adding; 26 presets |
| **Spindle Delay** (Color & Space, new in 1.14) | Delay: digital, tape, analog and diffuse characters; normal, ping-pong and cross routing; times up to 4 s, free or synced (dotted and triplet too), left and right linked or apart; filters, drive, wow, flutter and diffusion inside the feedback loop (every repeat gets darker, thinner, wobblier); feedback to 110 % held in check by the drive; tape-style gliding or clean cross-faded time changes; ducking, freeze, width; an echo trail that shows every repeat before you hear it and a reel that turns at the delay's speed; 26 presets |
| **Fissure Filter** (Color & Space, new in 1.14) | Filter: four filters (low-pass, high-pass, band-pass, notch, peak, comb, vowel) at 12 / 24 / 48 dB/oct (Butterworth: exactly -3 dB at the cutoff), each with resonance, drive, gain, pan and mix; routing serial, parallel, two pairs or mid / side; two LFOs (sine / triangle / saw / square / random, free or synced) and an envelope follower through an eight-slot matrix to any cutoff (in octaves), resonance or mix; draggable filter nodes on the real response, the swept range lit; IN / OUT meters; 28 presets |
| **Duet Filter** (core, new in 1.14) | Two filters (seven types, 12 / 24 / 48 dB/oct, Butterworth: exactly -3 dB at the cutoff) routed serial, parallel, stereo (one per side) or mid / side; link filter 2 to filter 1 at an interval; one LFO with a depth per filter and a stereo phase that pulls left and right apart; an envelope follower from the input or a sidechain; both real curves and the combined curve drawn, nodes you drag; IN / OUT meters; 26 presets |
| **Speck Filter** (core, new in 1.14) | The quick filter: one filter (seven types, three slopes) with resonance, drive and gain, an envelope follower (input or sidechain, its level shown in dB) and an LFO with stereo phase; the real curve, the swept range and the live cutoff; IN / OUT meters; 25 presets |
| **Atrium Verb** (Color & Space, new in 1.14) | The flagship algorithmic reverb: a 16-line feedback network with modulated, cubic-interpolated delays and lossless mixing; 12 spaces (Concert Hall, Plate, Grand Hall, Chamber, Studio Room, Booth, Cathedral, Ambience, Vintage Digital, Bloom, Dark Space, Gate); decay 0.1-30 s held within a few percent of the setting, with separate low and high decay multipliers and crossovers; size, predelay to 500 ms or synced to the tempo, diffusion, character (motion), width to 200 %, early / late balance, freeze, ducking keyed by the dry signal, 24 dB/oct low and high cut; a reflection timeline and a draggable decay-by-frequency landscape; 30 presets |
| **Torque Comp** (Mastering Suite, new in 1.14) | The flagship compressor: 14 styles (Clean, Punch, Glue, Opto, Variable Mu, FET, Bus, Vocal, Mastering, Leveler, Upward, Pump, Smash, Transparent Peak), threshold, ratio to 100:1, knee to 72 dB, range, attack, release (or auto), hold, lookahead to 20 ms, stereo link, Mid / Side routing (mid only, side only, mid to side, side to mid), a 6-band key EQ, internal / external / MIDI / tempo keys, listen to the key, oversampled colour (warm, bright, iron, or the style's own) before or after the gain stage up to 32x, auto threshold, auto gain, mix to 200 % (above 100 % deepens the gain reduction); history, transfer curve, IN / GR / OUT and momentary loudness; 32 presets |
| **Spectra EQ** (Mastering Suite, new in 1.14) | The flagship EQ: 24 bands; bell, notch, low / high shelf, low / high cut (6-96 dB/oct and brickwall), band pass, tilt shelf, flat tilt, all pass; curves matched to analog with no top-end cramping; Zero Latency, Natural and Linear phase; every band on Stereo, Left, Right, Mid or Side; dynamic bands (threshold, range up or down, attack, release, own band or external key); live analyser (pre / post / key, freeze); auto gain; 36 presets |
| **Prism EQ** | Four-band parametric with shelves (presets: Flat, Vocal Presence, Kick Shape) |
| **Scalpel** | Surgical single-band filter/peak with smooth interpolation |
| **Lantern Tilt** | One-knob tilt EQ |
| **Antenna Air** | High-frequency sheen without harshness |
| **Deep Sub** | Sub-harmonic synth and bass shaper |
| **Veil Filter** | Resonant low/high-pass with automatable cutoff |
| **Capacitor** | Analogue-modelled HP/LP with character |
| **Larva Filter** | Eight filter stages in series, parallel or 4+4, each with its own type, resonance, LFO, envelope follower and share of the 16-step sequencer (26 presets) |
| **Opto Leveler** | Optical leveling amp: program-dependent two-stage release, compress or limit, HF emphasis, tube stage, real VU meter |
| **Cocoon Compressor** | Versatile compressor/limiter with sidechain (Vocal Smooth, Drum Punch) |
| **Moth Press** | One-knob "pressure" compressor (Gentle, Slam) |
| **Pupa Buss Comp** | Smooth interleaved buss compressor (Mix Glue) |
| **Vari-Mu Tube** | Variable-mu tube compressor model |
| **Clamp Limiter** | Transparent brickwall clipper/limiter (Master Loud) |
| **Veil Gate** | Gate with tone-shaping release |
| **Hush De-Ess** | Zero-latency de-esser |
| **Snap Transient** | Transient designer |
| **Pop Knock** | Explosive drum compressor |
| **Ember Tape** | Full tape machine: head bump, flutter, softness, bias (Mix Bus Tape, Drum Smash) |
| **Scorch Drive** | Overdrive with highpass and tone (Warm Grit, Fuzz) |
| **Lumen Channel** | Console channel stage - one per track |
| **Lumen Buss** | Console summing stage for busses and the master |
| **Ashen Desk** | Desk saturation with slew and power-sag modelling |
| **Furnace Density** | Thickening saturation |
| **Triode Glow** | Single-ended triode tube stage |
| **Vinyl Press** | Cutting-lathe emulation |
| **Grit Bits** | Bit and sample-rate reduction |
| **Aurora Verb** | Eight-line FDN reverb: 8 room types, early reflections, three-band decay, modulation, ducking, freeze, width |
| **Oil Can Delay** | Electrostatic oil-can echo: wobbling delay, sustain, tone, drive; echo or doubler |
| **Bucket Brigade** | Analog bucket-brigade delay: darkening repeats, compander drive, filtered feedback, modulation |
| **Nebula Verb** | Lush algorithmic reverb (Vocal Plate, Big Hall, Tight Room) |
| **Cavern IR** | Convolution reverb - load any impulse response |
| **Pocket Spaces** | Chamber, spring, tiled, stretch reverbs |
| **Starfield** | Granular-style shimmer ambience |
| **Dust Delay** | Tempo-synced stereo delay (1/8 Dotted, Slapback) |
| **Echo Wing** | Tape echo with wow, flutter and saturating feedback |
| **Halo Ring** | Ring modulator with sine or square LFO, drive and mix |
| **Twelve Phase** | Four- to twelve-stage phaser with resonance and stereo spread |
| **Time Weaver** | Time and volume slicer: 32 steps over two bars, 36 time slots (half-time, stutter, reverse, tape stop, scratch) and 36 volume slots (gates, pumps), MIDI picks the slot (26 presets) |
| **Flutter Chorus** | Classic stereo chorus |
| **Swarm Ensemble** | Multi-voice ensemble thickener |
| **Phase Moth** | Sweeping analogue phaser |
| **Quiver Tremolo** | Tube-style tremolo |
| **Helix Pitch** | Real-time pitch shifter |
| **Double Wing ADT** | Automatic double tracking |
| **Wingspan** | Stereo widener with mono-safe low end |
| **Mono Maker** | Mono below a crossover |
| **Dither Dust** | Mastering dither with noise-shaping |
| **Trim Gain** | Ultra-clean gain trim |
| **MIDI Shaper** | Transpose, velocity scale, channel remap |

## 1.11 "Color & Voice" (37 plug-ins, 3,360 factory presets)

Every 1.11 plug-in has its own Higgsfield-painted face with a live display, presets that each leave the material they
were made for at the level it came in (+-1 dB, measured by the app's own preset audit), and full control from Claude
(`studio_fx`, `vocal_fx`, `hive_rack` and `moth_tune_fx`). The shared engines underneath: Wing Mod (LFO, rhythm,
envelope, random, step and ADSR modulation with a key input), Analog Style (seven oversampled drive voicings), the
nonlinear core (1-16x oversampling, ten saturation models) and the voice core (pitch, voicing, formants and the
harmonic / noise split, shared by the Voice family).

### Color & Space pack (16)

| Plug-in | What it is | Presets |
| --- | --- | --- |
| **Cinder** | Ten-model saturation: tape preamp to diode fuzz, oversampled to 16x with anti-aliased curves, Model Blend, Bias, Dynamics, Mid/Side, ducked drive, Delta and a live harmonic readout | 140 |
| **Wingbeat Echo** | The 36-style echo: tape, tube, spring, bucket, oil can, radios and digital racks; Single, Dual, Ping-Pong and 32-tap Rhythm, up to 30 s, ducking, freeze and a live tap map | 160 |
| **Foil Plate** | Plate reverb: seven plates from steel to gold foil, four audible input stages, decay per band, auto-decay that shortens or lengthens (or follows a key), freeze | 120 |
| **Radiant** | Two-stage tube mixer colour: 60s mixer, 50s broadcast pre or tube line amp, Baxandall bass / treble, Mic / Line, noise floor, heat VU, Mid/Side | 90 |
| **Maw** | The crushing podium limiter: Crush, Crunch, Darkness, Mix, 1.3 ms attack, a release that stretches as it saturates, external key with HPF, GR history | 110 |
| **Vellum EQ** | Seventies broadcast-console EQ: shelf or very-low-bell low, six-step mid whose Q narrows as it rises, a second sweepable mid, gentle low-pass or very-high-bell high, Stepped detents, Mid/Side and L/R, oversampled Drive | 80 |
| **Tremor** | Tremolo to a full gate: LFO or a 16-step rhythm with per-step depth, nine shapes, Feel, Groove, Accent, Env / Gate dynamics with a key input, audio-rate Rate Mod, stereo phase, harmonic split-band mode, Analog Style and Mix | 100 |
| **Orbit Pan** | Auto-pan in seven modes (LFO, Rhythm Step, Rhythm Shape, Ping-Pong, Random, Random Step and Circle with depth and Haas cues), +-105 deg offset, 210 deg width, audio trigger with a 1-16 divider, binaural mode, pan laws and Mix | 90 |
| **Mirror Shift** | Micro-pitch widener: five styles (two classic micro-shifts, a wandering rack pitch-delay, Tape ADT and Prism), Detune and Delay in %, a Focus crossover, ducked width and a mono-compatibility meter | 60 |
| **Shutter Delay** | Late-70s digital rack delay: Multiply 1/2/4/8x halves the clock each step (12 / 6 / 3 / 1.5 kHz bandwidth), 8- or 12-bit companding colour, two lines to 10 s, six algorithms, LFO to 256 Hz, Freeze and a Smooth or Glitch time change | 100 |
| **Shard** | Granular reverse pitch echo: splices up to 8 s, reversed by chance, pitched +-48 st by a Vintage or Clean engine, spray, density, Recycle in three modes, scale-quantised pitch, Gate / Duck with a key and a two-LFO + envelope modulation matrix | 220 |
| **Murmuration** | Tap-cloud space: up to 2048 taps over 10 ms to 90 s, an X/Y or drawn envelope, Texture from echoes to wash, Warp, evolving Color, Shimmer, Blur, Grain, loop or spectral Freeze and an Infinite tail | 120 |
| **Masquerade** | Voice changer: Pitch and Formant +-24 st on Moth Tune's engine, Transpose, Quantize to the key, Robot and MIDI (held notes become chords), Cinder-family drive, stereo in, Live (under 1 ms) or Studio engine | 100 |
| **Larva Filter 2** | Eight-stage multi-filter: transistor and diode ladders, Sallen-Key and state-variable models per stage, series / parallel / 4+4, LP / HP / BP / notch, Wing Mod (LFO, rhythm steps, envelope follower, ADSR on audio or MIDI), Analog drive pre or post | 150 |
| **Twelve Phase 2** | Phaser workstation: 2 to 24 allpass stages, 72 styles from twelve classic phaser families, through-zero, resonance around or inside the chain, Wing Mod, stereo phase, Analog drive | 130 |
| **Hive Rack** | Effects rack: eight slots for any Signature effect, serial or two parallel lanes, Recycle feedback around the whole rack, eight macros and 200 factory chains | 200 |

### Vocal Suite: the Voice family (15 new in 1.11, with Moth Tune and Double Wing ADT)

| Plug-in | What it is | Presets |
| --- | --- | --- |
| **Moth Tune FX 2** | Creative tuning: editable Motion patterns (Hard, Soft or Legato) plus a six-slot X/Y effects rack of 21 modules — Mutate, Duet, Vocode, Talkbox, Octaver, Stutter, EQ, Phaser, Flanger, Auto-Pan, Fuzz and more — each slot with its own trigger | 140 |
| **Moth Key** | Key, scale and tempo from audio — live input, a track or a file — with key changes over time written to the session for every Moth Tune | - |
| **Siren Comp** | Vocal compressor: FET (4 / 8 / 12 / 20 / All), two Opto cells and Modern, single or dual series, warm, GR per stage, pitch-filter duck, Assist you can audition, Punch with ceiling | 110 |
| **Siren EQ** | Vocal EQ: six bands that are fixed, locked to the singer's pitch (any harmonic) or dynamic; HP / LP 6-24 dB/oct, Air to 40 kHz, Tilt, Vocal Learning you hear before you apply | 100 |
| **Hush De-Ess 2** | De-esser with separate Hard (T, K, Ch) and Soft (S, Sh, Z) detection, split-band reduction only, Link, Solo, Assist and a detection history | 60 |
| **Siren Verb** | Vocal reverb: seven algorithms (Hall, Plate, Room, Chamber, Spring, Ambience, Shimmer), pre-verb Pitch / Throat / Tube / De-Ess / Reverse, a pitch-tracked Auto-EQ that keeps the singer's notes out of the tail, compressor, gate, ducking, mono or ping-pong echo, Assist and Dice | 140 |
| **Mic Closet** | Microphone modelling: 45 response archetypes (condensers, dynamics, ribbons, devices, originals), source-to-target conversion, distance and proximity, polar pattern, low cut, pad, colour and self-noise | 80 |
| **Larynx** | Vocal-tract modeller: the voice's own tract and source separated, then a new glottis (hard / soft, pulse width, breathiness) and tract (length, 8-point shape) — stereo, level matched, guarded against whistling | 60 |
| **Exhale** | Breathiness control: the voice split into its harmonic tone and its breath, the breath set from none to +12 dB with its own tone, consonants protected, the tone untouched | 30 |
| **Hive Choir** | Harmony and choir: four voices by interval, scale step, MIDI chord or MIDI omni, each with Throat, level, pan, vibrato and its own choir of 1-32 singers with pitch, time and timbre variation — true stereo | 120 |
| **Double Wing 2** | Auto-doubler: 1-4 doubles with pitch, timing and timbre variation, spread, and vibrato that can be added only where the singer holds a straight note | 60 |
| **Mutant** | Extreme voice designer: pitch and Throat +-24 st, a ring modulator that follows the singer, tempo-synced Alienization and grain stutter, Analog drive | 60 |
| **Vox Moth** | Vocoder: 20 voicings, 4-64 bands, four filter shapes, Stretch and Slide, band shift and level curve, Smear, sibilance and noise, an 8-voice two-oscillator carrier played by MIDI or by the voice through a built-in tuner, or a key input; ring, drive, chorus, X/Y pad | 140 |
| **Talk Wing** | Talk box: a voice on the key input shapes this track's instrument (or the other way round) — formants and level transferred, formant shift, precision, articulation, sibilance, gate, tube colour; with no key the voice drives a built-in buzz | 40 |
| **Clean Room** | Vocal cleaner under one knob: hum (50 / 60 Hz found automatically) and buzz, hiss, noise (tracked or learned), room and clicks, artefact guard, residual listen, Studio and Live engines | 40 |
| **Sirenwing** (new in 2.23) | The vocal chain in one plug-in. Eight stages in mixing order - Clean, Tune, De-Ess, Tone, Dynamics, Colour, Doubles, Space - each a full Vocal Suite processor with one of its presets (click a stage to open it, its switch to turn it off, right-click to change what is in it). 169 styles in 17 banks set all eight at once (Melodic Rap, Trap And Street, Drill, Rap No Tune, R&B, Pop, Afrobeats, Latin, Dancehall And Reggae, Rock And Emo, Country And Folk, Gospel And Soul, Backing, Ad-Libs And Throws, Effects And Characters, Fix It, Natural); the song's key stays on the tuner when the style changes. LISTEN measures the take on the track - level of the loud lines, peak, loud-to-quiet range, brightness, noise floor, hum, room, ess, low end, pops - and changes nothing. FIT sets Input so loud lines reach -18 dBFS, picks the clean-up, moves the de-esser range, low cut, air and compressor threshold by fixed written rules, and lists every change with the number behind it. UNDO brings the last chain back. MATCH (2.24) compares the take, after the chain, with a reference vocal you choose - long-term tone in 24 third-octave bands over the sung parts - and equalises the difference at the end of the chain, never more than 9 dB, with an amount control and the curve drawn in dB; it matches tone only, not the voice, tuning, dynamics or space. Stages from packs a copy does not own are shown locked and passed through. Claude: `sirenwing` **2.31:** Match can compare one part of each file (a chorus with a chorus), and can take only the centre of a stereo reference when it is a full mix. |

### Lite versions (in the Demo and in Squelchmoth itself)

Wingbeat Jr. and Foil Plate Lite are in the free Demo; Radiant Pre, Maw Lite, Mirror Shift Lite and Shutter Lite are
in Squelchmoth (core).

| Plug-in | What it is | Presets |
| --- | --- | --- |
| **Wingbeat Jr.** | The quick echo: eight styles, Normal / Wide / Ping-Pong, glide or stretch when the time changes | 60 |
| **Foil Plate Lite** | The steel plate in four knobs: Decay, Low Cut, Mod, Mix | 30 |
| **Radiant Pre** | Tube mic preamp colour: one hot stage, a Bias switch for choppy breakup, a vintage noise floor | 40 |
| **Maw Lite** | Crush and Crunch: instant room-mic attitude | 30 |
| **Mirror Shift Lite** | Instant width: three styles and one Amount knob | 20 |
| **Shutter Lite** | The digital rack delay in four knobs: Time, Multiply, Feedback, Mix | 30 |


## The instruments (1.8 "Rack" and 1.8.1)

Every Squelchmoth instrument is its own product: its own faceplate (Higgsfield-rendered artwork behind the panel, no
two alike), 40+ factory presets filed by category, an 8-slot mod matrix, four macros, Eco / HD quality, and every
parameter reachable by name from Claude (`instrument parameters` / `instrument set`). They all load from the Channel
Rack's **+** menu, the Beat page Browser, Track > New, or `rack add`. All of them are in tune (A4 = 440 Hz, measured by
the self-test), use no CPU while silent, and save their state with the session.

| Instrument | What it is | Presets | CPU class |
| --- | --- | --- | --- |
| **Mothsynth 2** | The flagship analogue-style synth: 3 anti-aliased oscillators (7 waves, PWM, hard sync, ring, FM) + sub (3 waves) + noise, two filters (ladder / SVF / comb; series, parallel or split routing), 3 ADSR envelopes, 2 synced LFOs, unison up to 8 with detune + spread, glide, drive (tube / tape / hard / fold), chorus, delay, reverb, width, 4 macros, 8-slot mod matrix | 43 (Bass, Lead, Pad, Keys, Pluck, Arp, FX, Classic) | Medium (HD: 2x oversampled) |
| **Venom** | The modern trap / drill / dance synth: 2 oscillators + sub + noise + ring + FM, two filters, 3 envelopes, 2 LFOs, unison, glide, drive, **trance gate** (rate, depth, 8 patterns), chorus / delay / reverb, 4 macros, mod matrix. "Trap" and "Drill" banks | 44 (Bass, Lead, Pluck, Pad, Keys, Gate, FX) | Medium |
| **Sim Moth** | The simple analogue synth: 3 oscillators, one filter with its own envelope, amp envelope, one LFO (pitch / cutoff / width), glide, chorus - a whole simple synth on one panel | 40 | Light |
| **Mini Moth** | The one-screen synth for 50-channel beats on an old Intel Mac: wave, sub, cutoff, resonance, filter env, ADSR, LFO vibrato, glide, chorus. Under 1% of a core per voice in Eco | 40 | Ultra-light |
| **Thump** | The kick synth: pitch sweep (amount, time, curve), click (level, tone), body harmonic (ratio, decay), sub layer, 4x oversampled drive (tube / tape / hard / fold), tone, wave, velocity. 808, 909, trap, techno, drill and foley kicks | 40 (808, 909, Trap, Techno, Drill, FX) | Light |
| **Dial 10** | The simple 2-operator FM synth: ratio, level, feedback, mod envelope, amp envelope, vibrato, octave / fine, velocity > mod, key > bright, carrier wave. Electric pianos, bells, basses and plucks in sixteen knobs | 42 (Keys, Bell, Bass, Pluck, Pad, Lead, FX) | Ultra-light |
| **Blossom 2** | Physical-model strings: two coupled waveguide strings per voice with pluck / hammer / bow exciters, the Material pad (nylon, gut, steel, glass, wood), 7 bodies (guitar, violin, cello, koto, kalimba, piano, glass), sympathetic strings, vibrato, chorus, delay, reverb; 32 voices. New in 1.8: koto, shamisen, harp, sitar, pizzicato, zither and "ethereal" banks | 41 (Plucked, Bowed, Struck, World, Pad, FX, Classic) | Medium |
| **Hive Pads** | The pad sampler: 64 pads in 4 banks, up to 8 layers per pad (velocity / round-robin / random / crossfade), per-pad tune, fine, gain, pan, attack / hold / decay, filter, reverse, one-shot, choke groups, Load Kit (all 27 Hive kits), Load Sample, **Slice loop to pads**, drag-in files, pad names on the piano-roll keys. Also the engine behind every Sample Channel in the rack | 41 (kits, layered and sliced setups) | Light |
| **Rack Channel** | Channel Settings as a MIDI plug-in at slot 0 of every rack channel: Mod X / Mod Y, pitch, velocity scale, max polyphony, mono / legato / porta + slide time, gate, time shift, velocity and key tracking to pan / cut / mod, cut group / cut by / cut self, **arpeggiator** (up, down, up-down, up-down x2, random, as played; time, gate, range, repeat, chord), **echo** (count, time, feedback, pan, ping-pong, pitch, cut), layer mode | - | None |
| **Moth 808** | 808 bass: punch, click, harmonics, sub, 4x-oversampled drive, tone, slides on overlapping notes | 12 | Light |
| **Mothsynth** | The original four-oscillator synth (kept for old sessions; Mothsynth 2 supersedes it) | 17 | Light |
| **Chrysalis Sampler** | Multi-zone key-mapped sampler for your own sounds | - | Light |
| **Hive Drums** | The Beat Lab drum machine: 27 kits, twelve pads, the Beat Lab step grid (the 1.7 beat maker; the Channel Rack is the 1.8 one) | - | Light |
| **Hexwing** | The six-operator hybrid: every operator has its own wave (sine, saw, square, triangle, noise), ratio, fine, level, feedback, ADSR, velocity and key scaling; 8 algorithms from stacks to parallel; ring and FM per route; a filter after the operators; 2 LFOs, unison, mod matrix, chorus / delay / reverb | 44 (Keys, Bells, Bass, Lead, Pad, Pluck, Brass, Organ, FX) | Medium-heavy |
| **Toxin FM** | Sequenced FM: six operators, 8 algorithms, ladder filter, drive, delay, and a 16-step pitch / gate / accent / slide sequencer that follows the song | 40 (Acid, Arp, Bass, Seq Bass, Keys, Lead, Pad, FX) | Medium |
| **Lantern** | The vintage polysynth: two drifting oscillators per voice, a self-oscillating ladder, ensemble, three eras (early, classic, late) and an 8-voice vintage mode | 40 (Bass, Brass, Keys, Lead, Pad, Pluck, FX) | Light-medium |
| **Lantern Exo** | Wavetables that morph plus analogue oscillators, two filters, 32 voices, mod matrix, drift, chorus / delay / reverb | 40 | Medium |
| **Larva Bass** | Acid bass: saw / square, diode-style ladder with accent and slide, drive, a 16-step sequencer with slide and accent per step | 40 (Acid, Bass, Lead, Sequence, FX) | Light |
| **Thorn Bass** | Electric bass model: plucked string with pick and pickup position, neck / bridge blend, amp, slap, palm mute, fret noise, round-robin picks | 40 (Finger, Pick, Slap, Muted, Driven, Synthetic, Chords) | Light |
| **Carapace** | 16-sound drum synth: membrane, metal, noise, wood and tom models and the two-oscillator engine per sound, choke groups, master tone and drive | 40 (Classic, Trap, Hip Hop, Dance, Acoustic, Percussion, FX) | Light |
| **Live Drum Synth** | Twelve acoustic-leaning pieces with pitch, decay, tone, snap and room each | 41 (Kits, Kicks, Snares, Hats, Toms, Perc) | Light |
| **Drum Pad Model** | One modelled drum (membrane, metal, wood, noise, tom) per instance, keytracked, pitch envelope, drive | 40 | Ultra-light |
| **Thump Live** | Kick synth with three drawable four-point envelopes (pitch, amp, distortion), click, sub, tone, drive and a 16-step pattern | 41 (808, Trap, Dance, Acoustic, Pattern, FX) | Light |
| **Chrysalis 2** | The keyed multi-zone sampler: key and velocity zones, round-robin groups, loops with crossfade, ADSR, filter; drop a folder to auto-map by note names; SFZ and SF2 import. Factory sounds: the 27 kits on their keys and the 27 kit 808s, pitch-detected and played chromatically | 54 | Light |
| **Chrysalis SF** | The same engine as a SoundFont / SFZ bank player: browse a bank's presets; loops, envelopes and velocity layers come through. Factory sounds: one SoundFont bank per kit, written by Squelchmoth | 54 | Light |
| **Mandible** | Two-deck slicer (deck A from C1, deck B from C4): spectral transient detection or a grid, per-slice pitch / reverse / level / filter / decay, stretch to song tempo, A/B crossfade, dump to piano roll (sample-exact playback), slice to rack channels. Factory loops: 17 genres x 3 kits, rendered from the Beat Lab grooves | 51 | Light |
| **Mandible Lite** | One deck: drop a loop, pick the slice resolution, play from C1, dump to the piano roll | 51 | Ultra-light |
| **Pollen** | The preset-pack instrument on the wavetable + analogue engine: 11 packs (Keys, Pads, Plucks, Bass, Brass, Strings, Choir, Bells, Textures, Trap Melodies, Drill Melodies) with covers, four named macros per sound | 163 | Medium |

**Channel types in the rack** (every one is a track): Instrument (any of the above or any VST3 / AU), **Sample Channel**
(one sample on Hive Pads: start, tune, envelope, filter, reverse, one-shot), **Layer** (children, random / crossfade /
sequential / velocity split), **MIDI Out** (hardware or another track's instrument) and **Plugin Host** (a third-party
instrument with the full Channel Settings sheet in front of it).

## The interfaces

Each Signature plugin opens in its own window: Higgsfield-rendered artwork behind a glass panel, a live
display that fits the job, knobs in the plugin's style, and the header controls.

| Plugin family | Display |
| --- | --- |
| Spectra EQ | Analyser + curve with up to 24 nodes: drag = frequency / gain (Shift fine), wheel = Q, double-click = add or remove a band, right-click = shape / slope / placement / dynamics; the band strip edits every setting of the selected band |
| Prism EQ | Real response curve with four draggable band dots (drag = frequency / gain, wheel = Q) |
| Scalpel, Veil Filter, Capacitor | Filter response curve |
| Lantern Tilt, Antenna Air, Deep Sub | Tilt / air / sub response curves |
| Cocoon, Moth Press, Pupa, Vari-Mu, Clamp | Transfer curve with threshold marker, input meter and gain-reduction meter |
| Veil Gate | Open / closed lamp, level history and threshold |
| Hush De-Ess | Sibilance band on a frequency plot |
| Snap Transient, Pop Knock | Transient envelope |
| Scorch Drive, Ashen Desk, Furnace Density, Triode Glow | Waveshaper curve plus wave before / after |
| Ember Tape | Spinning reels, flutter wobble and a VU |
| Lumen Channel / Buss | Console lamp meter |
| Vinyl Press | Spinning record and the cutting curve |
| Grit Bits | Stepped / quantised waveform |
| Nebula Verb, Pocket Spaces, Starfield | Decay envelope with drifting particles |
| Cavern IR | Impulse response waveform, LOAD IR button, drop a WAV on the window |
| Dust Delay, Echo Wing, Double Wing ADT | Delay taps; Dust Delay has a tempo Sync selector (1/16 to 1/2) |
| Flutter Chorus, Swarm Ensemble, Phase Moth, Quiver Tremolo | LFO scope |
| Helix Pitch, MIDI Shaper | Keyboard showing the shift |
| Wingspan, Mono Maker | Stereo vector field |
| Trim Gain | Analogue VU meter |
| Mothsynth | Four oscillator scopes and the amp / filter envelopes, with every section laid out on one panel |
| Chrysalis Sampler / Hive Drums | Zone map on a keyboard, zone list, ADD SAMPLE / REMOVE, drop WAVs on the window |
| Hexwing, Toxin FM | Algorithm map with live operator levels, operator envelopes, spectrum; Toxin's step grid |
| Lantern, Lantern Exo, Pollen | Oscillator / wavetable view, filter curve; Pollen's pack browser with covers and named macros |
| Larva Bass, Thorn Bass | Step grid with slide and accent / string and pickup diagram |
| Carapace, Live Drum Synth, Drum Pad Model, Thump Live | Pad grid, per-sound model view; Thump Live's three drawable envelopes |
| Chrysalis 2 / SF | Zone list, waveform with loop points, key map, LOAD / IMPORT / preset buttons, drop files or folders |
| Mandible | Two decks: waveform with slice markers, slice strip, dump and slice-to-channels buttons |
| Time Weaver | 32-step time and volume bar editors with the slot pickers |
| Larva Filter | Eight stage cards with live cutoff, routing diagram, 16-step sequencer |
| Apex Triad | Three band envelope views (input and gain reduction), crossovers, ceiling meter |

Header: **Presets** (a *Basic* bank of everyday settings and an *Advanced* bank of specialised and creative
ones - 12 to 16 per plugin - plus your own saved presets and *Reset to default*), **A/B** compare, **BYPASS**.
Knobs: drag up / down, Cmd-drag for fine control, double-click to reset, right-click to type a value, mouse
wheel to nudge. Claude loads any preset by name: `plugin_presets {track, slot, preset: "Drum Punch"}`.

## Sound kits (Hive Drums)

Twenty-seven kits, twelve sounds each (Kick, Snare, Rim, Clap, Closed Hat, Open Hat, Low Tom, High Tom, Ride, Crash,
Perc, Sub 808), synthesised by Squelchmoth's own drum engine (multi-layer kicks with pitch envelopes and click
transients, resonator snares with wire noise, six-oscillator metallic hats, multi-burst claps, FM cymbals,
808 sub tones), rendered as peak-normalised 24-bit WAVs and balanced inside the kit:

- **Mothwing 808** - the classic drum machine: deep booming kick, snappy snare, metallic hats, cowbell
- **Hive 909** - club and techno: punchy kick, cracking snare, sizzling hats, huge clap
- **Chrome Trap** - modern hip-hop: distorted knock kick, tight rims, crisp hats, gliding 808 sub
- **Velvet Lo-Fi** - dusty, filtered, tape-warm with vinyl crackle and 12-bit grit
- **Dust Acoustic** - a real-kit impression: resonant kick body, buzzy snare wires, washy cymbals
- **Neon Trap** - 2020s trap: hard clipped kick, bright snare and clap, needle hats, long G 808
- **Drill Smoke** - UK / NY drill: tight kick, cracking high snare, sharp hats, long sliding 808
- **Afro Sun** - afrobeats: warm kick, tight rim, shaker hats, conga percussion, soft sub
- **Amapiano Log** - amapiano: deep kick, wide clap, shakers and the bouncing log drum
- **Dembow Heat** - reggaeton / dembow: punchy kick, cracking snare and rim, timbale percussion
- **Jersey Bounce** - jersey club: punchy kick, big clap, crisp hats and the bed-squeak
- **Phonk Cowbell** - phonk / Memphis: distorted kick and 808, the pitched cowbell, lo-fi hats
- **Boom Bap Crates** - boom bap: dusty knock kick, fat snare, swung hats, crate-dug grit and a little room
- **House Silk** - house: round kick, airy clap, open hats, shaker
- **Techno Steel** - techno: hard kick, metallic rim, steel hats, clave
- **R&B Velvet** - R&B: soft round kick, finger snaps, gentle hats, warm 808
- **Rock Room** - rock: big room kit with punchy kick, ringing snare, deep toms and wide cymbals
- **Memphis Tape** - Memphis rap: tape-saturated kick and 808, dark snare, hissing lo-fi hats, pitched cowbell
- **Plugg Pillow** - plugg: soft round kick, airy snare, tiny rim, gentle hats, warm short 808
- **Rage Red** - rage: clipped kick, piercing snare and clap, bright hats, distorted long 808
- **Hyperpop Pink** - hyperpop: hard bright kick, pitched-up snare and clap, needle hats, crushed sub
- **Garage Swing** - UK garage: tight punchy kick, snappy snare and rim, shuffled crisp hats, skippy perc
- **Grime Concrete** - grime: square-wave kick, sharp cold snare, metallic hats, gunshot clap, deep sub
- **Baile Funk** - baile funk: punchy kick, tamborzao toms and perc, sharp claps, short snare
- **Bossa Brush** - bossa nova: soft kick, brushed snare, rim clicks, light hats, shaker, warm ride
- **Gospel Live** - gospel: big live kit with deep kick, cracking snare, tom fills, wide crash and ride, room
- **Neo-Soul Dust** - neo-soul: soft laid-back kick, dusty snare and rim, mellow hats, shaker, warm sub

Swap kits from the Hive Drums insert or with Claude (`set_drum_kit`); replace any pad with your own sample
(`load_drum_sound`). Elastic Audio (per track: Polyphonic, Rhythmic, Monophonic, Varispeed, Molt (render)) uses
Signalsmith Stretch (MIT) under the hood.

## Cut Lab (the audio editor)

Window → Cut Lab, a clip's menu → **Open in Cut Lab**, or Claude's `cut_lab` tool. Open any WAV / AIFF / FLAC or record
from your inputs, then select and edit: cut, copy, paste, trim, silence, fade in / out, normalise, gain, reverse,
remove DC; process: spectral denoise (learns the noise from the quietest frames), convolution with any impulse response,
granular blur, time stretch and pitch shift (independently); set loop points and markers (saved in the WAV), undo
everything, then **Send to Timeline** or drag the file out. Claude runs the same operations on files without opening the
window (`cut_lab edit` with a list of ops) and reads length, peak, RMS, loop and markers (`cut_lab info`).

## Factory content for the samplers and slicers

Everything is generated by Squelchmoth itself on first use (into Documents/Squelchmoth/Factory), from its own drum engine:

- **Chrysalis 2 / Chrysalis SF**: "Kits | <kit>" puts the twelve kit sounds on their keys; "808 | <kit> 808" plays the kit's
  808 across the keyboard, pitch-detected and tuned so every note is in tune. Chrysalis SF gets the same sounds as real
  SoundFont 2 banks (one per kit) that any SF2 player can open.
- **Mandible / Mandible Lite**: "<genre> | <kit> Loop" - two-bar loops of the Beat Lab genre grooves (Trap, Drill, Boom Bap,
  Lo-Fi, R&B, Afrobeats, Amapiano, Reggaeton, Jersey Club, House, Techno, Phonk, Pop, Drum & Bass, Dancehall, Rock,
  Funk / Neo-Soul), three kits each, with the genre's swing, ghosts and rolls. Mandible's deck B gets the same groove's
  second variation on the next kit.

## AudioSuite (rendered effects)

Clip menu → AudioSuite, or the AudioSuite menu: Normalise, Reverse, Invert, Make Mono, Pitch Shift, or render
any effect plugin onto a clip. Renders are non-destructive (a per-clip chain you can remove).

**Molt (Time & Pitch)** - AudioSuite → Molt, or Claude's `molt` tool. The offline, highest-quality time and pitch
renderer: change length by percent (to any decimal, e.g. 100.1 % for a 0.1 % pull-down), ratio,
seconds or tempo; shift pitch in semitones and cents with or without formant correction; Polyphonic, Monophonic
(formant-exact for vocals and bass) or Fast; multi-input rendering keeps several tracks phase-coherent. 15 presets,
audition before rendering, and the result replaces the clip as a new file - fully undoable.

## Core suite (13)

4OSC Synth · Sampler · 4-Band EQ · Compressor/Limiter · Reverb · Convolution Reverb (Impulse Response) ·
Delay · Chorus · Phaser · Pitch Shifter · Low/High Pass Filter · MIDI Modifier · Squelchmoth Kit (drum machine)

## AirWindows collection (186)

Grouped by what they are for. All are by Chris Johnson (AirWindows), MIT-licensed, compiled into the app.

**Dynamics:** ADClip 7, Block Party, Butter Comp, Butter Comp 2, Compresaturator, Gatelope, Logical 4,
Pressure 4, Pyewacket, Recurve, Soft Gate, Surge, Surge Tide, Swell, Vari Mu, Thunder, Point, Pop, One Corner Clip, Clip Only, Peaks Only

**EQ & filters:** Biquad, Biquad 2, EQ, ResEQ, Highpass, Highpass 2, Lowpass, Lowpass 2, Capacitor, Hermepass,
Subs Only, Bass Kit, Bass Drive, Air, Purest Air, Energy, Tone Slant, Holt, Average, Slew, Slew 2, Slew Only

**Saturation, tape & tube:** Drive, Purest Drive, Density, Dyno, Hard Vacuum, Single Ended Triode, Tube Desk,
Desk, Desk 4, Trans Desk, To Tape 5, Iron Oxide 5, Iron Oxide Classic, From Tape, Tape Fat, Tape Dust,
To Vinyl 4, Interstage, Coils, Cojones, Focus, Bite, Loud, Hombre, Mojo, Spiral, Spiral 2, Power Sag, Power Sag 2,
Studio Tan, Facet, Golem, Gringer, Fracture, Dust Bunny, Deckwrecka

**Console emulation:** Console 4 Channel/Buss, Console 5 Channel/Buss, Console 5 Dark Ch, Console 6 Channel/Buss,
Purest Console Channel/Buss, Buss Colors 4, C Strip, PD Channel/Buss, C5 Raw Channel/Buss, Channel 4/5/6/7, Atmosphere Channel/Buss

**Reverb & space:** Pocket Verbs, Nonlinear Space, Galactic-style ambience via **Star Child**, **Voice Of The Starship**, Distance, Distance 2, MV, Melt, Remap

**Delay & modulation:** Tape Delay, Purest Echo, Chorus, Chorus Ensemble, Ensemble, ADT, Vibrato, Tremolo,
Phase Nudge, Double Paul, Electro Hat, Crystal, Aura

**Stereo & utility:** Wider, Stereo FX, Mid Side, Lefto Mono, Righto Mono, Side Dull, Sidepass, Every Trim,
Herme Trim, Purest Gain, Purest Squish, Purest Warm, Monitoring, Un Box, Smooth, De Hiss, De Ess, De Bess,
Noise, DC Voltage, Floor, Acceleration, High Impact, Brass Rider, Voice Trick, Podcast, Podcast Deluxe,
Guitar Conditioner, Drum Slam, Dub Center, Dub Sub, Righteous 4, Fathom Five, Mo Noam, NC-17, Pafnuty, curve

**Lo-fi & character:** Bit Glitter, Bit Shift Gain, De Rez, De Rez 2, Crunchy Groove Wear, Groove Wear,
A Quick Voice Clip, Build ATPDF, Raw Glitters, Raw Timbers, u Law Encode, u Law Decode, Ed Is Dim, Node Dither

**Dither (for final bounces):** Not Just Another Dither, Not Just Another CD, Naturalize Dither, Ditherbox, TPDF Dither,
Paul Dither, Tape Dither, Vinyl Dither, Dither Float, Dither Me Diskers, Dither Me Timbers, High Gloss Dither, Spatialize Dither

## Your own plugins

VST3 and Audio Unit plugins are scanned on first launch (Setup → Scan for VST3 / AU Plugins to rescan).
They appear in the same insert menu under their maker's name, and Claude can read and set all of their parameters.
