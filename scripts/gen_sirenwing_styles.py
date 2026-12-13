#!/usr/bin/env python3
"""Sirenwing's styles: whole vocal chains, one plug-in and one of its presets for each of the eight stages.

Every stage names a plug-in and a preset; each is resolved against the real catalogue (Squelchmoth --dump-catalog
catalog.json) - the exact name, else the one name that ends with it - and the script stops if a name is missing or
could mean two presets, so a style never points at a preset that is not there. Writes Source/SqSirenwingStyles.h and
Source/SignaturePresetsSirenwing.inl (one Sirenwing preset per style).

Styles are named for the SOUND, never for a person.      usage: gen_sirenwing_styles.py catalog.json
"""
import json, os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
T  = lambda x: ('Moth Tune', x)
D  = lambda x: ('Hush De-Ess 2', x)
E  = lambda x: ('Siren EQ', x)
C  = lambda x: ('Siren Comp', x)
K  = lambda x: ('Cinder', 'Vocal | ' + x)
W  = lambda x: ('Double Wing 2', x)
V  = lambda x: ('Siren Verb', x)
CL = lambda x: ('Clean Room', x)
HC = lambda x: ('Hive Choir', x)
EX = lambda x: ('Exhale', x)
MS = lambda x: ('Mirror Shift', 'Vocal Width | ' + x)
WE = lambda x: ('Wingbeat Echo', x)
ET = lambda x: ('Ember Tape', x)
MQ = lambda x: ('Masquerade', x)
LF = lambda x: ('Larva Filter 2', 'Vocal | ' + x)
_ = None
S = []
def style(cat, name, desc, clean, tune, deess, tone, dyn, colour, doubles, space):
    S.append(dict(category=cat, name='%s | %s' % (cat, name), desc=desc, slots=[clean, tune, deess, tone, dyn, colour, doubles, space]))

