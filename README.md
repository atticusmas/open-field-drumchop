# drumchop

[![Ko-fi: tips welcome](https://img.shields.io/badge/Ko--fi-tips%20welcome-FF5E5B?logo=ko-fi&logoColor=white)](https://ko-fi.com/antinomicus)

The OP-1 Field's drum sampler, souped up. Load any kit and T1 is the drum sampler's own page, working as it always does, with a chop of the kit's sample onto the 24 keys one click away, and a lifted tape cut dropped straight in and chopped.

drumchop is a pack for [open-field](https://github.com/LaP0573/open-field), on an OP-1 Field running **OS 1.7.3** (the original release, `1.7.3+0`).

| | |
| --- | --- |
| ![the KEY view: TE's drum sampler page, key F2 between its in and out rulers, TE's level bars left of the strip](shots/drumchop-key-view.png) | ![the CHOP view after a tape cut was dropped: TRANSIENT, SENS 50, ORDER, a seam at every key's start](shots/drumchop-chop-transient.png) |
| ![the CHOP view, EVEN in 5 parts, the struck key's slice light between its rulers](shots/drumchop-chop-even.png) | ![drumchop's page on the author's unit](shots/drumchop-on-a-unit.png) |

| ![the CHOP view with shift held: POINT 3 picked (red), the region trimmed to 1.68 s .. 18.31 s, grey outside it](shots/drumchop16-chop-points.png) | ![a knob held half a second: PLAY MODE TO ALL KEYS](shots/drumchop16-hold.png) |
| ![the option DARK MODE: the KEY view](shots/drumchop16-dark-key.png) | ![the option DARK MODE: the CHOP view, EVEN in 8 parts](shots/drumchop16-dark-chop.png) |

The first three pictures are the unit's screen with drumchop 9 on it, taken in an emulator that runs the unit's own firmware (OS 1.7.3). The fourth is the author's unit, with drumchop 8. The last four are drumchop 16 in the same emulator: moving the cuts and trimming in the CHOP view, a knob held, and the option DARK MODE. Since version 15 the KEY view is drawn as TE's own drum sampler page draws it (see "New since version 9").

## What it does

- **The page is TE's.** drumchop is a drum engine that stands in for the drum sampler. Its page is the drum sampler's own picture (`drum2.svg`), put together on the unit from the unit's own file each time it is made. One mark tells it from the stock page: TE's level bars (a glyph of the unit's own font, in TE's grey) just left of the strip.
- **Nothing changes when a kit opens.** The sample, the keys' points and their play modes stay as the kit has them, until you chop, drop, paste or snap.
- **The CHOP view** (the orange click) chops the sample onto the 24 keys by its hits (TRANSIENT), in equal parts (EVEN), on the tape's tempo (BEAT) or by your taps (LAZY), with a map (ORDER, SORT dark to bright, SHUFFLE) and a play mode for all keys.
- **A tape cut, dropped in.** Lift a cut on the tape, press drop on this page: the cut becomes the drum sound's sample and is chopped at once.
- **Move the cuts, trim the sample.** In the CHOP view, with shift: pick a cut and move it onto a zero crossing, and set the region every way chops inside.
- **One key's value onto every key.** Hold a knob half a second: what it sets (pitch, direction, pan, attack, play mode, gain) goes onto all 24 keys.
- **Copy and paste a key.** Hold a key and press lift; hold another and press drop.
- **DARK MODE**, an option: the panels near black.

## How to start

1. Install drumchop and [regguard](https://github.com/atticusmas/open-field-regguard) (see Install).
2. In the drum mode, on any drum sound that plays the drum sampler (any kit; not `dbox`), press T1: this page. Pick a kit in the drum list (shift + T1) as always and close it: the kit opens here.

**The option KITS** (shift + COM, T1, then PACKS and DRUMCHOP): **ALL** (the first) puts every drum sound that plays the drum sampler on this page. **PICKED**: a sound is on this page only where you pick `drum chop` in the drum list (it sorts right after `drum`).

**What it notes in the sound.** The base keeps the name `drum chop` with each such sound, in its own store and in a kit you save (the member `op1f_engine`). The unit's own members are untouched: without the pack, the same kit loads as a plain drum sampler kit. `dbox` sounds stay TE's own.

## The page

The key you struck last, zoomed between its in (ochre) and out (grey) rulers, the left channel above the right; the whole sample in the strip at the top with the key's place boxed; the play mode's icon on the right.

The knobs do what they do on the drum sampler's page, because they go on to it:

| | Blue | Ochre | Grey | Orange |
| --- | --- | --- | --- | --- |
| Turn | pitch | in point | out point | play mode |
| Shift + turn | direction | pan | attack | gain |
| Click | fine pitch shown | zoom on the in point | zoom on the out point | **the CHOP view** |
| Shift + click | | stereo L+R or stacking A+B | | **snap**: the key's in and out onto the nearest zero crossings |
| **Hold 0.5 s** (no turn) | **pitch to every key** | **every key snapped** | **every key snapped** | **play mode to every key** |
| **Shift + hold 0.5 s** (no turn) | **direction to every key** | **pan (L/R or A/B) to every key** | **attack and fade mode to every key** | **gain to every key** |

Strike a key to pick it, as always. Everything but the orange knob's clicks and the holds is the drum sampler's own.

**Held: one key's value onto every key.** Hold a knob still for half a second: what that knob turns (with shift, as when you pressed it) is set on all 24 keys from the key shown, and the header says so (`PLAY MODE TO ALL KEYS`). The click the knob makes when you let go is taken, so nothing else follows. A turn of any knob, or a drum key struck, while you hold it, and the hold does nothing (the blue knob's pitch hold stays as before: only its own turn stops it). The direction keeps each key's fade mode; the attack takes the fade mode too. None of the holds has an undo.

**Changed in version 16:** snapping every key moved from shift + orange held (version 15) to the ochre or grey knob held, the knobs of the in and out. Shift + orange held now sets the gain on every key.

**The option DARK MODE** (shift + COM, T1, PACKS, DRUMCHOP; off at first): the panels near black, the wave off-white inside the key (or the light part of the CHOP view) and grey outside it, in both views; the header, the strip, the rulers and every mark as they are. Off, the page is the light one pixel for pixel.

## The CHOP view

Click the orange knob. The panels show the whole sample with a black seam at every key's start. Nothing is changed by coming in: the first turn of a knob (or a click of ochre) chops the sample with the settings in the header and writes the result onto the 24 keys at once, and so does every turn after it. Strike keys to hear it.

| Knob | Turn | Click |
| --- | --- | --- |
| Blue | the way: TRANSIENT, EVEN, BEAT, LAZY | |
| Ochre | TRANSIENT: sens 0..99. EVEN: 1..24 parts. BEAT: 1/32, 1/16, 1/8, 1/4, 1/2, 1 bar, 2 bars at the tape's tempo. LAZY: back one tap | chop now with the settings shown; LAZY: clear the taps |
| Grey | the map: ORDER (slice 1 on the lowest key), SORT (dark to bright, low keys to high), SHUFFLE (a new deal at every turn) | SHUFFLE: deal again |
| Orange | the play mode for every key: gate at first (the key sounds while it is held), then one shot, group, loop, or KEEP each key's own | **leave the CHOP view, keeping the chop** |

- The DRUM key also leaves the CHOP view, keeping the chop (as the orange click). In the KEY view DRUM goes on to the unit as always.
- Shift and the orange click: **undo** (every key's points and play mode as they were when you came into the CHOP view) and leave.
- **TRANSIENT** cuts just before each hit at least as strong as sens asks, the strongest first, at most 24, none closer than 60 ms, on a zero crossing. **EVEN** cuts equal parts. **BEAT** cuts every note at the tape's tempo from the start, so a loop lifted off the tape chops in time.
- **With shift held** the header shows the region and the point picked, and the knobs work on them: **shift + ochre** the region's start, **shift + grey** its end (the trim: every way chops inside it; the grey and the rulers show it; the sample itself is never changed, only the keys' points lie inside it); **shift + blue** picks a point (a cut between two slices; a key struck picks its slice's start), shown red; **shift + orange** moves it a column a step, onto the nearest zero crossing, kept between its neighbours. The keys follow at once, each keeping its slice. A turn without shift chops again and forgets the points moved. The region stays with the sample until another is loaded; it is not kept over a restart.
- **LAZY**: the lowest key (F) plays the whole sample (the region): turning to LAZY, or coming into the CHOP view with LAZY chosen, makes it so at once, and the other keys keep their points until the first tap. Leaving the view, the lowest key becomes the head of the chop, from the start to the first cut (where the second key starts); left with no tap, it is put back as it was. Play it and tap other keys while it plays: each tap is a cut, moved back onto the hit it meant (60 ms before the tap to 10 ms after; fingers are late), or onto a zero crossing when there is none. The slices go onto the keys from the second key up. A tap while the lowest key is silent plays its key as usual.
- With fewer slices than keys, the slices repeat up the keyboard.
- The CHOP view writes only the keys' start and end, and the play mode when you set one. Pitch, direction, pan, attack and gain stay as each key had them.
- A play mode you set by hand on a key (TE's orange knob on the page, or a paste) stays at the next chop.

## A tape cut, dropped in

1. On the tape, lift a cut with the lift key (one track or several).
2. On this page (the drum mode, T1), press drop.

The unit puts the cut into the drum sound's sample, as the drum sampler's own drop does, and the page goes to the CHOP view with the cut chopped by its settings (TRANSIENT at sens 50 the first time). Turn the knobs to chop it otherwise; click orange to keep it. Shift and drop is left to the unit.

- **A cut longer than 20 s** comes in as its first 20 s (12 s on a mono sound), and the header says `first 20 s` (`first 12 s`) for a moment. That is the unit's own render: it stops at the sound's memory.
- **Nothing of the sample before stays.** The unit's own drop writes the cut over the start of the sound's 20 s of memory and leaves the rest, and TE's knobs can move a key's in and out anywhere in those 20 s, so a key moved past a shorter cut's end would play the old sample's tail. drumchop clears the memory past the cut to silence (within a quarter of a second), keeps the sound only after that, brings every key inside the cut, and brings back any key TE's knobs move past the cut's end.
- **Drop on this page (T1).** The drop key on the drum mode's other pages (T2..T4), and shift and drop, are TE's own drop: the cut goes in as stock puts it.
- **When the drop could not be made**, the header says why: `nothing lifted`, `busy, again`, `not now, again` (`disk mode` while it is open), `cut too long`, `not drum chop` (the sound does not ride it), `drop failed`, `drop refused`.

## Copy and paste a key

Hold a key and press lift: that key's settings are copied (its points, pitch, play mode, direction, pan, attack, gain). Hold another key and press drop: they are pasted onto it (its points kept inside the sample). With no key held, lift and drop are the tape's lift and drop as above. A key counts as held only while it is down now.

## Keeping it

The unit keeps a kit's points with the sound. When the page has written points (a chop, an undo, a paste, a snap), then at your next press of a key under the screen, a knob's click or a mode key, drumchop copies the 24 keys into the sound's record (the unit's own copy, the one its drum page makes after every edit of a key) and asks the unit to keep the drum sound. After a drop the keep waits until the memory past the cut is silent. Leave the CHOP view with the orange click before you switch off.

## New in version 16

From a user's feedback:

- **LAZY kept the lowest key whole.** After a LAZY chop, back in the KEY view, the lowest key played the whole sample instead of stopping where the second key starts. Now it is the head of the chop, from the region's start to the first cut; with no tap, the key is put back. EVEN, TRANSIENT and BEAT had no such fault.
- **Move the cuts** in the CHOP view (shift + blue picks, shift + orange moves) and **trim before chopping** (shift + ochre, shift + grey). Nothing is cut out of the sample.
- **One key's value onto every key**: every knob held, with and without shift (the table above). Snapping every key moved to the ochre or grey knob held.
- **DARK MODE**, an option.

## New since version 9

- **The KEY view is TE's page.** The wave, the strip, a mono sound's single panel, the rulers, the pan needle, the shift header (ATTACK, RELEASE or ATT+REL with its number), the attack's ramp and the ease into a zoom are drawn as TE's own drum sampler page draws them. The wave follows the key's gain.
- **Another drum sound's wave shows at once**, and the page's first frame after a start is the finished page.
- **Pitch to all keys** (the blue knob held 0.5 s) and **snap all keys** (version 15: shift + the orange knob held 0.5 s; version 16: the ochre or grey knob held). Neither has an undo.
- **DRUM closes the CHOP view**, keeping the chop.
- A kit picked again in the list after a chop forgets the play modes the chop set.

## Risks

- drumchop writes the drum sound's key points, play modes and pitch into the sound, and asks the unit to keep it. **Back up your kits before you start** (disk mode, copy the folder `drum`). The holds (a value onto every key, every key snapped) have no undo: pick the kit again in the list to get its saved points back, or keep a copy.
- A drop clears the drum sound's memory past the cut (above). That sound's old sample is gone from it.
- It is a pack for one firmware, OS 1.7.3+0. On any other the loader leaves it out.

## Install

You need open-field installed on the unit, on OS 1.7.3, with **base 50 or later** (open-field release 0.32 or later). drumchop rides the drum sampler through the base's drum engine; base 50 is the first that gives a sound its kit back as the drum list closes, which drumchop is built for.

**Install regguard with it.** It closes a window for a crash inside TE's own firmware: the unit's background saver walks its list of saveable objects while that list can be moved, and a long save (which drumchop's keeps of a drum sound make) at the moment the finger sequencer is first used stops the unit. In an emulator running the unit's own firmware, a replay of that moment stopped the unit with drumchop 9 and no regguard, on stock base 49 and on stock base 51 (0.33), and ran clean with regguard. regguard makes the list grow once at the start, while nothing walks it. It is its own pack because the crash is TE's, not drumchop's: any pack set can reach it.

- **The install page** (once drumchop is listed): open [the install page](https://lap0573.github.io/open-field/), tick **regguard** and **drumchop**, and apply.
- **By hand:** download `regguard.pack` from [open-field-regguard](https://github.com/atticusmas/open-field-regguard) and `drumchop.pack` from here, put the unit in disk mode, copy both files into the folder `packs`, leave disk mode and restart.

drumchop writes a few lines to the unit's log: one when a sample is analysed (`drumchop: drum N analysed: ...`, with a sum of its frames), one for each drop and each keep.

If a pack ever acts up, hold the help key while you switch on: the unit starts without any packs, that one time.

## Going back

Untick drumchop on the install page, or delete `packs/drumchop.pack` in disk mode. Kits keep the points drumchop wrote; they load as plain drum sampler kits.

## Beside other packs

- **veffchop** (galfaroth's drum engine): only one pack holds the drum engine, the first by file name. `drumchop.pack` sorts before `veffchop.pack`, so with both on the unit drumchop holds it and veffchop's engine is left aside (its log line says so). Have one of the two.
- Every other pack: drumchop changes no place of the firmware. The page holds its picture between changes and repaints only what changed.

## What was tested

- **On a unit:** drumchop 16 runs on the author's OP-1 Field and works there. This repository's file is that build, byte for byte.
- **In an emulator** of the unit ([op1emu](https://github.com/atticusmas/op1emu), running the unit's own firmware): every new gesture in light and dark (each hold, the points, the trim, LAZY's lowest key), the knobs of the CHOP view with and without shift, a 5-minute run of seeded random gestures on the unit's timing, and two starts against version 15 (with DARK MODE off the page is version 15's pixel for pixel); earlier versions went through soaks and every gesture of the CHOP view (`QA.md`).
- **On a computer:** `tests/run_tests.sh`: 17,984,650 host checks and 16,995 page checks, 0 failed, under the sanitizers.

## Known limits

- One frame of TE's own page shows as the drum list closes, before drumchop's page (two or three frames on the unit's timing).
- After a restart, a kit that TE's own list cannot find again (one picked from a folder since moved) is not known as the kit picked: pick it once, then T1.
- TE's own drop (T2..T4, or shift and drop) leaves the old sample's tail inside the sound's old length, as on a stock unit; drumchop does not clear what TE's drop left.

## Size

About 81 KB on the disk (`drumchop.pack`, 80,926 bytes, SHA-256 `b7a97e1c4bb60ac80f2ed062739823ca1a55dd16bcf2c31dfe976d08640c5510`). 77,788 bytes of pack room (body 56,708 + lists 21,080). 160 KiB of working memory, from the unit's spare memory.

## What it reads and writes of the firmware

OS 1.7.3+0 only. It writes the drum sound's key records (`0x84a03cc8 + slot x 0x300 + key x 0x20`: start, end and play mode; all eight words for a paste) when you ask, and a key's start and end when they lie past the sample's end, in an order in which no key's start is ever after its end. It writes zeros into the drum sound's own memory past the sample's end, up to its capacity (the memory the base hands as the sample's `data`). It reads the keyboard controller's map of keys held (`0x84985a7c`, `0x84985a80`) at a lift or drop, the clipboard's length in frames (`0x84bdd9e4`) at a drop, the sample's object through the slot's holder (`0x0802f0ac`), the drum voices (`0x119062d8`, for the lazy taps), the tape's tempo (`0x8490c8fc`), and the drum page's own key (`0x11902db0`) and knob clicked (`0x080188fc`), so the page shows what the unit's page would. Before a keep it calls the unit's own copy of a drum slot's 24 key records into the sound's record (`0x8d4f4774`, with `0x0802377c + slot x 0x34`), on the key thread, only while that function's first word is OS 1.7.3+0's. With KITS on ALL it reads a drum sound's engine type (`0x11904734 + 4 slot`: 9 the drum sampler, 10 dbox) and calls the drum's pick (`0x8d4eb160`) with the base's id for the engine, only while that function begins with the loader's jump to the base's entry and the base holds the drum engine for drumchop: the base starts the ride and makes no pick of the unit's. It changes no place of the firmware.

## For pack authors: wrong-path loads

drumchop 9's sample analysis reads the frames with no branch on the sample's layout and through two pointers that only step along the sample. The compiler had kept the stereo-or-mono test inside the per-frame loop, with a static guess toward mono: on a stereo sample every frame's branch was guessed wrong, and the core started the mono path's load through a register that still held a frame's count. Such a load is cancelled (the address is in no memory), but it is the shape that can stop a unit when the address happens to land in a device's page. If your pack has a loop over samples with a test of a flag inside it, look at the compiler's output. The same rewrite made the analysis about 44 % cheaper.

## Building

```bash
python -I build.py --open-field ../open-field
```

`BUILDING.md` has the rest: what the build needs, the picture instructions and the checks.

## Credit

The ideas come from galfaroth's **veffchop** ([galfaroth/open-field-veff](https://github.com/galfaroth/open-field-veff)): a drum engine that chops the drum sampler's sample onto the 24 keys, the LAZY taps, a tape cut dropped in, copy and paste of a key. veffchop has no licence, so none of its code is here: drumchop is written anew. The places in the firmware it reads (the key records, the sample object, the drum voices) were first found by galfaroth's `veffdrumprobe`, and were checked again for drumchop.

open-field, its base, its loader and its build tools are Faust's ([LaP0573/open-field](https://github.com/LaP0573/open-field), MIT). `build.py` is adapted from the build of Faust's [open-field-packs](https://github.com/LaP0573/open-field-packs) (MIT).

## License

MIT: see [LICENSE](LICENSE).

Not affiliated with Teenage Engineering. "OP-1" and "OP-1 Field" are Teenage Engineering's names, used here only to say which instrument drumchop runs on. No Teenage Engineering firmware, firmware bytes or unit files are in this repository or in `drumchop.pack`. The page is made on the unit from its own pictures by picture instructions (`drumchop/drumchop.svg.make`): the pack carries numbers and a few shapes of its own, never a picture or letter of TE's. The screenshots in `shots/` are pictures of the unit's screen with drumchop on it; no file of the unit is in them or beside them.
