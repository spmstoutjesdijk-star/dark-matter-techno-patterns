> \*\*Part of a pair:\*\* Dark Matter Techno Patterns is made to be played together with \[Dark Matter Techno Beats](https://thefirmwarehub.com/firmware/darkmattertechnobeats/) on a second FM-1 — Beats carries the rhythm, Patterns carries the industrial techno sounds. Source: \[dark-matter-techno-beats](https://github.com/spmstoutjesdijk-star/dark-matter-techno-beats).

\*\*Video:\*\* \[Dark Matter in 60 seconds](docs/dark-matter-60s.mp4) — Beats + Patterns together on two FM-1s.

**Full instruction & demo (4:17):** [Watch on YouTube](https://youtu.be/OmzfNUAt-Ng)

# Dark Matter Techno Patterns

<img src="docs/card.png" width="180" alt="Dark Matter Techno Patterns">

Dear FM-1 friends,

I'm a huge fan of Ah Dek's live techno sets with his Dirtywave M8s
([video](https://youtu.be/Vpwlq2RbdC4)). I was hoping to achieve something
similar with the FM-1s. I've tried several firmwares and got pretty far,
though not quite there yet. So I decided to have two firmwares made (with
AI — real coders/programmers, sorry, but if it works, it works): **Dark Matter Techno Beats** and **Dark Matter Techno Patterns**.

With Dark Matter Techno Beats, I use the first FM-1 for those classic
rumbling techno beats. With Dark Matter Techno Patterns, I use the second
FM-1 for the techno "melodies" — though honestly, that's often more of a
collection of industrial metallic techno sounds.

For anyone looking for something similar, I'm sharing the firmwares.
Curious to see what creations everyone comes up with!

Rumble on, dudes!!

\---

**Maker: Dark Matter** · Version 1.1 (`DM-AMPER-P 1.1`) · Firmware identity `FM-1\_93200`

Industrial techno sounds and metal for the M-VAVE FM-1, built as one half
of a two-FM-1 liveset: this unit plays the techno sounds, while
[Dark Matter Techno Beats](https://github.com/spmstoutjesdijk-star/dark-matter-techno-beats)
carries the beats and rhythm on the second unit. There is deliberately
**no kick** here.

Version 1.1 keeps the layer-playing design of 1.0 and darkens the sound
world: hollower acid, deeper FM steel stabs, a darker STEELPAD, drier and
lower rattling percussion, a deeper drone/texture bed and a rounder rolling
bassline.

Fork of [AmperBeats](https://github.com/Zedehzedeh/AmperBeats) 1.0.1 by
Ambrosius Amper (MPL-2.0), on fm1-base / felucca-bsp. See `CREDITS.md`,
`LICENSE` and `DARK-MATTER.md`.

## Sound and presets

* 135 BPM, F minor, starts on GROOVE. One recurring acid motif
(F F Ab Eb | F F C Ab) with call-and-response layers, so the presets
connect into one set.
* Tracks: ACID303, FMSTAB, STEELPAD, SQUELCH, METALHIT (rattling
percussion, toms and metal, no kick), DARKDRN, TEXTURE, BASSLN
(a deep rolling bassline, deliberately different from the 303 acid).
* The acid bass starts in every preset with envelope **HOLD 21,
DECAY 48, DRIVE 9** and sits back in the mix.
* 16 presets, switch with **SEQ + white key 1-16** (name shows on screen):
1 INTRO, 2 GROOVE, 3 PEAK, 4 BREAK, 5 GROOVE 2, 6 PEAK 2, 7 BREAK 2,
8 OUTRO, 9 INTRO 2, 10 GROOVE 3, 11 GROOVE 4, 12 PEAK 3, 13 PEAK 4,
14 FILL, 15 REBUILD, 16 TRANSIT.

### Playing the layers

The 8 tracks are columns that start partly closed, each with a slow
filter LFO, so you open the layers live while Beats carries the groove:

* **Black key 1-8** selects a track, then **EDIT → FILTER**, **knob 1**
is that layer's cutoff.
* **White keys 9-16** mute/unmute layers 1-8.
* **SEQ + white key 1-16** switches preset on the bar.
* There is no DJ master filter; transitions are preset change + mutes +
cutoff per layer.
* EDIT/ENV/SEL/LFO/FX/GLO/ARP menus as in AmperBeats, ALGORITHM = tempo.

### Connected set route

Play the presets in this order, a few bars each, switching on the bar;
each preset ends with an Eb pickup in acid and bassline plus a percussion
bridge that the next preset resolves:

**1 → 9 → 2 → 10 → 5 → 11 → 3 → 12 → 14 → 4 → 7 → 15 → 16 → 6 → 13 → 8**

## MIDI clock

Follows external MIDI clock/start/stop over USB and TRS automatically
(so a DAW such as Renoise can be master for both units). Pressing PLAY
locally makes this unit master again with clock-out over USB; after one
second without clock it also returns to master at the last tempo.

## Install

Install the `.fwsc` from the GitHub release with M-Flasher or the
[Firmware Hub](https://thefirmwarehub.com). Make a full flash backup first
and install at low volume, one unit at a time. The startup screen should
show `DM-AMPER-P 1.1`.

> \*\*Warning:\*\* the first Dark Matter boot overwrites pattern slots 1-16
> with the presets above. Back up your own patterns first.

A sample bank left in flash by AmperBeats is ignored: the built-in
Dark Matter sounds always play (bank upload/erase is disabled, the old
bank is left untouched in flash).

## Sounds

Own synthesis by the maker (Dark Matter), tuned to F minor, plus heavily
processed layers from the maker's own industrial samples, published with
the maker's permission. Samples, presets and logo are built into the
`.fwsc` itself — nothing else to load.

## Building

Full source is in this repository (`app/`, `base/`, `tools/`, `tests/`).
See the upstream AmperBeats documentation for the toolchain; `build.sh`
builds the firmware package. The `tools/gen\_dm\_patterns\*.py` scripts
generate the built-in sounds; `tools/gen\_dm\_patterns11.py` builds the
1.1 sound set.

## Licence

MPL-2.0, see `LICENSE`. Built on fm1-base by Charles Vestal and
contributors and felucca-bsp, from Felucca by Leo Kuroshita
(Hügelton Instruments); see `CREDITS.md` and `base/CREDITS.md`.

