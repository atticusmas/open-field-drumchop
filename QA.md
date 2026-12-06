# What was tested, and how

## Version 16

`drumchop.pack`, sha256 `b7a97e1c4bb60ac80f2ed062739823ca1a55dd16bcf2c31dfe976d08640c5510`: the build that runs on the author's unit, byte for byte (it carries no dev log lines to take out).

- **On a unit:** it runs on the author's OP-1 Field and works there.
- **On a computer:** `tests/run_tests.sh`: `host_test` 17,984,650 checks, `page_test` 16,995 checks, 0 failed, under the sanitizers. The new checks (LAZY's lowest key, the points, the trim, every hold, DARK MODE) fail on version 15's code and pass on 16's.
- **In the emulator** (the author's set of packs, the unit's timing): every new gesture in light and dark, each hold's log line, sound checked; the CHOP view's eight knob gestures (plain and shift, light and dark); a 5-minute run of seeded random gestures (38 holds, no error from drumchop, no stall); two starts against version 15, the same pixel for pixel with DARK MODE off. A redrawn frame costs about 4-5 ms more in dark than in light; a held frame costs nothing more.

The rest of this page is about version 9 and earlier.

drumchop 9 (`drumchop.pack`, sha256 `93082c9a2cbf1f4d389beba9173d7e8e577c20397ab42ecaa20f9adcb1799073`). The emulator is the author's [op1emu](https://github.com/atticusmas/op1emu), which runs the unit's own firmware (OS 1.7.3); the unit's files are the author's own and are not here.

## On a computer

- `tests/run_tests.sh`: `host_test` 2,015,875 checks, `page_test` 17,042 checks, 0 failed, under the address and undefined-behaviour sanitizers. Version 9 adds checks that hold its rewritten loops to version 8's bit for bit: the analysis step (stereo and mono, any step's ends), the last sound, the zero crossings, the onsets refined and every column of the KEY view's panels, over random samples. A loop broken on purpose fails 678 of them.
- The analysis built by the unit's compiler and run in a Blackfin simulator gives the same sums as on a Mac, and as version 8 (analysis `0x7976b750`, chop `0xc33b3392`). Its cost for 32,768 stereo frames: 0.49 M cycles, against 0.88 M in version 8.

## In the emulator

All runs with the author's set of packs (about 30, the base and regguard among them).

- **Version 8 against version 9, the same inputs** (13 gesture scripts: kits picked in TE's list, the CHOP view's ways and maps, drops, copy and paste, other drum sounds, KITS PICKED; and a script that chops a kit three ways and plays every key): every analysis and keep line the same, every screenshot the same byte for byte, and the drum sounds the runs saved (`drum_slots.json` and each sample) the same byte for byte. The sound is the same note for note; a note may start one or more 64-frame blocks earlier or later, because the emulator's clock follows the work done and version 9 does less.
- **Wrong-path loads** (op1emu `--spec-count`: a model of the loads the core starts on paths it then abandons), 10 minutes of drumchop's gestures on the unit's timing: version 8 made 33,352,074 such loads in its own code (33,202,903 at one place, its analysis), version 9 makes 8,292; none in either reached a device's page.
- **Soak:** three 11-minute parts on the unit's timing (33 min), each booting the disk the one before left, in the author's set of 34 files with regguard; seeded random gestures (seeds 9301-9303): TE's drum list scrolled and closed, also while a key is held and the tape plays; keys held over the CHOP view's turns and clicks; drops and pastes while the tape plays; an empty drum sound and a full 20 s one; TE's own drop; REC with keys; restarts between parts. All three ran to the end (RUN-OK). 140 analyses, each of the kit TE had loaded (held by a sum to the kit's file); 88 list closes, each onto drumchop's page; 111 keeps, every chopped key at gate; 0 exceptions, asserts, refusals or guard hits. Late audio blocks: 3, 0, 0 (1.5 ms, at TE's tape saves; drumchop 8 on the same seed: 2). The automatic sound check flags polarity flips and block-edge steps on this drum material for drumchop 8 and 9 alike, at the same moments; that check was made for synth tails and is not calibrated for drums. One of drumchop's frame calls took 155 ms once (part 2, 1 s after a keep, while the unit saved that drum sound). A replay of the same build repeats it. A build of the same code with timers in it does not, and neither does version 8. Its usual frame calls stay under 25 ms. Other packs show single long calls in the same runs (organ 168 ms). It is noted, not explained.
- **Without regguard:** a replay of a moment found in an earlier soak (a drum sound kept, then the finger sequencer used for the first time) stops the unit in TE's own background saver, with drumchop 6, 8 and 9 alike, on stock base 49 and stock base 51 (0.33). With regguard the same replay runs clean.

## On a unit

drumchop 8 ran on the author's unit from 2026-12-01 (base 50 with one fix, about 30 packs, regguard beside it): every pack loaded, no fault in the log, the page drew and analysed kits. Version 15, this repository's file, runs on the author's unit and plays and sounds right there; it is the build that ran there with three dev log lines taken out.