LC, SC = CL('One Knob | Light Clean'), CL('One Knob | Standard Clean')
# ------------------------------------------------------------------ Melodic Rap
M = 'Melodic Rap'
style(M, 'Night Drive Lead', 'Hard tune that snaps, clean and close, a bright hall and an eighth-note echo behind it. Record close and dry.', LC, T('Melodic Rap Snap'), D('Rap Vocal | Melodic'), E('Melodic Rap Air'), C('Rap Vocal | Melodic Rap'), K('Warm Tape Lift'), _, V('Melodic Rap Plate'))
style(M, 'Hard-Tune Hall', 'The tuner as an instrument: no glide between notes, a long bright hall.', LC, T('Hard Tune Lead'), D('Rap Vocal | Melodic'), E('Melodic Rap Air'), C('Trap Lead Control'), _, _, V('Bright Arena'))
style(M, 'Croon And Echo', 'Sung rap with the tuner gliding, an echo into a hall.', LC, T('Auto Croon'), D('Rap Vocal | Melodic'), E('Melodic Rap Air'), C('Rap Vocal | Melodic Rap'), K('Airy Glow'), _, V('Eighth Echo Hall'))
style(M, 'Smooth Hard Tune', 'Hard tune with the edges rounded - the notes still land exactly.', LC, T('Smooth Hard Tune'), D('Rap Vocal | Melodic'), E('Trap Clarity'), C('Studio Polish Rap'), K('Soft Tube Polish'), _, V('Hip-Hop Echo Room'))
style(M, 'Emo Glide', 'A sad sung line: gentle hard tune, sparkle and a hall that hangs on.', LC, T('Emo Rap Lead'), D('Rap Vocal | Melodic'), E('Melodic Rap Air'), C('Rap Vocal | Melodic Rap'), K('Airy Glow'), W('Loose Double'), V('Emo Rap Hall'))
style(M, 'Stacked Hook', 'The hook: hard tune, tight doubles either side, a wide plate.', LC, T('Hard Tune Doubles'), D('Rap Vocal | Melodic'), E('Melodic Rap Air'), C('Double Track Glue'), _, W('Trap Stack'), V('Wide Hook Plate'))
style(M, 'Dark Space', 'Low, wide and far away: tuned, darkened, a long dark hall with echo.', LC, T('Trap Lead Classic'), D('Rap Vocal | Melodic'), E('Late Night'), C('Trap Lead Control'), ET('Dark Tape Vocal'), W('Dark Shadow Doubles'), V('Dark Cinema Hall'))
style(M, 'Keep The Vibrato', 'Hard tune that leaves the singer\'s own vibrato alone.', LC, T('Hard Tune Keep Vibrato'), D('Rap Vocal | Melodic'), E('Melodic Rap Air'), C('Rap Vocal | Melodic Rap'), _, _, V('Melodic Rap Plate'))
style(M, 'Wobble Lead', 'Tuned with the vibrato pushed up until it warbles.', LC, T('Wobble Boost'), D('Rap Vocal | Melodic'), E('Melodic Rap Air'), C('Rap Vocal | Melodic Rap'), K('Breathy Pop Sheen'), _, V('R&B Echo Hall'))
style(M, 'Octave Shadow', 'The lead with an octave below it, hard tuned.', LC, T('Hard Tune Lead'), D('Rap Vocal | Melodic'), E('Trap Clarity'), C('Trap Lead Control'), _, HC('Octave Down Thickener'), V('Trap Lead Room'))
style(M, 'Live Monitor Tune', 'Low latency, for recording through: hard tune you can hear while you sing.', _, T('Live Trap (low latency)'), D('Rap Vocal | Melodic'), E('Trap Clarity'), C('Trap Lead Control'), _, _, V('Short Tuck Plate'))
style(M, 'Ping-Pong Lead', 'Tuned lead with an echo that crosses the speakers.', LC, T('Melodic Rap Snap'), D('Rap Vocal | Melodic'), E('Melodic Rap Air'), C('Rap Vocal | Melodic Rap'), _, MS('Classic Lead Spread'), V('Ping-Pong Hall'))
# ------------------------------------------------------------------ Trap And Street
R = 'Trap And Street'
style(R, 'Tight Room Lead', 'Close, hard and nearly dry: a small room and nothing else.', LC, T('Trap Lead Classic'), D('Trap Hi-Hat Safe'), E('Trap Clarity'), C('Trap Lead Control'), K('Gritty Rap Edge'), _, V('Trap Lead Room'))
style(R, 'Mumble Wide', 'Laid back and wide: light tune, doubles spread far, a club room.', LC, T('Smooth Hard Tune'), D('Rap Vocal | Upfront'), E('Dynamic Mud Control'), C('Laid Back Flow'), _, W('Rap Ad-Lib Wide'), V('Club Rap Room'))
style(R, 'Rage Lead', 'Loud, bright and distorted at the edges.', LC, T('Rage Lead'), D('Hard T and K'), E('Drill Edge'), C('Hype Man Energy'), K('Gritty Rap Edge'), _, V('Club Rap Room'))
style(R, 'Robot Steps', 'The tuner stepping from note to note like a machine.', LC, T('Robotic Steps'), D('Rap Vocal | Upfront'), E('Trap Clarity'), C('Trap Lead Control'), _, _, V('Trap Lead Room'))
style(R, 'Glitch Steps', 'Stepped tuning that stumbles on purpose.', LC, T('Glitchy Steps'), D('Rap Vocal | Upfront'), E('Trap Clarity'), C('Punchy Bars'), _, _, V('Hip-Hop Echo Room'))
style(R, 'Double Time Clear', 'For fast bars: every consonant kept, no tuning, almost no room.', LC, _, D('Fast Flow'), E('Upfront Bars'), C('Punchy Bars'), _, _, V('Dry Booth Air'))
style(R, 'Ad-Lib Robot', 'The ad-lib track: robotic tune, thin, thrown wide.', _, T('Ad-Lib Robot'), D('Rap Vocal | Ad-Libs'), E('Ad-Lib Thin'), C('Ad-Lib Squeeze'), _, W('Rap Ad-Lib Wide'), V('Ad-Lib Hall Throw'))
style(R, 'Low Ad-Libs', 'Ad-libs an octave down under the lead.', _, T('Octave Down Ad-Libs'), D('Rap Vocal | Ad-Libs'), E('Ad-Lib Thin'), C('Ad-Lib Squeeze'), _, _, V('Wide Ad-Lib Ambience'))
style(R, 'Hype Man', 'Shouted doubles behind the lead.', _, _, D('Rap Vocal | Ad-Libs'), E('Gang Shout'), C('Hype Man Energy'), K('Gritty Rap Edge'), W('Hype Man'), V('Club Rap Room'))
style(R, 'Trap Stack', 'Three takes from one: centre and both sides.', LC, T('Hard Tune Doubles'), D('Trap Hi-Hat Safe'), E('Double Tuck'), C('Double Track Glue'), _, W('Trap Stack'), V('Hook Double Chamber'))
# ------------------------------------------------------------------ Drill
L = 'Drill'
style(L, 'Dry Growl', 'Up front, dark and dry. No tune, no reverb to speak of.', LC, _, D('Hard T and K'), E('Drill Edge'), C('Aggressive Drill'), K('Gritty Rap Edge'), _, V('Drill Dark Room'))
style(L, 'Short Plate Bars', 'Clear bars with a short plate tucked under them.', LC, _, D('Rap Vocal | Upfront'), E('Upfront Bars'), C('Upfront Rap Lead'), _, _, V('Rap Tight Plate'))
style(L, 'Drill Hook', 'The sung hook: tuned, doubled, a dark room.', LC, T('Drill Hook'), D('Rap Vocal | Melodic'), E('Drill Edge'), C('Aggressive Drill'), _, W('Drill Double'), V('Drill Dark Room'))
style(L, 'Cold Double', 'A double under every bar, tight to the lead.', LC, _, D('Hard T and K'), E('Drill Edge'), C('Double Track Glue'), _, W('Drill Double'), V('Dry Booth Air'))
style(L, 'Tile Room Grime', 'Fast, hard and bright in a tiled room.', LC, _, D('Fast Flow'), E('Upfront Bars'), C('Grime Snap'), _, _, V('Grime Tile Room'))
style(L, 'Low Shadow', 'A low double shadows the lead.', LC, _, D('Hard T and K'), E('Boom Bap Chest'), C('Aggressive Drill'), _, W('Low Rap Shadow'), V('Drill Dark Room'))
# ------------------------------------------------------------------ Rap, No Tune
N = 'Rap No Tune'
style(N, 'Upfront Bars', 'The standard rap lead: present, even, nearly dry.', LC, _, D('Rap Vocal | Upfront'), E('Upfront Bars'), C('Upfront Rap Lead'), _, _, V('Dry Booth Air'))
style(N, 'West Coast Clear', 'Clean and bright with a slap behind it.', LC, _, D('Rap Vocal | Upfront'), E('Trap Clarity'), C('Studio Polish Rap'), K('Console Presence'), _, WE('Rap Double Slap'))
style(N, 'Boom Bap Tape', 'Chesty and a little dusty: tape, a plate, bark.', LC, _, D('Rap Vocal | Upfront'), E('Boom Bap Chest'), C('Boom Bap Bark'), ET('Vocal Warmth'), _, V('Boom Bap Plate'))
style(N, 'Conscious Close', 'Every word, close to the ear, natural.', LC, _, D('Rap Vocal | Upfront'), E('Pitch-Locked Body'), C('Wide Dynamic Verse'), K('Soft Tube Polish'), _, V('Close Ambience'))
style(N, 'Laid Back Flow', 'Relaxed, warm, sitting in the beat.', LC, _, D('Rap Vocal | Upfront'), E('Dynamic Mud Control'), C('Laid Back Flow'), K('Warm Tape Lift'), _, V('Studio Booth Room'))
style(N, 'Punch-In Dry', 'For punch-ins: nothing that rings over the edit.', _, _, D('Rap Vocal | Upfront'), E('Upfront Bars'), C('Punchy Bars'), _, _, _)
style(N, 'Parallel Density', 'The lead with a crushed copy underneath for weight.', LC, _, D('Rap Vocal | Upfront'), E('Upfront Bars'), C('Rap Density 35%'), K('Parallel Diode Bite'), _, V('Dry Booth Air'))
style(N, 'Boom Bap Pair', 'Lead with a pair of doubles, the old way.', LC, _, D('Rap Vocal | Upfront'), E('Boom Bap Chest'), C('Boom Bap Bark'), _, W('Boom Bap Pair'), V('Boom Bap Plate'))
style(N, 'Gang Vocal', 'One voice made into the whole crew.', _, _, D('Rap Vocal | Ad-Libs'), E('Gang Shout'), C('Gang Vocal'), _, W('Gang Vocal'), V('Club Rap Room'))
style(N, 'Lo-Fi Spring', 'Small, old and springy.', _, _, D('Rap Vocal | Upfront'), E('Boom Bap Chest'), C('Lo-Fi Squash'), ET('Old Cassette'), _, V('Lo-Fi Rap Spring'))
# ------------------------------------------------------------------ R&B
B = 'R&B'
style(B, 'Silk Falsetto', 'High, airy and smooth: gentle tune, silk top, a sparkling plate.', LC, T('Falsetto Control'), D('R&B Vocal | Falsetto'), E('Falsetto Air'), C('R&B Vocal | Falsetto Control'), EX('Falsetto Air'), _, V('R&B Silk Plate'))
style(B, 'After Hours', 'Dark and close with a long tail behind.', LC, T('Late Night'), D('R&B Vocal | Silky'), E('R&B Vocal | Late Night'), C('Late Night Whisper'), K('Whisper Warmth'), _, V('Velvet Chamber'))
style(B, 'Modern Gloss Lead', 'The current R&B lead: tuned tight, glossy, an echo into a hall.', LC, T('Modern R&B Lead'), D('Modern Gloss'), E('Modern R&B Gloss'), C('Modern R&B Lead'), K('Breathy Pop Sheen'), _, V('R&B Echo Hall'))
style(B, 'Runs Stay Smooth', 'For runs: the tuner follows fast notes without stepping.', LC, T('Smooth Runs'), D('R&B Vocal | Smooth Runs'), E('Runs Smoothing Dynamic'), C('R&B Vocal | Smooth Runs'), _, _, V('R&B Silk Plate'))
style(B, 'Slow Jam', 'Warm, slow and wide.', LC, T('Slow Jam'), D('R&B Vocal | Silky'), E('Warm Neo Soul'), C('Slow Jam Glue'), K('Thick Ballad Body'), MS('Ballad Glow'), V('Soul Chamber'))
style(B, 'Neo Soul Natural', 'Barely tuned, warm, a small chamber.', LC, T('Neo Soul Natural'), D('R&B Vocal | Silky'), E('Warm Neo Soul'), C('Warm Neo Soul'), ET('Vocal Warmth'), _, V('Soul Chamber'))
style(B, 'Trap Soul Dark', 'Tuned, low-lit and wide with a dark hall.', LC, T('Crisp Modern'), D('R&B Vocal | Silky'), E('R&B Vocal | Late Night'), C('Modern R&B Lead'), ET('Dark Tape Vocal'), W('Dark Shadow Doubles'), V('Dark Velvet Plate'))
style(B, 'Quiet Storm', 'Soft, breathy, slow reverb.', LC, T('Quiet Storm'), D('R&B Vocal | Silky'), E('Silky Top'), C('Velvet Leveler'), EX('Breathy R&B'), _, V('Velvet Hall'))
style(B, 'Harmony Stack', 'The lead with thirds and fifths built from it.', LC, T('Harmony Stack R&B'), D('R&B Vocal | Silky'), E('Background Silk'), C('Silky Opto'), _, HC('R&B Stack'), V('Backing Stack Plate'))
style(B, 'Ad-Libs Sit Back', 'The ad-lib track: tucked behind the lead, wide.', _, T('Tight Ad-Libs'), D('R&B Vocal | Silky'), E('Background Silk'), C('Ad-Lib Sit Back'), _, MS('Ad-Lib Spread'), V('Ad-Lib Splash Plate'))
style(B, 'Nineties Slow Dance', 'An older R&B sound: classic tune, tape, plate.', LC, T('Early 2000s R&B'), D('R&B Vocal | Silky'), E('Silky Top'), C('Silky Opto'), ET('Vocal Warmth'), W('Soul Double'), V('Classic Lead Plate'))
style(B, 'Gospel Tinge', 'R&B with church in it: runs, vibrato, a lifted plate.', LC, T('Gospel-Tinged R&B'), D('R&B Vocal | Smooth Runs'), E('Pitch-Locked Shine'), C('Belting Tamer'), _, _, V('Gospel Lift Plate'))
style(B, 'Belting Control', 'For the loud notes: they stay in the mix.', LC, T('Silky Vibrato Boost'), D('Female Vocal | Belter'), E('Belter Control'), C('Belting Tamer'), _, _, V('Ballad Hall'))
style(B, 'Sixths Above', 'A harmony a sixth above the lead.', LC, T('Harmony Sixths'), D('R&B Vocal | Silky'), E('Silky Top'), C('Silky Opto'), _, HC('Sixth Sweetener'), V('R&B Silk Plate'))
# ------------------------------------------------------------------ Pop
P = 'Pop'
style(P, 'Radio Lead', 'The finished pop lead: polished, even, bright, a plate.', LC, T('Radio Pop Lead'), D('Bright Pop'), E('Pop Shine'), C('Radio Ready Lead'), K('Breathy Pop Sheen'), _, V('Bright Pop Plate'))
style(P, 'Glass Chorus', 'The chorus: glossy, doubled wide, a big hall.', LC, T('Glossy Chorus'), D('Bright Pop'), E('Air and Presence'), C('Glossy Chorus Lead'), _, W('Tight Pop Double'), V('Big Pop Hall'))
style(P, 'Tight Verse', 'Close and dry for the verse.', LC, T('Tight Verse'), D('Female Vocal | Medium'), E('Pop Clarity'), C('Upfront Verse'), _, _, V('Short Tuck Plate'))
style(P, 'Whisper Close', 'Almost whispered, right at the ear.', LC, T('Hardly There'), D('Breathy'), E('Breathy Intimate'), C('Pop Vocal | Breathy Intimate'), EX('Intimate Breath'), W('Whisper Double'), V('Whisper Plate'))
style(P, 'Chamber Lead', 'Bright and close in a chamber with an echo.', LC, T('Polished Not Robotic'), D('Male Vocal | Medium'), E('Pop Clarity'), C('Tight Modern Pop'), _, _, V('Bright Chamber'))
style(P, 'Bedroom Pop', 'Soft, slightly lo-fi, close.', SC, T('Bedroom Pop'), D('Female Vocal | Gentle'), E('Soft Ballad'), C('Light Touch'), ET('Vocal Warmth'), W('Natural Double'), V('Bedroom Room'))
style(P, 'Arena Chorus', 'Many voices, huge room.', LC, T('Wide Pop Doubles'), D('Bright Pop'), E('Air and Presence'), C('Dense Hook'), _, W('Hook Gang'), V('Bright Arena'))
style(P, 'Dance Lead', 'Bright and tight over a loud track.', LC, T('Dance Pop Lead'), D('Bright Pop'), E('Bright Modern'), C('Bright Pop Punch'), _, MS('Wide Chorus Lead'), V('Pop Hook Echo'))
style(P, 'Straight Notes', 'Vibrato flattened for a modern, straight line.', LC, T('Straight Notes Pop'), D('Female Vocal | Medium'), E('Pop Shine'), C('Tight Modern Pop'), _, W('Straight Note Shimmer'), V('Bright Pop Plate'))
style(P, 'Synth-Pop Sheen', 'Cool and polished with a shimmer behind it.', LC, T('Synth-Pop Sheen'), D('Bright Pop'), E('Bright Modern'), C('Glossy Chorus Lead'), _, MS('Hook Wall'), V('Hook Shimmer'))
style(P, 'Big Ballad', 'A slow song that builds: body, a long hall.', LC, T('Polished Belter'), D('Female Vocal | Belter'), E('Warm Body'), C('Big Ballad Lead'), K('Thick Ballad Body'), _, V('Ballad Hall'))
style(P, 'Thirds Either Side', 'A third above and below the lead.', LC, T('Pop Harmony Thirds'), D('Backing Vocal | Stack'), E('Airy Stack'), C('Harmony Bus'), _, HC('Thirds Both Sides'), V('Backing Stack Plate'))
style(P, 'Octave Lift', 'The chorus with an octave above it.', LC, T('Octave Lift Chorus'), D('Bright Pop'), E('Air and Presence'), C('Glossy Chorus Lead'), _, HC('Airy Octave Up'), V('Big Pop Hall'))
style(P, 'Clean Hook', 'The hook, nothing in the way.', LC, T('Clean Hook'), D('Female Vocal | Medium'), E('Polished Lead'), C('Dense Hook'), _, W('Tight Pair'), V('Ducked Hook Hall'))
style(P, 'Two Stage Polish', 'Two gentle compressors in a row; nothing sticks out.', LC, T('Modern Pop Snap'), D('Female Vocal | Gentle'), E('Pop Shine'), C('Two Stage Polish'), K('Soft Tube Polish'), _, V('Gentle Duck Plate'))
style(P, 'Acoustic Pop', 'A singer with a guitar, lightly polished.', LC, T('Acoustic Pop'), D('Female Vocal | Gentle'), E('Soft Ballad'), C('Gentle Glue'), _, _, V('Acoustic Ballad Room'))
# ------------------------------------------------------------------ Afrobeats
A = 'Afrobeats'
style(A, 'Smooth Tune Lead', 'Warm, tuned and smooth with a slap and a plate.', LC, T('Smooth Hard Tune'), D('Rap Vocal | Melodic'), E('Melodic Rap Air'), C('Smooth Opto Lead'), K('Warm Tape Lift'), _, V('Quarter Echo Plate'))
style(A, 'Sunny Stack', 'Lead with easy doubles and a bright plate.', LC, T('Auto Croon'), D('Rap Vocal | Melodic'), E('Pop Clarity'), C('Smooth Opto Lead'), _, W('Natural Wide Pair'), V('Bright Pop Plate'))
style(A, 'Call And Answer', 'The answering voices: a small choir from one take.', _, T('Choir Section'), D('Backing Vocal | Choir'), E('Choir Blend'), C('Choir Leveler'), _, HC('Call And Response'), V('Choir Hall'))
style(A, 'Log Drum Lead', 'Close, low and tuned to sit over heavy low end.', LC, T('Melodic Rap Snap'), D('Rap Vocal | Melodic'), E('Dynamic Mud Control'), C('Rap Vocal | Melodic Rap'), _, _, V('Hip-Hop Echo Room'))
style(A, 'Soft Chant', 'Chanted backing, soft and wide.', _, T('Choir Section'), D('Backing Vocal | Choir'), E('Dark Pad'), C('Chant Squeeze'), _, W('Arena Gang'), V('Warm Wood Hall'))
# ------------------------------------------------------------------ Latin
LA = 'Latin'
style(LA, 'Perreo Tight Tune', 'Hard tune, tight and loud with a short echo.', LC, T('Hard Tune Lead'), D('Rap Vocal | Melodic'), E('Trap Clarity'), C('Trap Lead Control'), _, _, V('Slap Room'))
style(LA, 'Latin Trap Dark', 'Tuned and dark with a long dark hall.', LC, T('Trap Lead Classic'), D('Rap Vocal | Melodic'), E('R&B Vocal | Late Night'), C('Trap Lead Control'), ET('Dark Tape Vocal'), _, V('Dark Cinema Hall'))
style(LA, 'Balada Plate', 'A romantic ballad: warm, long plate.', LC, T('Gentle Ballad'), D('Male Vocal | Crooner'), E('Crooner Velvet'), C('Big Ballad Lead'), _, _, V('Long Ballad Plate'))
style(LA, 'Coro Stack', 'The chorus voices stacked wide.', LC, T('Pop Stack 3rd and 5th'), D('Backing Vocal | Stack'), E('Airy Stack'), C('Stack Glue'), _, HC('Third And Fifth'), V('Backing Stack Plate'))
style(LA, 'Dembow Ad-Lib', 'Ad-libs thrown with an echo.', _, T('Ad-Lib Robot'), D('Rap Vocal | Ad-Libs'), E('Ad-Lib Thin'), C('Ad-Lib Squeeze'), _, _, WE('Rap Ad-Lib Throw'))
# ------------------------------------------------------------------ Dancehall And Reggae
DH = 'Dancehall And Reggae'
style(DH, 'Dancehall Lead', 'Tuned and upfront with a slap.', LC, T('Melodic Rap Snap'), D('Rap Vocal | Upfront'), E('Upfront Bars'), C('Upfront Rap Lead'), _, _, WE('Vocal Slaps | Classic Tape Slap'))
style(DH, 'Dub Spring', 'The dub sound: a spring tank and an echo that feeds itself.', LC, _, D('Male Vocal | Gentle'), E('Chest Warmth'), C('Seventies Rock'), ET('Vocal Warmth'), _, V('Dub Echo Spring'))
style(DH, 'Roots Chamber', 'Warm and natural in a chamber.', LC, T('Soul Natural'), D('Male Vocal | Gentle'), E('Chest Warmth'), C('Vintage Soul'), _, _, V('Soul Chamber'))
style(DH, 'Dub Siren Throw', 'An effect track: the voice into a spring that takes off.', _, _, _, E('Megaphone'), C('Pumping Vocal FX'), _, _, V('Dub Siren Spring'))
# ------------------------------------------------------------------ Rock And Emo
RK = 'Rock And Emo'
style(RK, 'Rock Lead', 'Cuts through guitars: mid push, firm compression, a room.', LC, T('Rock Lead Natural'), D('Male Vocal | Rock Lead'), E('Cut Through'), C('Rock Lead FET'), K('Rock Scream Edge'), _, V('Live Room'))
style(RK, 'Arena Chorus Rock', 'The big chorus: tight tune, doubles, an arena.', LC, T('Arena Rock Tight'), D('Male Vocal | Rock Lead'), E('Classic Rock Lead'), C('Arena Chorus'), _, W('Arena Gang'), V('Stadium Echo Hall'))
style(RK, 'Screamer Safe', 'For screams: harshness tamed, level held.', LC, T('Screamer Safe'), D('Screamer'), E('Scream Harsh Tamer'), C('Screamer Control'), _, _, V('Garage Room'))
style(RK, 'Pop Punk Tight', 'Fast, bright and tuned tight with a double.', LC, T('Pop Punk Tight'), D('Punk'), E('Cut Through'), C('Punk Shout'), _, W('Tight Pop Double'), V('Live Room'))
style(RK, 'Indie Imperfect', 'Left a little loose on purpose.', LC, T('Indie Imperfect'), D('Rock Vocal | Indie'), E('Indie Thin'), C('Indie Lead'), ET('Vocal Warmth'), W('Loose Double'), V('Garage Spring'))
style(RK, 'Emo Sparkle', 'A sad, bright lead with a hanging hall.', LC, T('Emo Rap Lead'), D('Male Vocal | Tenor'), E('Tenor Lift'), C('Alt Rock Even'), K('Airy Glow'), W('Loose Double'), V('Emo Rap Hall'))
style(RK, 'Grunge Loose', 'Mid-heavy, loose, a garage.', LC, T('Grunge Loose'), D('Male Vocal | Rock Lead'), E('Grunge Mid Push'), C('Garage Grit'), K('Germanium Focus'), _, V('Garage Room'))
style(RK, 'Metal Clean Chorus', 'The clean sung chorus over a wall of guitars.', LC, T('Metal Clean Chorus'), D('Male Vocal | Rock Lead'), E('Cut Through'), C('Metal Lead Wall'), _, W('Triple Stack'), V('Big Pop Hall'))
style(RK, 'Power Fifths', 'The lead with a fifth above it.', LC, T('Power Fifth Chorus'), D('Male Vocal | Rock Lead'), E('Classic Rock Lead'), C('Arena Chorus'), _, _, V('Bright Arena'))
# ------------------------------------------------------------------ Country And Folk
CF = 'Country And Folk'
style(CF, 'Nashville Lead', 'Natural, clear, a little slap.', LC, T('Nashville Natural'), D('Country Vocal | Lead'), E('Pop Clarity'), C('Nashville Lead'), _, _, WE('Country Slap'))
style(CF, 'Modern Country Pop', 'Polished like pop, with the twang left in.', LC, T('Modern Country Pop'), D('Country Vocal | Lead'), E('Pop Shine'), C('Modern Country Pop'), _, W('Tight Pop Double'), V('Bright Pop Plate'))
style(CF, 'Front Porch', 'A voice and a room, nothing fixed that does not need it.', LC, T('Folk Purist'), D('Male Vocal | Gentle'), E('Clean Up'), C('Front Porch Folk'), _, _, V('Big Wooden Room'))
style(CF, 'Close Harmony', 'Three-part harmony from one singer.', LC, T('Close Harmony Trio'), D('Country Vocal | Harmony'), E('Choir Blend'), C('Harmony Blend'), _, HC('Country Harmony High'), V('Warm Wood Hall'))
style(CF, 'Singer Songwriter', 'Intimate and warm.', LC, T('Acoustic Singer'), D('Female Vocal | Gentle'), E('Soft Ballad'), C('Singer Songwriter'), K('Soft Tube Polish'), _, V('Acoustic Ballad Room'))
style(CF, 'Americana Warmth', 'Tape and a chamber.', LC, T('Twang Keep'), D('Male Vocal | Gentle'), E('Chest Warmth'), C('Americana Warmth'), ET('Vocal Warmth'), _, V('Echo Chamber'))
# ------------------------------------------------------------------ Gospel And Soul
G = 'Gospel And Soul'
style(G, 'Powerhouse Lead', 'A big voice held in place, a lifted plate.', LC, T('Belting Lead'), D('Gospel Vocal | Lead'), E('Belter Control'), C('Powerhouse Lead'), _, _, V('Gospel Lift Plate'))
style(G, 'Run Friendly', 'Runs and riffs come through untouched.', LC, T('Run Friendly'), D('Gospel Vocal | Lead'), E('Runs Smoothing Dynamic'), C('Runs and Riffs'), _, _, V('Gospel Hall'))
style(G, 'Sunday Trio', 'Three voices from one.', LC, T('Sunday Morning'), D('Gospel Vocal | Choir Bus'), E('Choir Blend'), C('Choir Glue'), _, HC('Sunday Trio'), V('Choir Loft'))
style(G, 'Mass Choir', 'One singer made into the whole loft.', _, T('Choir Stack'), D('Gospel Vocal | Choir Bus'), E('Choir Blend'), C('Choir Glue'), _, HC('Mass Choir'), V('Choir Hall'))
style(G, 'Vintage Soul', 'Old soul: tube level, chamber, a double.', LC, T('Soul Natural'), D('Vintage Vocal | Ribbon Mic'), E('Chest Warmth'), C('Vintage Soul'), ET('Vocal Warmth'), W('Soul Double'), V('Soul Chamber'))
style(G, 'Motor City', 'Squeezed hard, bright, an echo chamber.', LC, T('Soul Natural'), D('Vintage Vocal | Tape Era'), E('Radio Presence'), C('Motor City Squeeze'), _, W('Beat Era Double'), V('Echo Chamber'))
style(G, 'Praise Leader', 'Leading a room: clear and strong.', LC, T('Praise Lead'), D('Live Vocal | Worship'), E('Pop Clarity'), C('Praise Leader'), _, _, V('Gospel Hall'))
style(G, 'Quiet Devotion', 'Soft voices behind a soft lead.', LC, T('Worship Pad Harmonies'), D('Backing Vocal | Airy Pads'), E('Airy Stack'), C('Ooh Pad Smooth'), _, HC('Quiet Devotion'), V('Choir Loft'))
# ------------------------------------------------------------------ Backing
BK = 'Backing'
style(BK, 'Wide Doubles', 'Two extra takes, hard left and right.', _, T('Tight Doubles'), D('Backing Vocal | Doubles'), E('Thin Doubles'), C('Tucked Doubles'), _, W('Natural Wide Pair'), V('Backing Stack Plate'))
style(BK, 'Tucked Behind', 'Backing vocals that stay behind the lead.', _, T('Choir Section'), D('Backing Vocal | Stack'), E('Tuck Behind Lead'), C('Stack Glue'), _, MS('Backing Stack'), V('Backing Stack Plate'))
style(BK, 'Ooh Pad', 'Soft sustained oohs.', _, T('Choir Section'), D('Backing Vocal | Airy Pads'), E('Dark Pad'), C('Ooh Pad Smooth'), _, W('Wide Vibrato Pad'), V('Soft Pad Hall'))
style(BK, 'Airy Stack', 'Bright, breathy and wide.', _, T('Pop Stack 3rd and 5th'), D('Backing Vocal | Airy Pads'), E('Airy Stack'), C('Airy Stack'), EX('Airy Pop Lift'), W('Bright Air Doubles'), V('Airy Female Plate'))
style(BK, 'Third Above Soft', 'A quiet harmony a third up.', _, T('Duet Third Above'), D('Backing Vocal | Stack'), E('Tuck Behind Lead'), C('Harmony Bus'), _, HC('Third Above'), V('Backing Stack Plate'))
style(BK, 'Third Below Soft', 'A quiet harmony a third down.', _, T('Choir Section'), D('Backing Vocal | Stack'), E('Tuck Behind Lead'), C('Harmony Bus'), _, HC('Third Below'), V('Backing Stack Plate'))
style(BK, 'Gang Shout', 'A crowd shouting the line.', _, _, D('Backing Vocal | Stack'), E('Gang Shout'), C('Gang Vocal'), _, W('Arena Gang'), V('Club Room'))
style(BK, 'Octave Down Shadow', 'An octave below, kept dark.', _, T('Tight Doubles'), D('Backing Vocal | Doubles'), E('Dark Pad'), C('Tucked Doubles'), _, HC('Octave Down Thickener'), V('Short Tuck Plate'))
style(BK, 'Girl Group Triad', 'Three close voices.', _, T('Pop Stack 3rd and 5th'), D('Backing Vocal | Stack'), E('Airy Stack'), C('Harmony Bus'), _, HC('Girl Group Triad'), V('Classic Lead Plate'))
style(BK, 'Boy Band Triad', 'Three close voices, lower.', _, T('Pop Stack 3rd and 5th'), D('Backing Vocal | Stack'), E('Choir Blend'), C('Harmony Bus'), _, HC('Boy Band Triad'), V('Classic Lead Plate'))
style(BK, 'Quad Stack', 'Four takes from one.', _, T('Tight Doubles'), D('Backing Vocal | Doubles'), E('Thin Doubles'), C('Stack Glue'), _, W('Quad Stack'), V('Backing Stack Plate'))
style(BK, 'Choir Loft', 'A choir behind the song.', _, T('Choir Stack'), D('Backing Vocal | Choir'), E('Choir Blend'), C('Choir Leveler'), _, HC('Choir Loft Wide'), V('Choir Loft'))
# ------------------------------------------------------------------ Ad-Libs And Throws
AD = 'Ad-Libs And Throws'
style(AD, 'Phone Ad-Lib', 'Through a telephone, thrown wide.', _, _, _, E('Telephone Voice'), C('Telephone Crush'), _, MS('Ad-Lib Spread'), V('Telephone Room'))
style(AD, 'Dotted Throw', 'The last word repeats on the dotted eighth.', _, _, D('Rap Vocal | Ad-Libs'), E('Ad-Lib Thin'), C('Ad-Lib Squeeze'), _, _, WE('Dotted Eighth Throw'))
style(AD, 'Quarter Throw', 'The last word repeats on the beat.', _, _, D('Rap Vocal | Ad-Libs'), E('Ad-Lib Thin'), C('Ad-Lib Squeeze'), _, _, WE('Quarter Throw'))
style(AD, 'Reverse Swell In', 'The reverb arrives before the word.', _, _, _, E('Ad-Lib Thin'), C('Ad-Lib Squeeze'), _, _, V('Reverse Swell Hall'))
style(AD, 'Hall Throw', 'An ad-lib into a long hall.', _, T('Tight Ad-Libs'), D('Rap Vocal | Ad-Libs'), E('Ad-Lib Thin'), C('Ad-Lib Squeeze'), _, _, V('Ad-Lib Hall Throw'))
style(AD, 'Wide Ad-Lib Air', 'Ad-libs spread to the sides with a little air.', _, T('Rap Ad-libs'), D('Rap Vocal | Ad-Libs'), E('Ad-Lib Thin'), C('Ad-Lib Squeeze'), _, W('Rap Ad-Lib Wide'), V('Wide Ad-Lib Ambience'))
style(AD, 'Ping-Pong Throw', 'The word bounces side to side.', _, _, D('Rap Vocal | Ad-Libs'), E('Ad-Lib Thin'), C('Ad-Lib Squeeze'), _, _, WE('Ping-Pong Throw'))
style(AD, 'Bloom Throw', 'The word turns into a cloud.', _, _, _, E('Ad-Lib Thin'), C('Ad-Lib Squeeze'), _, _, WE('Reverse Bloom Throw'))
# ------------------------------------------------------------------ Effects And Characters
FX = 'Effects And Characters'
style(FX, 'Robot', 'One note, no feeling.', _, T('Robot Monotone'), _, E('Presence Shelf'), C('Tight Modern Pop'), _, _, V('Short Tuck Plate'))
style(FX, 'Radio 1940', 'A small old radio.', _, _, _, E('AM Radio'), C('Lo-Fi Squash'), ET('Old Cassette'), _, V('Tube Radio Verb'))
style(FX, 'Megaphone', 'Shouted through a horn.', _, _, _, E('Megaphone'), C('Punch Clipper'), K('Gritty Rap Edge'), _, V('Garage Room'))
style(FX, 'Telephone', 'On the line.', _, _, _, E('Telephone Voice'), C('Telephone Crush'), _, _, V('Telephone Room'))
style(FX, 'Walkie Talkie', 'Over.', _, _, _, E('Walkie Talkie'), C('Punch Clipper'), _, _, _)
style(FX, 'Underwater', 'Heard from below the surface.', _, _, _, E('Under Water'), C('Smooth Opto Lead'), _, _, V('Underwater Hall'))
style(FX, 'Chipmunk', 'Small and fast.', _, T('Chipmunk'), D('Female Vocal | Gentle'), E('Pop Shine'), C('Light Touch'), _, _, V('Short Tuck Plate'))
style(FX, 'Giant', 'Very large.', _, T('Giant Voice'), _, E('Baritone Body'), C('Trailer Voice'), _, _, V('Octave Down Cave'))
style(FX, 'Choir Of Robots', 'Many machines singing.', _, T('Choir of Robots'), _, E('Presence Shelf'), C('Stack Glue'), _, _, V('Choir Hall'))
style(FX, 'Angel Shimmer', 'The voice with a halo an octave up.', LC, T('Transparent Lead'), D('Female Vocal | Gentle'), E('Silk Air 16k'), C('Light Touch'), _, _, V('Angel Shimmer'))
style(FX, 'Ghost', 'Only breath.', _, _, _, E('Dark Pad'), C('Breath Monster'), EX('Ghost Voice'), _, V('Reverse Plate Ghost'))
style(FX, 'Whisper Mode', 'The sung line turned into a whisper.', _, _, _, E('Breathy Intimate'), C('Late Night Whisper'), EX('Whisper Mode'), _, V('Whisper Plate'))
style(FX, 'Gated Eighties', 'The reverb that stops dead.', LC, T('Polished Belter'), D('Female Vocal | Medium'), E('Bright Modern'), C('Eighties Power'), _, _, V('Gated Eighties Verb'))
style(FX, 'Infinite Freeze', 'The note held forever behind the singer.', _, _, _, E('Dark Pad'), C('Infinite Sustain'), _, _, V('Infinite Freeze Wash'))
style(FX, 'Seasick', 'Nothing holds still.', _, T('Opera Wobble'), _, E('Formant Wobble'), C('Pumping Vocal FX'), _, W('Seasick Pair'), V('Seasick Plate'))
style(FX, 'Talkbox Glide', 'Notes slide like a talk box.', _, T('Talkbox Glide'), D('Rap Vocal | Melodic'), E('Presence Shelf'), C('Tight Modern Pop'), _, _, V('Slap Room'))
style(FX, 'Lo-Fi Cassette', 'A worn tape.', _, T('Tape Warble Vibrato'), _, E('Tilt Warm'), C('Lo-Fi Squash'), ET('Lo-Fi Wobble'), W('Lo-Fi Wobble Double'), V('Lo-Fi Spring'))
style(FX, 'Monster Room', 'Something large in a small room.', _, T('Giant Voice'), _, E('Baritone Body'), C('Breath Monster'), K('Gritty Rap Edge'), _, V('Throat Monster Room'))
# ------------------------------------------------------------------ Fix It
F = 'Fix It'
style(F, 'Phone Recording Rescue', 'Recorded on a phone: cleaned, filled out, levelled.', CL('Phone Recording'), _, D('Vocal Problem Solving | Bright Condenser'), E('Laptop Mic Rescue'), C('Phone Call Clarity'), _, _, V('Barely There'))
style(F, 'Bedroom Room Remover', 'An untreated bedroom taken out of the take.', CL('Bedroom Booth'), _, D('Female Vocal | Medium'), E('Boxy Room Cut'), C('Even Every Word'), _, _, V('Studio Booth Room'))
style(F, 'Harsh Mic Tamer', 'A cheap bright microphone made bearable.', LC, _, D('Vocal Problem Solving | Bright Condenser'), E('Harsh 3k Dynamic'), C('Smooth Opto Lead'), K('Soft Tube Polish'), _, V('Natural Air'))
style(F, 'Muffled Mic Lift', 'A dull recording opened up.', LC, _, D('Female Vocal | Gentle'), E('Muffled Mic Lift'), C('Light Touch'), K('Airy Glow'), _, V('Natural Air'))
style(F, 'Boomy Close Mic', 'Too close to the microphone: the boom taken out.', LC, _, D('Male Vocal | Gentle'), E('Proximity Fix'), C('Even Every Word'), _, _, V('Natural Air'))
style(F, 'Plosive Guard', 'Pops on P and B kept out.', LC, _, D('Vocal Problem Solving | Harsh Plosive T'), E('Plosive Guard Dynamic'), C('Even Every Word'), _, _, V('Natural Air'))
style(F, 'Whistling S', 'A whistle on every S.', LC, _, D('Whistling S'), E('Whistle Notch'), C('Light Touch'), _, _, V('Natural Air'))
style(F, 'Hum And Buzz', 'Mains hum under the take.', CL('Hum Only Auto'), _, D('Female Vocal | Gentle'), E('Low Rumble Remove'), C('Light Touch'), _, _, V('Natural Air'))
style(F, 'Noisy Room', 'Fan, street or air conditioning behind the voice.', CL('Broadband Strong'), _, D('Female Vocal | Gentle'), E('Clean Up'), C('Even Every Word'), _, _, V('Natural Air'))
style(F, 'Breath Control', 'Breaths turned down, not cut out.', LC, _, D('Female Vocal | Gentle'), E('Breath Lows Dynamic'), C('Even Every Word'), EX('Medium Reduce'), _, V('Natural Air'))
style(F, 'Podcast Clean', 'Speech: clean, even, close.', CL('Podcast Voice'), _, D('Voice-Over | Podcast'), E('Podcast Clean'), C('Voice-Over | Podcast Clean'), _, _, V('Podcast Space'))
style(F, 'Broadcast Voice', 'The radio announcer.', CL('Voiceover Polish'), _, D('Voice-Over | Broadcast'), E('Broadcast Voice'), C('Voice-Over | Broadcast Voice'), K('Broadcast Announcer'), _, V('Spoken Word Air'))
style(F, 'Audiobook', 'Hours of even, natural speech.', CL('Voiceover Polish'), _, D('Audiobook'), E('Audiobook Natural'), C('Audiobook Even'), _, _, V('Barely There'))
style(F, 'Mouth Clicks', 'Clicks and lip smacks taken out.', CL('Mouth Clicks'), _, D('Female Vocal | Gentle'), E('Clean Up'), C('Light Touch'), _, _, V('Natural Air'))
# ------------------------------------------------------------------ Natural
NA = 'Natural'
style(NA, 'Just Polish', 'The voice as it is, a little better: invisible tune, light everything.', LC, T('Invisible Fix'), D('Female Vocal | Gentle'), E('Clean Up'), C('Light Touch'), _, _, V('Natural Air'))
style(NA, 'Classic Strip', 'What a console channel and a plate do.', LC, _, D('Male Vocal | Medium'), E('Polished Lead'), C('Smooth Opto Lead'), K('Console Presence'), _, V('Classic Lead Plate'))
style(NA, 'Warm And Sweet', 'Body and a soft top.', LC, T('Studio Natural'), D('Female Vocal | Gentle'), E('Warm Body'), C('Smooth Opto Lead'), K('Warm Tape Lift'), _, V('Warm Ambience'))
style(NA, 'Cut Through', 'Presence, so it is heard in a dense mix.', LC, T('Transparent Lead'), D('Female Vocal | Strong'), E('Air and Presence'), C('Bright Pop Punch'), K('Console Presence'), _, V('Short Tuck Plate'))
style(NA, 'Airy Modern', 'Lots of top, still smooth.', LC, T('Transparent Lead'), D('Airy Keep'), E('Super Air 25k'), C('Light Touch'), K('Airy Glow'), _, V('Airy Female Plate'))
style(NA, 'Silky Mids', 'The middle smoothed out.', LC, T('Gentle Pitch Assist'), D('Female Vocal | Gentle'), E('Female Vocal | Harsh Tamer Dynamic'), C('Silky Opto'), _, _, V('Velvet Chamber'))
style(NA, 'Tape Classic', 'Through a tape machine.', LC, _, D('Vintage Vocal | Tape Era'), E('Tilt Warm'), C('Tube Leveler'), ET('Vocal Warmth'), W('Tape Double Track'), V('Vintage Steel Plate'))
style(NA, 'Big Vox Verb', 'A dry voice in front of a very large reverb.', LC, T('Transparent Lead'), D('Female Vocal | Medium'), E('Polished Lead'), C('Radio Ready Lead'), _, _, V('Huge Epic Hall'))
style(NA, 'Jazz Close', 'Close, warm, untouched phrasing.', LC, T('Jazz Phrasing'), D('Male Vocal | Crooner'), E('Crooner Velvet'), C('Crooner'), _, _, V('Small Chamber'))
style(NA, 'Classical Legato', 'A trained voice in a hall.', _, T('Classical Legato'), D('Female Vocal | Soft S Only'), E('Gentle Air 12k'), C('Gentle Glue'), _, _, V('Concert Hall Lead'))
style(NA, 'Low Voice', 'For a low voice: weight kept, mud out.', LC, T('Low Voice Natural'), D('Baritone'), E('Baritone Body'), C('Smooth Opto Lead'), _, _, V('Thick Male Plate'))
style(NA, 'High Voice', 'For a high voice: air kept, edge off.', LC, T('Soprano Natural'), D('Airy Keep'), E('Air and Presence'), C('Light Touch'), _, _, V('Airy Female Plate'))

