# Dark Matter Techno Patterns (DM-AMPER-P 2.4)

Fork van AmperBeats 1.0.1 (Zedehzedeh/AmperBeats, MPL-2.0; fm1-base/felucca-bsp),
commit e0d1b8b803a907fc8c15beac7852a3de3a4e77f4. Maker: Dark Matter.
Identiteit FM-1_93200 (id_prefix FM-1_932; upstream FM-1_2673..).

Wijzigingen: Dark Matter-logo-splash "TECHNO PATTERNS / DM-AMPER-P 0.1",
industriële sample-set ingebouwd (eigen synthese: acid/steel/drone/fm-blip/perc;
metallic samples van de maker/bassstab/bassline; 22050 Hz mono), geen kick,
8 presets (patterns 1-8: intro/groove/peak/break/groove2/peak2/break2/outro,
135 BPM F mineur, acid-tune-locks, filter-LFO's, delay/reverb, naam op scherm),
start op groove, zachte compressor zonder sidechain,
MIDI clock-in (USB+TRS, FA/FB/FC; 1 s geen F8 = weer master).
Eerste DM-boot zet presets 1-8 en compressor-defaults; daarna eigen patronen.
Bestaande samplebank in flash houdt voorrang boven de ingebouwde set.
Privé testbuild: samples van de maker niet publiceren tot rechten duidelijk zijn.

v0.2: 16 presets (1-8 als 0.1 + 9 intro2, 10 groove3, 11 groove4, 12 peak3,
13 peak4, 14 fill, 15 rebuild, 16 transit), meer locks/conditions/retrigs,
polymeter tracklengtes (metal/stab 12/14), uur-setkaart in installatienotitie.
Seeding vult alleen lege plekken (rsv 0xD2): eigen 0.1-patronen blijven staan.
De maker testte 0.1 beide units samen: "dit is het".

v0.3: rolcorrectie De maker: Patterns = alleen techno sounds/metal, geen beatrol
(ritme van Beats-unit). Nieuw samplepack mp3-files.zip (19 MP3, rechten onbekend,
prive): 16 slots 22050 Hz mono (8 tracks acid/fm-metal/pipe/chain/steam/glitch/
drone-loop/screech + acidhot/door/grind/press/arcs/hall-loop/harsh/ghost via
CC19-locks), 8,90 s totaal, image 546692 B. 16 presets herschreven als
sound-lagen; FILL = screech/glitch-overgang, geen perc-roll. Eerste 0.3-boot
forceert preset-update 1-16 (rsv 0xD3, backup nodig; NPAT=16 dus geen plekken
buiten 1-16). Niet gebruikt: sub drone, transformer hum, whisper (bankruimte).

v0.3.1: fix samplebank-voorrang. De maker hoorde in Patterns 0.3 niets van
mp3-files.zip: een bestaande AmperBeats-bank in flash (0x97000, geldig FDSB)
verving de ingebouwde SMP-set volledig (eng_bank_set in bank_load).
Nu wordt de flash-bank genegeerd (bank_load zet altijd eng_bank_set(0);
upload/wissen via Sample Workshop geblokkeerd, oude bank blijft in flash
staan maar speelt niet). Presets/samples exact als 0.3, rsv blijft 0xD3
(geen nieuwe preset-overschrijving). Hosttest: geldige oude bank in
gesimuleerde flash + reboot -> expect bank 0 (voor fix: bank 1).

v0.4: De maker hoorde de 0.3-samples wel op de andere FM-1 (oude flash-bank
op unit 1 dus bevestigd als oorzaak), maar vond het resultaat niet mooi:
te letterlijk foley. 0.4 = echte industriele techno-sounds: kern eigen
synthese gestemd op F (acid303, FM-metal stab, distorted Fm-chord stab,
squelch; FFT F2/F3), het samplepack van de maker alleen zwaar bewerkt als laag
(bandpass-resonantie op F-harmonischen, saturatie, bitcrush, pitch-shift
hum 50Hz->F1, korte envelopes). Tracks: acid/fmstab/indchord/squelch/
metalhit/darkdrone/texture/screech + acidhot/fmstab2/chord2/glitch-metal/
press-stab/hall-drone/harsh/ghost via CC19. Presets als muzikale lagen:
hypnotische acid met tune-locks F/Ab/C/Eb, stabs off-beat, screech alleen
overgang. Bank-fix blijft (flash-bank genegeerd). Marker 0.4, rsv 0xD4
forceert preset-update 1-16 (backup). Generator: tools/gen_dm_patterns04.py.

v0.4.1: De maker testte Beats 0.3.1 goed, Patterns 0.4 "flink overstuurd".
Oversturing eruit, sounds/presets behouden: sample-saturatie fors lager
(acid 1.6/2.2->0.7/0.9, fmstab 1.8->0.8, indchord 3.0->1.0, squelch
2.0->0.8 + crush 5/4->7/2, metalhit crush 6/2->8/1, drone 1.4->0.7,
screech 2.4->0.9, glitch crush 4/5->7/2, press 2.6->1.0), sample-peaks
0.85-0.92 -> 0.56 (-5 dB; texture/ghost 0.48), donkerder filters,
track-drive CC81 26-48 -> 8-14, filter-peaks max ~104, compressor
thr 100->112, ratio 4:1->2:1, makeup 16->0, wet 80->50.
Host-render: groove peak -21,4 dBFS, peak13 -16,6 dBFS (was -13,9 groove).
Marker 0.4.1, rsv 0xD5 forceert preset-update (backup). Generator:
tools/gen_dm_patterns041.py. Beats ongewijzigd.

v0.4.2: De maker testte 0.4.1 "te schoon en te zacht, melodielijn niet vol
genoeg" (Beats 0.3.1 goed, ongewijzigd). Middenweg: sample-saturatie/drive
halfway terug (acid 0.7->1.1, indchord 1.0->1.8, squelch 0.8->1.3, crush
mild), samples langer (acid 0.42s, fmstab 0.44s, chord 0.58s), track
levels/drive CC81/sends omhoog, compressor 2:1 glue lichte makeup.
Melodie voller: groove/peak acid 10-13 steps, fmstab/squelch antwoordlijn
met tune-locks, chord 0+8, delay/reverb voller; intro/break rustig.
Host-render: groove peak -14,6 dBFS, peak13 -13,1 dBFS (0.4.1: -21,4/-16,6;
0.4 groove -13,9 maar overstuurd). Marker 0.4.2, rsv 0xD6 forceert
preset-update (backup). Generator: tools/gen_dm_patterns042.py.

v0.5: De maker testte 0.4.2 "nog te braaf en niet industrieel genoeg"
(Beats 0.3.1 goed, ongewijzigd). Les: industrieel uit klankkleur, niet
uit volume-oversturing. Sounds wezenlijk rauwer/donkerder/metaalachtiger:
acid wavefold + resonantie-squelch (q 0.16/0.11, snelle env, sub), fmstab/
metalhit meer inharmonische FM-partials + ring-mod + staal-resonanties
(pipe/chain/grinder hoorbaar), indchord donkerder (LP 1450, detune
0.994/1.006, Db + Gb-wrijving, deur/pers), squelch/glitch crush 4/5-6,
drone/texture donkerder met hum/sub/hall. Saturatie boven 0.4.2 richting
0.4 (acid 1.8/2.3, chord 2.4, squelch 2.0), drive CC81 omhoog (acid 36,
fmstab 30, chord 40, squelch 34, metal 26), maar sample-peaks 0.50->0.42
(texture/ghost 0.38), track-levels iets omlaag, compressor makeup 6->4:
schone gain staging. Melodiedichtheid/volheid 0.4.2 behouden (steps/locks
ongewijzigd). FFT-pieken F2/F3/F1 bevestigd. Host-render: groove peak
-15,7 dBFS, peak13 -13,8 dBFS, geen clipping (0.4.2: -14,6/-13,1).
Marker 0.5, rsv 0xD7 forceert preset-update (backup), bank-fix en
clock-in behouden, identiteit FM-1_93200. Generator:
tools/gen_dm_patterns05.py. DM-hosttest geslaagd; upstream-suite 4 ok /
19 fail, zelfde als 0.4.x (alleen DM-defaults). Hardwaretest nog nodig.

v0.6: De maker testte 0.5 "al iets beter, nog niet helemaal goed
genoeg, nog wat onsamenhangend" (Beats 0.3.1 goed, ongewijzigd).
Industriele klankkleur van 0.5 behouden, samenhang toegevoegd:
een acid-hoofdlijn-motief F F Ab Eb | F F C Ab (stappen
0,2,3,6,8,10,11,14) in alle 16 presets (intro/break skelet,
peak + noten 5/13), tune-locks alleen F/Ab/C/Eb, Db/Gb-wrijving
uit chord/drone/hall/ghost verwijderd (generator
tools/gen_dm_patterns06.py, chord-detune smaller), max 4 lagen
per preset (acid voorop + een antwoord fmstab/squelch/chord +
drone-bed + hooguit metal-accent stap 15; glitch/screech alleen
fill/break/transit), call-and-response antwoord op stappen 4/12,
geen polymeter/probability/swing (DM_COND/DM_LEN leeg, swing 0),
glue via gedeelde delay/reverb-sends, gecoordineerde filter-locks
(acid opent op 3/11, antwoord minder), compressor 2:1 wet 75
makeup 14, levels acid 112 voorop (peak 118-120). Host-render:
groove peak -16,3 dBFS, preset 13 PEAK 4 -15,5 dBFS, geen
clipping (0.5: -15,7/-13,8 met meer losse lagen). Marker 0.6,
rsv 0xD8 forceert preset-update (backup), bank-fix en clock-in
behouden, identiteit FM-1_93200. DM-hosttest geslaagd (motief-
seq, geen polymeter, externe clock, oude bank genegeerd);
upstream-suite 4 ok / 19 fail, zelfde als 0.5 (alleen
DM-defaults). Hardwaretest nog nodig.

v0.7: De maker testte 0.6 "samenhangend, maar te leeg of te braaf" en
vroeg meer percussie erbij, geen kicks, ratelende trommeltjes (Beats
0.3.1 goed, ongewijzigd). Motief F F Ab Eb | F F C Ab, call-and-response,
grid en gedeelde FX van 0.6 behouden, voller/rauwer aangevuld:
groove/peak acid dichter (ghost 5/13, peak ook 1/9, octaaf-accenten
F+12 op 11 in groove3/peak3/4), antwoordlaag op 4/7/12/15, INDCHORD
als donkere onderlaag op 0/8 in groove/peak, drone+texture-bed voller
(texture ook in groove/peak, zachter), drive/resonantie/saturatie een
stap omhoog (generator tools/gen_dm_patterns07.py, sample-peaks
0.42->0.48), filter-locks agressiever (peak 118), delay-throws op
accenten 3/11, reverb groter maar strak in peak, levels omhoog,
compressor-glue makeup 10 wet 78. Percussie zonder kick op spoor 5
in de gaten van het motief: nieuw TOMF (synth-tom F3->F2, staallaag,
slot 10, was chord2) en RATTLE (chain/steam/grinder-shaker, slot 12,
was press-stab) via CC19-locks; rattle op 1/5/9 met retrig-ratels
(CC126/127), metalhit rim/cowbell op 7, tom op 13/15 met retrig,
FILL = tom-roll 10-15 oplopende toonhoogte + retrigs tot 6x,
intro/break spaarzaam (7/15). Geen polymeter/probability/swing.
343 locks, max 37 per patroon (NLOCK 40). Host-render: groove peak
-13,4 dBFS, preset 13 PEAK 4 -12,1 dBFS, geen clipping (0.6:
-16,3/-15,5). Marker 0.7, rsv 0xD9 forceert preset-update (backup),
bank-fix en clock-in behouden, identiteit FM-1_93200, image 485220 B.
DM-hosttest geslaagd (groove seq 28013/37008/257/41602, externe clock,
oude bank genegeerd); upstream-suite 4 ok / 19 fail, zelfde als 0.6
(alleen DM-defaults). Hardwaretest nog nodig.

v0.8: De maker testte 0.7: "de 303 acidbass is te overheersend.
Laat de acidbass standaard envelop hold 21 en dec 48 en drv 9
beginnen. Extra percussie mag ook nog" (Beats 0.3.1 ongewijzigd).
Acidbass spoor 1 (AMP/ENV: CC79 HOLD, CC80 DEC, CC81 DRV) start
in alle 16 presets exact op HOLD 21 / DEC 48 / DRV 9 via DM_TRK;
geen enkele lock op CC79/80/81 voor spoor 0. Acid level 116->96
(peak 122/124->104/106), filter/reso/filter-env/sends omlaag,
filter-locks 112/118->100/106, delay-throws 88/96->72/80;
antwoord/chord/percussie levels omhoog (104/92/100/104).
Extra percussie zonder kick: metal-ghosts op 4/12 in groove/peak
(CC95-lock 72/76), groove 4 percussie als groove, REBUILD +
rattle 1/9 + ghost 4, FILL + rattle 11, peak rattle-retrigs
3x->4x. Intro/break spaarzaam. Motief/samenhang behouden.
376 locks, max 39 per patroon (NLOCK 40). Host-render: groove
peak -14,3 dBFS, preset 13 PEAK 4 -13,6 dBFS, geen clipping
(0.7: -13,4/-12,1). Marker 0.8, rsv 0xDA forceert preset-update
(backup), bank-fix en clock-in behouden, identiteit FM-1_93200,
image 485392 B. DM-hosttest geslaagd incl. cc0_79=21, cc0_80=48,
cc0_81=9 in groove, na reboot en in alle 16 presets (SEQ+witte
toets script); upstream-suite 4 ok / 19 fail, zelfde als 0.7
(alleen DM-defaults). Hardwaretest nog nodig.

v0.9: De maker testte 0.8: percussie te weinig; bassline erbij,
anders dan de 303 acid bass (Beats 0.3.1 ongewijzigd). Acid blijft
exact HOLD 21 / DEC 48 / DRV 9 in alle presets, niet overheersend;
motief/samenhang behouden, geen kick. Meer percussie: spoor 5
level 104->118 (peak 120), drive/filter omhoog, dichtere
metal/tom/rattle-stappen groove (9) en peak (11), retrig-ratel op
stap 9, FILL rattle-opbouw 1/4/7/9 voor tom-roll, intro/break
hoorbaarder (rattle op 11) maar spaarzaam. Tweede percussie-
accentlaag op het ongebruikte antwoordspoor (squelch-spoor bij
fm-stab-presets en omgekeerd): RATTLE via pattern-CC19=12 op
2/6/10/14, pan links, retrig op 14. Bassline op spoor 8 via
pattern-CC19=9: slot 9 FMSTAB2 -> BASSLN (generator
tools/gen_dm_patterns09.py; diepe ronde sub sine F1+F2, lichte
saturatie, LP 300, geen resonantie/squelch, FFT-piek 44,4 Hz,
peak 0.52), rolling off-beat 2/6/10/14 (F...Eb-lock), peak paren
2/3/6/7/10/11/14/15 (Ab/Eb/C-locks), intro/break 10/14 spaarzaam;
screech alleen nog lock in break/fill/transit. Lock-ruimte in
peak vrijgemaakt: acidhot/fmstab2- en antwoord-filter-locks eruit.
433 locks, max 39 per patroon (NLOCK 40). Host-render: groove
peak -12,5 dBFS, preset 13 PEAK 4 -13,2 dBFS, geen clipping
(0.8: -14,3/-13,6). Marker 0.9, rsv 0xDB forceert preset-update
(backup), bank-fix en clock-in behouden, identiteit FM-1_93200,
image 483172 B. DM-hosttest geslaagd incl. cc0_79=21, cc0_80=48,
cc0_81=9 in groove, na reboot en in alle 16 presets (SEQ+witte
toets script, 80 expects ok) + cc7_19=9 (bassline) en cc4_95=118;
upstream-suite 4 ok / 19 fail, zelfde als 0.8 (alleen DM-defaults).
Hardwaretest nog nodig.

v0.9.1: De maker testte 0.9 "bijna goed", maar INDCHORD geen mooi
geluid (Beats 0.3.1 ongewijzigd). Alleen INDCHORD vervangen:
slot 2 / spoor 3 = STEELPAD (generator tools/gen_dm_patterns091.py;
alle andere 15 samples byte-identiek aan 0.9 geverifieerd).
STEELPAD = donkere holle industriële pad/stab, één gestemde F-toon
(sine F2 detune-beating + holle C3/F3-harmonischen, FFT-piek
87,9 Hz; tune-lock stap 8 -> Ab), inharmonische FM-staalpartialen
+ staalresonantie uit het samplepack van de maker (pipe/door/FM-metal bandpass
op F-harmonischen) als laag, trage attack 75 ms + beweging,
donker LP 820, lichte saturatie 1.25, geen vol distorted akkoord,
geen distortion-wash, peak 0.48, 0.58 s als INDCHORD. Stappen
exact als 0.9; level 92->100, filter 76->72, drive 44->18.
CHORD2-slot bestaat niet meer (slot 10 = TOMF sinds 0.7), dus
geen variant-slot. Rest exact 0.9: percussie, BASSLN spoor 8,
acid HOLD 21 / DEC 48 / DRV 9 alle presets (host-verifieerd
SEQ+witte toets, 96 expects ok), motief, geen kick.
Host-render: groove peak -12,7 dBFS, preset 13 PEAK 4 -13,1 dBFS,
geen clipping (0.9: -12,5/-13,2). Marker 0.9.1, rsv 0xDC forceert
preset-update (backup), bank-fix en clock-in behouden, identiteit
FM-1_93200, image 483176 B. DM-hosttest geslaagd; upstream-suite
4 ok / 19 fail, zelfde als 0.9 (alleen DM-defaults).
Hardwaretest nog nodig.

v0.9.2: De maker extra wens bij 0.9.1: "maak er mooie
aansluitende patterns van" (Beats 0.3.1 ongewijzigd).
Sounds/levels/percussie/BASSLN exact 0.9.1, acid HOLD 21 /
DEC 48 / DRV 9 alle presets, geen kick; alleen overgangen
muzikaal gemaakt als set-route 1 INTRO -> 9 INTRO 2 -> 2 GROOVE
-> 10 GROOVE 3 -> 5 GROOVE 2 -> 11 GROOVE 4 -> 3 PEAK ->
12 PEAK 3 -> 14 FILL -> 4 BREAK -> 7 BREAK 2 -> 15 REBUILD ->
16 TRANSIT -> 6 PEAK 2 -> 13 PEAK 4 -> 8 OUTRO. Elke preset
behalve outro eindigt met acid+bassline Eb-pickup stap 14
(acid-lock 72->90; break/fill/transit pickup erbij, fill met
delay-throw) + percussie-tom/retrig-brug stap 15; volgende
preset lost op met acid F + steelpad/drone stap 0. STEELPAD
verbindende laag: stap 8 Ab-lock nu ook intro/intro2/break/
transit, stap 0 F slottoon outro; texture-bed door FILL.
Acid-filter ramp langs route 70-78-88-92-94-96-100-102,
fill 98, break 78/74 + meer delay/reverb, rebuild 88,
transit 82, peak 100/104, outro 66. 441 locks, max 39.
Host-render: groove peak -13,4 dBFS, preset 13 PEAK 4
-13,2 dBFS, geen clipping. Marker 0.9.2, rsv 0xDD forceert
preset-update (backup), bank-fix en clock-in behouden,
identiteit FM-1_93200, image 483232 B. DM-hosttest geslaagd
incl. cc0_79=21, cc0_80=48, cc0_81=9 + steelpad-seq in alle
16 presets (80 expects ok); upstream-suite 4 ok / 19 fail,
zelfde als 0.9.1 (alleen DM-defaults). Hardwaretest nog nodig.

v1.0 TEST (Ghost Obelisks-stijl, naast 0.9.2; De maker vroeg
dezelfde soort geluiden als Ah Dek Ghost Obelisks + THE TOWER en
keurde testversie goed; uitvoeringstoestemming 2026-12-29):
8 sporen als synthkolommen, cutoff per kolom als hoofdinstrument
(zwarte toets = spoor, EDIT -> FILTER FREQ knop 1, wit 9-16 =
mute). Presets starten lagen deels gesloten: basis-cutoffs
acid 86->78, fmstab 98->84, steelpad 72->62, squelch 94->80,
percussie 108->94, drone/texture 66->58/56, screech 86->78;
preset-cutoffs acid -10, antwoord -14, drone -6, steelpad-fill
104->88, rattle 106->92, bassline 62->56; levels antwoord/
steelpad +2 compensatie. Filter-locks plafond lager (acid
84/92/98, antwoord 92): accent-opening, De maker draait zelf
verder open. Trage filter-LFO per kolom (CC105 dest FILTER=21,
diepte 70-74, snelheid percussie 1/4, squelch 1/2, fmstab
1 maat, acid 2, steelpad/drone 4, texture 8 maten; BASSLN-sub
zonder LFO). Let op: oude LFO dest 14 was pitch, nu echt filter.
Sounds/steps/route/Eb-pickups/STEELPAD/ratelpercussie/BASSLN
exact 0.9.2, acid HOLD 21 / DEC 48 / DRV 9 alle presets
(host-check 82 expects ok), geen kick. Geen DJ-masterfilter in
engine; overgang = presetwissel + mutes + cutoff per laag.
Host-render groove peak -12,7 dBFS, preset 13 PEAK 4 -12,3 dBFS
(0.9.2: -13,4/-13,2), geen clipping. Marker DM-AMPER-P 1.0,
rsv 0xDE forceert preset-update 1-16 (backup), bank-fix en
clock-in behouden, identiteit FM-1_93200, image 483272 B,
.fwsc 616816 B SHA-256
c39b46f26e37d889bdb5bc497a2ddf022882b05d4b4f366310c16dac514d8483.
DM-hosttest geslaagd; upstream-suite 4 ok / 19 fail, zelfde als
0.9.2 (alleen DM-defaults). NIET gepubliceerd; hardwaretest nodig.
0.9.2 blijft benchmark/release.

v1.1 TEST (Ah Dek-klankkleuren, naast goedgekeurde 1.0;
De maker keurde 1.0 op 2026-12-30 op hardware goed als
"perfect" en koos "Maak nu Ah Deks geluiden na"): alleen
samples opnieuw gebouwd (tools/gen_dm_patterns11.py, eigen
synthese + het samplepack van de maker, geen audio uit video) richting
Ghost Obelisks/THE TOWER-wereld. Acid donkerder/holler met
meer sub en tragere filter-env; FMSTAB dieper (sub-partial,
langere decay 0.44->0.56s, minder harsh staal); STEELPAD
donkerder (LP 820->640), tragere attack/beweging, langer;
SQUELCH vocaler, minder crush; METALHIT/RATTLE/TOMF droger
en lager; DARKDRN/TEXTURE/HALLDRN dieper/donkerder, minder
steam-hiss; SCREECH/HARSH donkerder; BASSLN ronder/langer
(0.36->0.44s). Sample-pieken op RMS-balans bijgesteld
(acid 0.43, rattle 0.36, screech/harsh 0.54). Speelwijze,
steps, route, cutoffs, filter-LFO's, levels exact 1.0
(app.c-diff alleen marker/rsv/commentaar); acid HOLD 21 /
DEC 48 / DRV 9, geen kick. Host: DM-test geslaagd (41
expects), upstream-suite 4 ok / 19 fail als 1.0. Host-render
groove peak -12,8 dBFS, preset 13 PEAK 4 -12,1 dBFS, geen
clipping; solo-RMS per spoor binnen ~1 dB van 1.0, acid
groeit het minst (+0,3 dB, niet dominant). Marker
DM-AMPER-P 1.1, rsv 0xDF forceert preset-update 1-16
(backup), bank-fix en clock-in behouden, identiteit
FM-1_93200-familie (pakket FM-1_932010100), image 498272 B,
.fwsc 616816 B SHA-256
fce0c72c44570f392d1f1636b4fb60c1f3ae9a32a47494d5a164b7a0d0657f17.
ZIP release/dark-matter-techno-patterns-amper-1.1.zip
541029 B. 1.0 blijft benchmark.

## Patterns 1.2 HARD TEST (2026-12-30, naast gepubliceerde 1.1)
De maker koos "Maak een hardere testversie in deze stijl" bij
"Dark Matter Techno: Heavy Distortion Session"
(https://youtu.be/82hOZR3SMFc). Benaderd met eigen synthese +
samples van de maker (tools/gen_dm_patterns12.py), geen audio uit
de video, geen exacte kopie. Alleen samples rauwer/
hypnotischer: meer drive/fold/crush op FMSTAB, STEELPAD,
SQUELCH, METALHIT, DARKDRN, TEXTURE, SCREECH/HARSH, TOMF,
RATTLE (piek 0,36->0,38), HALLDRN, GHOSTTX, BASSLN.
Speelwijze/steps/route 1-9-2-10-5-11-3-12-14-4-7-15-16-6-13-8/
cutoffs/filter-LFO/levels exact 1.1 (app.c-diff alleen
marker/rsv/commentaar); acid HOLD 21 / DEC 48 / DRV 9 en
sample-RMS vrijwel gelijk (0,147->0,148, niet dominant),
geen kick, rolling BASSLN apart. Sample-pieken gelijk aan 1.1.
Host: dm.txt ok (4 ok / 19 upstream-fail door DM-defaults,
als 1.1). Host-render groove peak -12,4 dBFS (1.1: -12,8),
preset 13 PEAK 4 -12,7 dBFS (1.1: -12,1), geen clipping.
Marker DM-AMPER-P 1.2, rsv 0xE0 forceert preset-update 1-16
(backup), bank-fix en clock-in behouden, identiteit
FM-1_93200-familie (pakket FM-1_932010200), image 498272 B,
.fwsc 616816 B SHA-256
1b9b73790dec58ace2c2c7cf72ddf470661d7d1ad12ea087fc953f0a014b1a32.
ZIPs release/dark-matter-techno-patterns-amper-1.2.zip en
gecombineerd release/dark-matter-hard-testpaar-beats-1.1-patterns-1.2.zip.
gepubliceerde benchmark.

## Patterns 2.0 DJ TEST (2026-12-31, naast live 1.1 en goedgekeurd hard 1.2)
De maker testte hard paar Beats 1.1 + Patterns 1.2 op hardware
("1.1 en 1.2 zijn goed") en vroeg testversies in Beats/Patterns-
stijl gebaseerd op derden THE LAST DJ SYNTH. Eigen implementatie
op AmperBeats-fork, geen materiaal van derden-code/geluiden/teksten (All rights
reserved); alleen functionele speelideeen vertaald. Samples
byte-identiek aan 1.2, presets/steps/levels/route/laagspelen
exact 1.2, geen kick, acid HOLD 21/DEC 48/DRV 9 in alle 16
presets host-geverifieerd (64 expects), BASSLN apart.
Nieuw: DJ-modus (ARP buiten REC toggelt; in REC blijft ARP
TRIG-menu). Zwarte toetsen 1-8 = punch-in vasthouden:
GATE/CRUSH/LOWCUT/DROP(alleen DARKDRN spoor 6)/WASH/ROLL/
PUMP/DRIVE, combineerbaar, post-compressor in engine.
Knop 1 in DJ-modus zonder menu = masterfilter (127 open);
buiten DJ exact laagspelen (zwart=spoor, EDIT->FILTER knop 1,
wit 9-16 mute, SEQ+wit preset), SELECT kiest ook in DJ spoor.
Presetnamen: PEAK HEAVY, FILL BREAK (kit-delen).
Niet haalbaar: echo/looper/song-mode (RAM+pool vol; echo-buffer
gaf overflow/headroom-fail, vervangen door DRIVE), 12 tracks,
tape-stop/reverse. Host: dm.txt ok incl. DJ expects; upstream
identiek aan 1.2. Host-render groove peak -12,4 dBFS,
PEAK4 -12,8/-25,0, geen clipping.
Marker DM-AMPER-P 2.0, rsv 0xE3 forceert preset-update 1-16
(backup), identiteit FM-1_932020000, image 500804 B,
.fwsc 616816 B SHA-256
620f19642d2e452b17aa601075bcee7e2b40b4ad9565886cf5cfc92002a7bc49.
ZIPs release/dark-matter-techno-patterns-amper-2.0.zip en
gecombineerd release/dark-matter-dj-testpaar-beats-2.0-patterns-2.0.zip.

## Patterns 2.1 DJ UX TEST (2026-12-31, naast live 1.1, hard 1.2, DJ 2.0)
De maker testte Beats 2.0 + Patterns 2.0 op hardware, was niet
tevreden: "Ik vind de interface en het gebruikersgemak van the
last dj veel fijner werken". 2.1 = UX eerst, eigen implementatie
van de functionele principes (geen materiaal van derden-code/geluiden/teksten/
schermen). Samples byte-identiek aan hard 1.2 (cmp), presets/
steps/levels/route/laagspelen exact, acid HOLD 21/DEC 48/DRV 9
alle presets, geen kick, bank-fix/clock-in.
UX 2.0 -> 2.1: ARP-DJ-modus weg; zwarte toetsen 1-11 ALTIJD
punch-in (GATE/CRUSH/LOWCUT/DROP alleen drone/WASH/ROLL/PUMP/
DRIVE + nieuw RISER/SUB/STUTTER, geen audiobuffer),
uitzondering alleen REC/live (spoor kiezen/wissen). Knop 1
ALTIJD masterfilter (127 open), ook in menu's; laagspelen
zonder menu: SELECT kiest kolom, knop 2 = cutoff, knop 3 =
reso, knop 4 = level; in menu knop 2-4 = waarden 1-3,
PRESETS-knop = waarde 4. Wit 1-8 = mute laag, wit 9/10 = route
vorige/volgende, wit 11/12 = INTRO/OUTRO, wit 13-16 =
GROOVE/HEAVY/BREAK/PEAK; SEQ+wit en SAVE+wit blijven. HOME =
altijd speelscherm (menu dicht, REC uit). PLAY tik = start in
GROOVE/stop, PLAY vasthouden 0,6 s of ARP = auto-DJ langs route
elke 8 maten, handmatige presetkeuze stopt auto. Schermkop =
presetnaam (+AUTO), voetregel wit/K1, lichten volgen wit-layout.
Bewust niet: song-opname (UX-prioriteit, niet geprobeerd),
echo/looper/tape-stop/reverse (audiobuffer-overflow in 2.0),
12 tracks (engine 8), wit 1-8 speelt geen spoor meer buiten
live-opname (MIDI-noten wel). Host: dm.txt ok incl. nieuwe UX
expects (punch zonder modus, K1, K2-cutoff, mute, HEAVY/route,
HOME, auto-DJ wissel na 8 maten, acid 21/48/9); upstream
Patterns 2 ok/21 fail (2.0: 4/19; extra basic/src verwachten
oude bediening: wit speelt spoor, K1 = menuwaarde).
Host-render groove -12,4 dBFS rms -25,7, PEAK4 -12,8/-25,0,
geen clipping. Marker DM-AMPER-P 2.1, rsv 0xE6 forceert
preset-update 1-16 + startpreset GROOVE (backup), identiteit
FM-1_932020100, image 501508 B, .fwsc 616816 B SHA-256
02ad0b0f63e625e5e180624f694094507432119136842faf6448bb26cd42809a.
ZIPs release/dark-matter-techno-patterns-amper-2.1.zip en
gecombineerd release/dark-matter-dj-testpaar-beats-2.1-patterns-2.1.zip.

## Dark Matter Patterns 2.2 (IDEA-testbuild, 2026-12-31)
Alles van DJ UX 2.1 exact (bediening, presets/steps/levels/route,
samples byte-identiek aan hard Patterns 1.2, cmp geverifieerd)
plus IDEA: EDIT vasthouden + wit 3 = nieuwe partij voor
SELECT-spoor, tijdens spelen, elke druk nieuwe variant (scherm
IDEA <spoor> VARIANT n); EDIT+wit 1 = UNDO vorige partij;
EDIT+wit 4 = IDEA ALL alle sporen. Tools-banner onderaan +
wit 1/3/4 lichten op zolang EDIT vastgehouden wordt. HOME
herstelt originele presetpartijen, presetwissel laadt origineel
uit bank; IDEA alleen live RAM (seq/lk/cd), flash alleen via
expliciet SAVE. Generator eigen implementatie (geen
derden-code/geluid/tekst): materiaal = bestaande presetpartijen
zelfde spoor (muteren/lenen zelfde deel), euclidisch,
antwoord-skelet stap 7/10/14; dichtheid naar deel
intro/groove/break/peak; alleen toegestane stappen per rol,
geen kick ooit, drone/texture/steelpad blijven bed (stap 1,
hooguit stap 9), acid-motief zonder vier-op-de-vloer.
Tune-locks alleen F-mineur 64/72/82/90 (Eb-pickup stap 15),
filter-lock 60-104, retrig perc/squelch; nooit locks op
CC79/80/81/95, dus acid HOLD 21/DECAY 48/DRIVE 9 en level
exact bestaand, niet dominant. In REC/live geen IDEA.
Host: dm.txt volledig ok incl. IDEA-expects (acid 28013->26989,
cc0 79/80/81/95 = 21/48/9/96 na IDEA en IDEA ALL, undo exact
terug, drone seq5 blijft 1, HOME origineel, presetwissel
origineel); upstream 2 ok/21 fail = identiek aan 2.1. Renders
groove -12,4 dBFS rms -25,6, PEAK4 -12,4/-24,9, IDEA
ALL-variant groove -12,1/-26,2, geen clipping. Marker
DM-AMPER-P 2.2, rsv 0xE8 forceert preset-update 1-16 +
startpreset GROOVE, identiteit FM-1_932020200, .fwsc 616816 B
SHA-256 2dc8f4330f3e357c3acfe8de04512afa15521e249bd5fd208996ad79c0d1b591.
ZIPs release/dark-matter-techno-patterns-amper-2.2.zip en
gecombineerd release/dark-matter-dj-testpaar-beats-2.2-patterns-2.2.zip.
2.2 staat ernaast. Hardwaretest nodig.

## Dark Matter Patterns 2.3 (DJ IDEA-testbuild, 2027-01-02)
De maker testte Beats 2.2 + Patterns 2.2 op hardware: IDEA werkt
goed, maar geluid "nog niet industrieel genoeg"; hij koos meteen
geluid aanpakken. Alles van 2.2 exact (bediening, IDEA,
presets/steps/levels/route, 135 BPM F mineur, geen kick,
ratelpercussie, acid HOLD 21/DECAY 48/DRIVE 9 niet dominant,
MIDI clock-in, bank-fix) behalve samples + splash-fix. Diff
app.c vs 2.2 = alleen splash/rsv. Samples via
tools/gen_dm_patterns23.py (eigen synthese + samples van de maker
als gestemde lagen, geen materiaal van derden, geen rauwe foley): meer
staal/ketting/pijp in FMSTAB en STEELPAD (bandpass op
F-harmonischen), meer fold/ring/drive, squelch met meer
vonken/glitch, METALHIT/GLTCHMTL/RATTLE harder gecrusht,
TEXTURE met meer stoom/grinder, drone/hall/ghost rauwer, tom
met meer klik/staal, bassline meer drive; acid maar fractie
rauwer, piek gelijk. Halverwege gekalibreerd: sample-pieken
gelijk/iets lager dan 2.2 (screech/harsh 0,54->0,52), RMS per
spoor binnen +/-0,9 dB van 2.2 (balans blijft). Splash-fix:
2.2 toonde fout "DM-AMPER-P 2.1"; 2.3 toont exact
"DM-AMPER-P 2.3" (ook APP_VERSION 2.3, was 2.0). Host: dm.txt
volledig ok incl. IDEA/UNDO/HOME/presetwissel, geen kick,
cc0 79/80/81/95 = 21/48/9/96 na IDEA en IDEA ALL, drone seq5
blijft 1; upstream 2 ok/21 fail = identiek aan 2.2.
Host-render dm.wav piek -12,7 dBFS rms -26,3, geen clipping;
hostbewijs, geen hardwarebewijs. Marker DM-AMPER-P 2.3, rsv
0xEA forceert preset-update 1-16 + startpreset GROOVE,
identiteit FM-1_932020300, image 504572 B, .fwsc 616816 B
SHA-256 223a752c1b3eb3d3908e00fa39f16b03f072fa7813dd2be54ecba510c9ef1f91.
ZIP release/dark-matter-dj-testpaar-beats-2.3-patterns-2.3.zip.

## Dark Matter Patterns 2.4 (testbuild, 2027-01-02)
De maker testte Patterns 2.3 op hardware: "de FMstab vind ik
niet zo'n mooi geluid", daarna "FMSTAB te schel/metalig".
Alleen Patterns; Beats blijft 2.3. Alles van
2.3 exact (bediening, IDEA, presets/steps/route/levels,
135 BPM F mineur, geen kick, acid HOLD 21/DECAY 48/DRIVE 9
niet dominant, MIDI clock-in, bank-fix, alle andere samples
byte-identiek) behalve FMSTAB + splash/rsv. Diff app.c vs
2.3 = alleen splash/rsv. FMSTAB via
tools/gen_dm_patterns24.py: donkere ronde korte techno-stab
in F mineur (F2/Ab2/C3/F3 saw+square licht detuned, LP-sweep
2500->700 Hz, lichte saturatie, sub F1/F2, lage press-body
<300 Hz uit het samplepack van de maker); geen inharmonische
staalpartialen, geen ring/fold, geen ketting/pijp-hoog.
Balans: piek 0,44 = gelijk aan 2.3, RMS 0,153 vs 0,144
(+0,5 dB, voller midden), spectrale centroide 261->190 Hz
(duidelijk donkerder), geen dominantie. Host: dm.txt volledig
ok incl. IDEA/UNDO/HOME/presetwissel, geen kick, acid
21/48/9/96 na IDEA en IDEA ALL; upstream 2 ok/21 fail =
identiek aan 2.3. Host-render dm.wav piek -13,4 dBFS
rms -26,3, geen clipping; hostbewijs, geen hardwarebewijs.
Marker DM-AMPER-P 2.4 (APP_VERSION 2.4), rsv 0xEB forceert
preset-update 1-16 + startpreset GROOVE, identiteit
FM-1_932020400, image 504572 B, .fwsc 616816 B SHA-256
00a5291e7104bcea413a9b94f20ff796851e8bb9e757350febd9b5ac639d5d2d.
ZIP release/dark-matter-techno-patterns-amper-2.4.zip
(544189 B, SHA-256
df1aa58426f688abf3b91bb5b3fad731fd7a8b1acf071c6124d1440c47137dff).
Let op bij installatie: geen TOOLS->NEW in AmperBeats-basis (SAVE slaat
patroon op); oude autosave kan 144 BPM tonen, dan HOME +
wit 13 GROOVE en tempo met ALGORITHM-knop op 135 zetten.

Patterns 2.4 is als helft van het paar Beats 2.3 + Patterns 2.4 op hardware goedgekeurd door de maker en gepubliceerd als GitHub-release v2.4. Identiteit FM-1_932020400.