def main():
    cat = json.load(open(sys.argv[1]))
    names = {p['name']: [x['name'] if isinstance(x, dict) else x for x in p.get('presets', [])] for p in cat}
    def resolve(plugin, q):
        ps = names.get(plugin)
        if ps is None: sys.exit('no plug-in "%s"' % plugin)
        if q in ps: return q
        m = [x for x in ps if x.endswith(' | ' + q)]
        if len(m) == 1: return m[0]
        if len(m) > 1: errs.append('"%s" in %s could be: %s' % (q, plugin, ', '.join(m))); return q
        errs.append('no preset "%s" in %s' % (q, plugin)); return q
    errs = []
    seen = set()
    for s in S:
        if s['name'] in seen: sys.exit('two styles called ' + s['name'])
        seen.add(s['name'])
        s['slots'] = [None if x is None else (x[0], resolve(x[0], x[1])) for x in s['slots']]
    if errs: sys.exit('\n'.join(sorted(set(errs))))
    esc = lambda t: t.replace('\\', '\\\\').replace('"', '\\"')
    with open(os.path.join(ROOT, 'Source', 'SqSirenwingStyles.h'), 'w') as f:
        f.write('#pragma once\n// Sirenwing\'s styles (generated by scripts/gen_sirenwing_styles.py from the real catalogue; do not edit by hand).\n'
                '// Eight stages: Clean, Tune, De-Ess, Tone, Dynamics, Colour, Doubles, Space. An empty plug-in name is a stage left off.\n#include <vector>\n\n'
                'namespace SirenStyles\n{\n    struct Slot { const char* plugin; const char* preset; };\n    struct Style { const char* name; const char* category; const char* description; Slot slots[8]; };\n'
                '    inline const std::vector<Style>& styles()\n    {\n        static const std::vector<Style> s {\n')
        for s in S:
            slots = ', '.join('{ "%s", "%s" }' % (esc(x[0]), esc(x[1])) if x else '{ "", "" }' for x in s['slots'])
            f.write('            { "%s", "%s", "%s", { %s } },\n' % (esc(s['name']), esc(s['category']), esc(s['desc']), slots))
        f.write('        };\n        return s;\n    }\n}\n')
    with open(os.path.join(ROOT, 'Source', 'SignaturePresetsSirenwing.inl'), 'w') as f:
        f.write('        // generated by scripts/gen_sirenwing_styles.py - one Sirenwing preset per style\n        { "Sirenwing", {\n')
        f.write(',\n'.join('            B ("%s", {  }, { { "style", %d } }, {  })' % (esc(s['name']), i) for i, s in enumerate(S)))
        f.write('\n        } },\n')
    print(len(S), 'styles in', len(set(s['category'] for s in S)), 'banks')
main()
