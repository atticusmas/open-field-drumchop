// drumchop: the drum sampler, souped up, for OS 1.7.3 (1.7.3+0) and open-field's base 43 or later.
//
// A drum engine (base 43, docs/drum-engine.md): 'drum chop' stands in the drum's engine list; picked on a drum sound
// that plays the drum sampler, the sound plays the drum sampler as before and T1 shows this pack's page in place of
// the drum sampler's own. The page is the drum sampler's own picture (drum2.svg), put together on the unit from its
// own file (drumchop.svg.make), and it works as the drum sampler's page does:
//   KEY view (the stock page): the key last struck, zoomed between its in and out rulers, the whole sample above;
//     the four knobs and their clicks go on to the unit's own drum sampler, which edits the key as always (pitch,
//     in, out, play mode; with shift direction, pan, attack, gain); the page draws what the key's record says.
//   CHOP view (a click of the orange knob; again to leave, shift and the click to undo and leave): the whole sample
//     with every key's start as a seam; the knobs chop it onto the 24 keys and the keys play the result at once:
//     blue the way (TRANSIENT, EVEN, BEAT at the tape's tempo, LAZY taps), ochre its amount, grey the map (ORDER,
//     SORT dark to bright, SHUFFLE), orange the play mode for all keys (gate at first: version 5; or KEEP each key's).
//   The drop key drops a lifted tape cut into the drum sound's sample (the base's op1f_sample_drop, which has the unit
//   render the cut as TE's own drop would, when its turn comes), then chops it with the CHOP view's settings and shows the CHOP view.
//   A key held and the lift key copies that key's record; a key held and the drop key pastes it.
//
// Version 11 (the owner, 2026-12-02: "the same thing as TE's sampler everywhere but our additions"): the KEY view's
// wave, zooms, strip, rulers, corners, letters, mono panel, fine pitch and pan needle are drawn as TE's own page draws
// them (dc_core.h, "the drum sampler's key wave"; research/knowledge/os/drum-sampler.md).
//
// Version 6 (the owner, 2026-11-28: "the whole point of drumchop is to fully replace drum sampler anyway"): while the
// option KITS is ALL (the base's settings, PACKS, DRUMCHOP; ALL at first), every drum sound that plays the drum sampler
// rides drumchop, so T1 is this page for any kit the list, a preset, a restart or a drop puts there, with no pick of
// 'drum chop'. On a stock base (0.28) the pack asks for the ride itself, as the drum's engine list does when the owner
// picks 'drum chop' there: the base's entry of the drum's pick (0x8d4eb160, the place base 43 changes) is called with
// the engine's id (32) and the drum sound, and the base starts the ride and makes no pick of the firmware's (the sound
// stays as it is). Asked again every frame for each drum sound whose engine type is the drum sampler's, so a kit the
// list loads on such a sound always lands inside the base's grace and keeps the ride. Asked only while the base holds
// the drum engine for this card (op1f_page_stand_in answers 1 for the ask) and the drum's pick is the base's (its first
// halfword the loader's JUMP.a), never for dbox. With KITS on PICKED, version 5's way: the owner picks 'drum chop'.
// And loading a kit changes nothing of it: the memory past the sample's end is cleared only once drumchop is about to
// write (a chop, a drop, a paste, a snap), and a key is brought back inside the sample only after TE's ochre or grey
// knob turned (a load rewrites every key and is not taken for a knob's move).
//
// What the pack reads and writes of the firmware (OS 1.7.3+0 only; galfaroth's veffdrumprobe FINDINGS 5-6 and
// veffchop's lazy_tap.h, checked again running the unit's own firmware, research/knowledge/os/drum-sampler.md):
//   KEY_RECORDS  0x84a03cc8 + slot x 0x300 + key x 0x20: the drum sound's 24 key records (dc_core.h has the words). The
//              pack writes +4 start, +8 end and +0xc the play mode, only when the owner asks (a knob of the CHOP view,
//              a drop, a paste, an undo), in an order in which no key's start is ever after its end.
//   SLOT_SAMPLES    0x0802f0ac + 4 slot: the slot's holder; [holder] the sample object; [object + 0xd76c] its words
//              (frames x 2 + 8 stereo, frames + 8 mono)
//   VOICES     0x119062d8 + 0x38 v (v < 8): +0x18 the play position (20.11), +0x2c not 0 while it sounds;
//              0x11903560 + 4 v the key it plays
//   TEMPO      0x8490c8fc: the tape's tempo, a float (BPM)
//   0x11902db0 the key the drum page shows; 0x080188fc the drum controller's knob clicked (read in the firmware:
//              research/knowledge/os/drum-sampler.md); each used once it agrees with what the page saw
//   0x8d4f4774 called (on the key thread, with the slot's record 0x0802377c + slot x 0x34) after the page wrote keys:
//              the unit's own copy of the 24 key records into the sound's record, which its knob handler makes after
//              every edit; checked by its first word before each call
//   0x84985a7c, 0x84985a80 (version 4) the keyboard controller's map of keys held, read at a lift or drop on the page
//   0x84bdd9e4 (version 4) the clipboard's length in frames, read at a drop's ask ("first 20 s")
//   the sample's own memory past its end (version 4): written with zeros up to the sound's capacity, a part each frame,
//              after a drop (the unit's drop leaves the old sample there) and before anything is kept (version 6: only
//              once drumchop writes the keys, never at a load)
//   0x11904734 + 4 slot (version 6) a drum sound's engine type, a word a slot (9 the drum sampler, 10 dbox): the base's
//              drum unit reads the same word
//   0x8d4eb160 (version 6) called with (32, slot) from the frame: the drum's pick, whose entry the base changes (base
//              43, D1); for the engine's id on a drum sampler sound the base starts the ride and returns, the firmware's
//              pick is not made. Called only while its first halfword is the loader's JUMP.a to the base's entry
// It changes no place of the firmware.
//
// Threads: the input function (on the key thread for the knobs and the keys under the screen; the keybed's notes may
// arrive on the audio thread) only counts, notes and asks the base (drop, keep); everything else is the frame function's.

#include "build_r6e_card.h"
#include "dc_core.h"
#include "dc_face.h"

using namespace dc;

static const char LOG_FILE[] = "op1f/drumchop.cpp";
enum { VERSION = 16 };
#define DRUMCHOP_4 1                                     // version marks for the page's host checks, which also run on version 3's source
#define DRUMCHOP_5 1                                     // and on version 4's (archive/drumchop-4-source-2026-11-28)
#define DRUMCHOP_6 1                                     // and on version 5's (archive/drumchop-5-source-2026-11-28)
#define DRUMCHOP_10 1                                    // version 10: the KEY view's wave follows the key's gain
enum { ASK_ENGINE = 0, ASK_MEMORY = 1, ASK_OPTIONS = 2, SLOTS = 8 };
// Version 6: the ride asked for every drum sound on the drum sampler (above). The option KITS (the card's only option):
// 0 ALL, 1 PICKED. The drum's engine type word and the drum's pick, whose entry is the base's (base 43, D1): the id the
// base registers its drum engine as (entry 32 of `drum_types`, the base's log line says it at every start).
enum { OPT_KITS = 0, KITS_ALL = 0, KITS_PICKED = 1, ENGINE_ID = 32, TYPE_SAMPLER = 9 };
enum { OPT_DARK = 1 };                                   // version 16: DARK MODE, a switch, off at first
enum { SCREEN_DRUM_LIST = 45 };                          // the drum sound list (shift + T1 in the drum mode)
static const u32 DRUM_TYPE = 0x11904734u, DRUM_PICK = 0x8d4eb160u;
static const u32 JUMP_A = 0xdc00u;                       // the loader's absolute jump over a changed place: its first halfword
typedef void (*PickFn)(u32 id, u32 slot);
static const u32 KEY_RECORDS = 0x84a03cc8u, SLOT_SAMPLES = 0x0802f0acu, SLOT_NOW = 0x84a01528u;
static const u32 VOICE_BASE = 0x119062d8u, VOICE_KEY_IDX = 0x11903560u, TEMPO = 0x8490c8fcu;
// The drum page's own state, read so the KEY view shows what the unit's page would: the drum controller (a singleton,
// built by 0x8c0b73ec, its table 0x8400ea30) at +8 holds the knob last clicked (-1 none, 0 blue: the fine pitch, 1
// ochre: the in zoom, 2 grey: the out zoom; the same knob again gives -1, a key struck that is not the key before gives
// -1); the key the page shows is [0x11902db0] (0..23), the index the controller's key handler keeps.
static const u32 DRUM_CTL_KNOB = 0x080188fcu, KEY_SHOWN = 0x11902db0u;
// The drum slot's record (0x0802377c + slot x 0x34) and the unit's own copy of a slot's 24 key records into it
// (0x8d4f4774, its one argument the record): what the drum page's knob handler calls after every edit of a key, so that
// the unit's file of the drum sounds keeps the points. Without it the unit keeps the points it last copied (a mark of
// the sound saves its sample, not the records: seen in run dc2). Called only on the key thread, as the unit calls it,
// and only while its first word is the one OS 1.7.3+0 has there.
static const u32 DRUM_RECORDS = 0x0802377cu, SLOT_TO_FILE = 0x8d4f4774u, SLOT_TO_FILE_WORD = 0x0017e800u;
typedef void (*SlotToFileFn)(u32 record);
// The keyboard controller's map of the keys held now, bit n for the key numbered n (keys 0..31, then 32..63): the
// controller's object 0x8497d840 + 0x823c, stored by its handler at every report of the keyboard (the base's door reads
// it too). Seen running the unit's firmware with the controller's own handler: key 53 held reads 0x00200000 in the second word,
// key 39 0x80, shift 0x40 (research/knowledge/os/keys-input.md). Read at a lift or drop on the page, and trusted only
// once it has been seen holding a key whose down the page saw.
static const u32 KEY_MAP_LO = 0x84985a7cu, KEY_MAP_HI = 0x84985a80u;
// The clipboard's length in frames (the base's sample unit reads the same word): read at the drop's ask, so the page
// can say when the unit took only the cut's first 20 s (its render stops at the sound's capacity).
static const u32 CLIP_LENGTH = 0x84bdd9e4u;
enum { SLOT_REC_SIZE = 0x300, KEY_REC_SIZE = 0x20, WORDS_AT = 0xd76c, STEREO_AT = 0xd770, SAMPLE_OBJ_SIZE = 0xd774,
       VOICES = 8, VOICE_SIZE = 0x38, VOICE_POS = 0x18, VOICE_STATE = 0x2c };
static const u32 RAM_LO = 0x80000000u, RAM_HI = 0x90000000u, SD_LO = 0x08000000u, SD_HI = 0x08100000u;

extern "C" const Op1fCard op1f_card_drumchop OP1F_NAMED("op1f_card_drumchop");
#define CARD (&op1f_card_drumchop)

#define COLD __attribute__((optimize("Os"), noinline))

// ---------------------------------------------------------------- the unit's memory
#ifdef DC_HOST
u32 host_peek32(u32 a);
u32 host_canvas_at(void* cv, int x, int y);
u32 host_peek8(u32 a);
void host_poke32(u32 a, u32 v);
void host_pick(u32 id, u32 slot);
static inline u32 peek32(u32 a) { return host_peek32(a); }
static inline u32 peek8(u32 a) { return host_peek8(a); }
static inline void poke32(u32 a, u32 v) { host_poke32(a, v); }
#else
static inline u32 peek32(u32 a) { return *(const volatile u32*)a; }
static inline u32 peek8(u32 a) { return *(const volatile u8*)a; }
static inline void poke32(u32 a, u32 v) { *(volatile u32*)a = v; }
#endif
// [a, a + bytes) lies inside [lo, hi), a word-aligned
static inline int span_ok(u32 a, u32 bytes, u32 lo, u32 hi) {
    if ((a & 3u) != 0u || a < lo || a >= hi) return 0;
    return hi - a >= bytes;
}

// ---------------------------------------------------------------- shared with the input function, a word at a time
static volatile u32 shown_where, shown_how;
static volatile u32 hit_word;                 // (count << 8) | the drum key (0..23) last struck in the drum mode
// Drum keys held down now, a byte each: 1 from the key's down (answered OP1F_SEEN, so the base tells us its up) to its
// up. A byte each, each written by that key's own events alone, so no event can undo another key's (a word of bits
// changed by two threads could). Version 3 answered 0 at the down and so never saw an up: the first key struck stayed
// "held" for the rest of the run, and every drop after it was taken for a paste (the owner's unit, 2026-11-27).
static volatile u8 held[KEYS];
static volatile u32 map_live;               // the keyboard's map has been seen holding a key the page saw go down
static volatile u32 stale_seen;             // lifts and drops where a key noted held was up in the keyboard's map
static volatile int knob_turn[4];              // turns in the CHOP view, 1024 a step
static volatile int knob_turn_shift[4];        // version 16: shift and turns in the CHOP view (the trim and the points)
static volatile u32 pick_asked;                // version 16: a drum key struck in the CHOP view (its slice's start picked)
static volatile u32 clicks[4], clicks_shift[4];   // knob clicks counted (KEY view: watched; CHOP view: taken)
static volatile u32 lazy_armed;             // written by the frame: LAZY is the CHOP view's way now
static volatile u32 taps_n, taps_at[CUTS_MOST];   // lazy taps: frames, in the order made (the frame sorts them)
static volatile u32 taps_taken;             // keys whose down was a tap, a bit each (their ups are taken too)
static volatile u32 drop_held_place;              // the drop key went down on the page (the place + 1), 0 none
static volatile int drop_reply;            // op1f_sample_drop's answer
static volatile u32 drop_length;            // the clipboard's frames at the ask
static volatile u32 tail_busy;              // the frame is clearing the sample past its end: no keep until it is done
static volatile u32 keep_soon;              // a drop's tail was cleared: the keep may come at a turn too
static volatile u32 drop_count;             // (count << 8) | place, written after drop_reply
static volatile u32 copy_asked, paste_asked;   // (count << 8) | key
static volatile u32 list_up;                   // version 8: the drum sound list shows (the frame's screen 45): no keep asked
static volatile u32 keep_slot;                 // version 8: the drum slot of the last keep asked
static u32 keep_keys;                        // version 8: the keys' start, end and mode words as the page last saw them
static volatile u32 keep_pending;           // the page wrote points: the unit is asked to keep the sound at a key event
static volatile int keep_answer;
static volatile u32 keep_asked;             // count of asks made
static volatile u32 view_chop;              // the frame's view, read by the input function
// version 13: the blue knob held (its raw press, key 61) for HOLD_MS without a turn in the KEY view: every key of the
// kit takes the shown key's pitch (coarse and fine). The click the unit makes at the release (key 54) is then taken,
// so TE's fine pitch does not toggle; a shorter press passes its click to the unit as before.
enum { HOLD_MS = 500 };
// version 16 (a user's ask, 2026-12-06: "long-click a knob sets its parameter on every key, as for PITCH"): every
// knob held (its raw press, keys 61..64) for HOLD_MS without a turn in the KEY view sets on every key of the kit what
// that knob turns (with shift as at the press), the shown key's value:
//   blue: the pitch (version 13's, unchanged); shift + blue: the direction (the fade mode in its low bits stays each key's)
//   ochre or grey: every key's in and out onto zero crossings (version 15's snap of all keys, which was shift + orange)
//   shift + ochre: the pan (L/R or A/B, its law); shift + grey: the attack and the fade mode (ATTACK, RELEASE, ATT+REL)
//   orange: the play mode (each key then counts as set by hand); shift + orange: the gain
// The click the unit makes at the release (keys 54..57) is taken after a hold, so TE's own click (fine pitch, a zoom,
// L+R or A+B, the fade mode, drumchop's CHOP view or snap) does not follow it; a shorter press passes its click on as
// before. Against an accidental hold (all but version 13's plain blue, kept exactly): a turn of any knob or a drum key
// struck during the press is no hold. Key 64 has no bit in the keyboard's 64-bit map (keys 0..63), so its up event
// alone ends that press.
enum { HOLD_PITCH = 0, HOLD_DIR, HOLD_SNAP, HOLD_PAN, HOLD_FADE, HOLD_PLAY, HOLD_GAIN, HOLDS };
static volatile u32 hold_down[4], hold_ms[4], hold_turned[4], hold_fired[4], hold_eat[4], hold_shift[4];
static volatile u32 hold_asked[HOLDS];
// version 14: the keyboard's map is trusted for a knob's press only once it has been seen holding it during a press (13
// trusted it from the drum keys alone; on the owner's unit the knob's press was never in it, so every frame took the
// knob for let go and no hold fired after the first drum key: 13-dev, 2026-12-04); version 16: each of 61..63
static volatile u32 knob_in_map[3];
static volatile u32& blue_in_map = knob_in_map[0];
static volatile u32 snap_asked;             // shift and the orange click in the KEY view: the key's points to zero crossings
// What a hold of knob i sets, shift or not at its press.
static inline u32 hold_what(u32 i, u32 shift) {
    static const u8 W[4][2] = { { HOLD_PITCH, HOLD_DIR }, { HOLD_SNAP, HOLD_PAN }, { HOLD_SNAP, HOLD_FADE }, { HOLD_PLAY, HOLD_GAIN } };
    return W[i & 3u][shift ? 1 : 0];
}
// The press of knob i judged (at its up, its click, or a frame): a hold fires once, its click then taken.
static inline void hold_judge(u32 i, u32 now) {
    if (!hold_turned[i] && !hold_fired[i] && now - hold_ms[i] >= (u32)HOLD_MS && !view_chop) {
        hold_fired[i] = 1; hold_eat[i] = 1;
        const u32 w = hold_what(i, hold_shift[i]);
        hold_asked[w] = hold_asked[w] + 1u;
    }
}
// version 15: the DRUM mode key (3) closes the CHOP view, changing nothing; taken only while the CHOP view is up
static volatile u32 drum_cancel, drum_taken;
static volatile u32 mode_turns;             // version 5: turns of the orange knob in the KEY view (no shift): TE's play mode, by hand
static volatile u32 point_turns;            // version 6: turns of the ochre and grey knobs in the KEY view (no shift): TE's in and out

enum { KEY_SHIFT = 38, KEY_LIFT = 10, KEY_DROP = 11, KEYS_FIRST = 13, KEYS_LAST = 53 };

// drumchop's page shows on one of the eight drum sounds (the base's last word to drumchop_shown)
static inline int drum_page_up() {
    if ((shown_how & (u32)OP1F_SHOWN_UP) == 0u) return 0;
    return shown_where - (u32)OP1F_PLACE_DRUM < (u32)SLOTS;
}

// FW_KEY[k]: the firmware's number for drum key k, k = 0 the keybed's first note up to k = 23 its last (OS 1.7.3+0,
// research/knowledge/os/keys-input.md). pad_of answers the reverse, -1 for a number that is no drum key.
static const u8 FW_KEY[KEYS] = { 39, 13, 40, 14, 41, 15, 42, 28, 32, 29, 22, 30, 31, 23, 48, 24, 49, 25, 50, 51, 26, 52, 27, 53 };
static int pad_of(u32 n) {
    int k = (int)KEYS;
    while (--k >= 0 && FW_KEY[k] != n) {}
    return k;
}

// The drum keys the keyboard's map says are held, a bit each.
static u32 map_keys_held() {
    const u32 lo = peek32(KEY_MAP_LO), hi = peek32(KEY_MAP_HI);
    u32 m = 0;
    for (u32 k = 0; k < (u32)KEYS; ++k) {
        const u32 n = FW_KEY[k];
        if (((n < 32u ? lo >> n : hi >> (n - 32u)) & 1u) != 0u) m |= 1u << k;
    }
    return m;
}

// The drum keys noted held, a bit each.
static u32 noted_held() {
    u32 h = 0;
    for (u32 k = 0; k < (u32)KEYS; ++k) if (held[k]) h |= 1u << k;
    return h;
}

// The drum keys held now for a copy or a paste: noted held (their down seen, their up not yet), and, once the keyboard's
// map has been seen to follow the keys, held in the map too. A copy or paste needs a key physically held at this moment.
static u32 held_now() {
    const u32 h = noted_held();
    if (!map_live || h == 0u) return h;
    const u32 m = h & map_keys_held();
    if (m != h) stale_seen = stale_seen + 1u;
    return m;
}

extern "C" void drumchop_shown(unsigned where, unsigned how) OP1F_NAMED("drumchop_shown");
extern "C" void drumchop_shown(unsigned where, unsigned how) { shown_where = where; shown_how = how; }

// The voice that plays key 0 and sounds, and where (a frame): -1 when none.
static int key0_voice(u32* frame) {
    int best = -1;
    u32 bp = 0;
    u32 at = VOICE_BASE, idx = VOICE_KEY_IDX;
    for (u32 v = 0; v < (u32)VOICES; ++v, at += (u32)VOICE_SIZE, idx += 4u) {
        if (peek32(idx) != 0u) continue;                  // this voice plays another key
        if (peek32(at + (u32)VOICE_STATE) == 0u) continue; // silent
        const u32 p = peek32(at + (u32)VOICE_POS);
        if (best < 0 || p > bp) { best = (int)v; bp = p; }
    }
    if (frame) *frame = bp >> 11;
    return best;
}

static volatile u32 copied_to_file, copy_refused;
static void ask_keep() {
    if (!keep_pending || !drum_page_up() || tail_busy || list_up) return;   // the sample past its end is cleared before any keep (owed too)
    keep_soon = 0;
    const u32 slot = shown_where - (u32)OP1F_PLACE_DRUM;
    if (slot < (u32)SLOTS) keep_slot = slot;
    if (slot < (u32)SLOTS && peek32(SLOT_TO_FILE) == SLOT_TO_FILE_WORD) {
#ifndef DC_HOST
        ((SlotToFileFn)SLOT_TO_FILE)(DRUM_RECORDS + slot * 0x34u);    // the 24 keys into the sound's record, as an edit does
#endif
        copied_to_file = copied_to_file + 1u;
    } else copy_refused = copy_refused + 1u;
    const int t = op1f_sample_changed(CARD, ASK_ENGINE, shown_where);
    if (t == OP1F_BUSY) return;                    // asked again at a later key event
    keep_answer = t;
    keep_asked = keep_asked + 1u;
    keep_pending = 0; keep_keys = 0;
}

static inline int is_down(u32 what) { return what == (u32)OP1F_DOWN || what == (u32)OP1F_DOWN_SHIFT; }

extern "C" int drumchop_input(const Op1fInput* e) OP1F_NAMED("drumchop_input");
extern "C" int drumchop_input(const Op1fInput* e) {
    if (e->bytes < 40u) return 0;
    const int down = is_down(e->what);
    // the keyboard's keys: the key struck noted in the drum mode, whatever the screen; on the page in LAZY, a tap
    const int keybed = e->what != (u32)OP1F_TURN && e->key != (u32)KEY_SHIFT && e->key - (u32)KEYS_FIRST <= (u32)(KEYS_LAST - KEYS_FIRST);
    if (keybed) {
        const int k = pad_of(e->key);
        if (k < 0) return 0;
        const u32 bit = 1u << k;
        if (down && e->mode != 1u) return 0;              // a key is noted in the drum mode only; its up in any mode
        if (down) {
            if (e->mine && drum_page_up() && lazy_armed && k != 0) {
                u32 f = 0;
                if (key0_voice(&f) >= 0) {              // key 0 plays the sample: this key marks a cut, silent
                    const u32 n = taps_n;
                    if (n < (u32)CUTS_MOST) { taps_at[n] = f; taps_n = n + 1u; }
                    taps_taken = taps_taken | bit;
                    return 1;
                }
            }
            held[k] = 1;
            hit_word = ((hit_word + 0x100u) & ~0xffu) | (u32)k;
            for (u32 i = 0; i < 4u; ++i) if (hold_down[i] && (i != 0u || hold_shift[i])) hold_turned[i] = 1;   // version 16: no hold
            if (view_chop) pick_asked = pick_asked + 1u;  // version 16: the CHOP view's point picked by the key struck
            return OP1F_SEEN;                             // the unit plays it as always, and the base tells us its up
        }
        if (e->what == (u32)OP1F_UP) {
            held[k] = 0;
            if (taps_taken & bit) { taps_taken = taps_taken & ~bit; return 1; }
        }
        return 0;
    }
    if (!e->mine || !drum_page_up()) return 0;
    if (e->key == (u32)KEY_SHIFT) return 0;           // the unit sees shift as always
    if (e->key == 3u && e->what != (u32)OP1F_TURN) {   // version 15: DRUM closes the CHOP view; the unit never sees it then
        if (down && e->what != (u32)OP1F_DOWN_SHIFT && !e->shift && view_chop) { drum_taken = 1; drum_cancel = drum_cancel + 1u; return 1; }
        if (!down && drum_taken) { drum_taken = 0; return 1; }
        return 0;
    }
    // every other event on the page comes on the key thread: the place to ask the unit to keep what was written
    // (not at a turn: the CHOP view writes at every step, and the unit writes the whole sample at each keep; but the
    // first turn after a drop's tail was cleared may, so the cut and its silence reach the sound's file soon)
    if (e->thread == (u32)OP1F_KEY_THREAD && e->what != (u32)OP1F_UP && (e->what != (u32)OP1F_TURN || keep_soon)) ask_keep();
    const int shift = e->what == (u32)OP1F_DOWN_SHIFT || e->shift != 0;
    if (e->what == (u32)OP1F_TURN) {
        for (u32 i = 0; i < 4u; ++i)                     // a turn while pressed: no hold (version 13's blue: its own turn only)
            if (hold_down[i] && (i == e->key || i != 0u || hold_shift[i])) hold_turned[i] = 1;
        if (e->key == 3u && !view_chop && !shift) mode_turns = mode_turns + 1u;   // TE's orange knob: the key's play mode, by hand
        if ((e->key == 1u || e->key == 2u) && !view_chop && !shift) point_turns = point_turns + 1u;   // TE's in or out point
        if (e->key > 3u || !view_chop) return 0;      // KEY view: the unit's drum sampler edits the key
        if (shift) knob_turn_shift[e->key] = knob_turn_shift[e->key] + e->turn;   // version 16: the trim and the points
        else knob_turn[e->key] = knob_turn[e->key] + e->turn;
        return 1;
    }
    const u32 i = e->key - 54u;                       // the knobs' clicks: keys 54..57
    if (i < 4u) {
        if (view_chop) {
            if (down) { if (shift) clicks_shift[i] = clicks_shift[i] + 1u; else clicks[i] = clicks[i] + 1u; }
            return 1;
        }
        if (hold_eat[i]) { if (!down) hold_eat[i] = 0; return 1; }   // the click after a hold: not TE's, nor the CHOP view
        if (down && hold_down[i]) {                   // the click before the press's up: the hold judged here
            hold_down[i] = 0;
            hold_judge(i, op1f_ms());
            if (hold_fired[i]) { hold_eat[i] = 1; return 1; }
        }
        if (i == 3u && down && !shift) { clicks[3] = clicks[3] + 1u; return 1; }   // orange: the CHOP view
        if (i == 3u && down && shift) { snap_asked = snap_asked + 1u; return 1; }   // shift + orange: snap the key
        if (down && !shift) clicks[i] = clicks[i] + 1u;   // watched: the unit's own page does its part too
        return 0;
    }
    if (e->key >= 61u && e->key <= 64u && !view_chop) {   // version 16: every knob's press watched for a hold
        const u32 i = e->key - 61u;
        if (down) {
            hold_eat[i] = 0; hold_turned[i] = 0; hold_fired[i] = 0; hold_shift[i] = shift ? 1u : 0u;
            hold_ms[i] = op1f_ms(); hold_down[i] = 1;
            return OP1F_SEEN;
        }
        if (hold_down[i]) {
            hold_down[i] = 0;                         // a hold the frame had no time to see is taken at the release
            hold_judge(i, op1f_ms());
            if (hold_fired[i]) hold_eat[i] = 1;
        }
        return 0;
    }
    if (e->key >= 61u && e->key <= 64u) return view_chop ? 1 : 0;   // a knob pressed: the CHOP view keeps it
    // lift and drop: what a key held means is decided at the key's down, from the keys held at that moment; its up
    // goes with it (an up comes only for a down this page took)
    if (e->key == (u32)KEY_LIFT) {
        if (down) {
            const u32 h = held_now();
            if (!h) return 0;                         // no key held: the unit's own lift
            u32 k = 0;
            while (k < (u32)KEYS && !(h & (1u << k))) ++k;
            copy_asked = ((copy_asked + 0x100u) & ~0xffu) | k;
            return 1;
        }
        return 0;
    }
    if (e->key == (u32)KEY_DROP) {
        if (down) {
            const u32 h = held_now();
            if (h) {                                  // a key held and drop: paste onto it
                u32 k = 0;
                while (k < (u32)KEYS && !(h & (1u << k))) ++k;
                paste_asked = ((paste_asked + 0x100u) & ~0xffu) | k;
                drop_held_place = 0;
                return 1;
            }
            if (shift) return 0;                      // shift and drop: the unit's
            drop_held_place = shown_where + 1u;
            return 1;
        }
        if (e->what != (u32)OP1F_UP || !drop_held_place) return 0;
        const u32 place = drop_held_place - 1u;
        drop_held_place = 0;
        drop_length = peek32(CLIP_LENGTH);
        drop_reply = op1f_sample_drop(CARD, ASK_ENGINE, place);
        drop_count = ((drop_count + 0x100u) & ~0xffu) | (0xffu & place);
        return 1;
    }
    return 0;
}

// ---------------------------------------------------------------- the frame's own
enum State { S_NONE = 0, S_SETTLE, S_ANALYSE, S_READY, S_REFUSED, S_EMPTY };   // S_EMPTY: analysed, under 0.1 s of sound
enum Why { W_OK = 0, W_NO_SLOT, W_NO_OBJECT, W_NO_SAMPLE, W_SHORT };
enum Msg { MS_NONE = 0, MS_ANALYSING, MS_NO_SAMPLE, MS_SHORT, MS_NOTHING_LIFTED, MS_DROP_REFUSED, MS_DROPPING, MS_UNDONE,
           MS_COPIED, MS_PASTED, MS_NOTHING_COPIED, MS_BUSY, MS_DISK, MS_KEPT, MS_SNAPPED, MS_FIRST20, MS_FIRST12,
           MS_TOO_LONG, MS_NOT_RIDING, MS_DROP_FAILED, MS_NOT_NOW, MS_PITCH_ALL, MS_SNAP_ALL,
           MS_DIR_ALL, MS_PAN_ALL, MS_ATTACK_ALL, MS_RELEASE_ALL, MS_ATTREL_ALL, MS_PLAY_ALL, MS_GAIN_ALL, MS_COUNT };
static const char* const MSG_WORDS[MS_COUNT] = { "", "analysing", "no sample", "too short", "nothing lifted", "drop refused",
                                        "dropping", "undone", "copied", "pasted", "nothing copied", "busy, again",
                                        "disk mode", "kept", "snapped", "first 20 s", "first 12 s", "cut too long",
                                        "not drum chop", "drop failed", "not now, again", "pitch to all keys", "snapped all keys",
                                        "direction to all keys", "pan to all keys", "attack to all keys", "release to all keys",
                                        "att+rel to all keys", "play mode to all keys", "gain to all keys" };

// What the header says for a drop the base or the unit refused (docs/sample.md, "The answers").
static u32 msg_of_refusal(int a, u32 disk) {
    if (a == OP1F_EMPTY) return MS_NOTHING_LIFTED;          // no cut lifted, or a copied sound in its place
    if (a == OP1F_BUSY) return MS_BUSY;                      // another drop or clipboard work under way
    if (a == OP1F_NOT_NOW) return disk ? MS_DISK : MS_NOT_NOW;
    if (a == OP1F_TOO_LARGE) return MS_TOO_LONG;             // past the sound's memory: not seen (the unit takes 20 s)
    if (a == OP1F_NOT_HERE) return MS_NOT_RIDING;
    if (a == OP1F_FAILED) return MS_DROP_FAILED;
    return MS_DROP_REFUSED;
}
static const char* const MODE_WORDS[MODES] = { "transient", "even", "beat", "lazy" };
static const char* const MAP_WORDS[MAPS] = { "order", "sort", "shuffle" };
static const char* const NOTE_WORDS[NOTES] = { "1/32", "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars" };
static const char* const NAME[12] = { "f", "f#", "g", "g#", "a", "a#", "b", "c", "c#", "d", "d#", "e" };

struct Smp { u32 slot, words, stereo, frames, table; const s16* d; };

static struct {
    u32 started, ms;
    u32 slot;                      // the drum sound whose page is up, 0..7
    u32 was_up;
    // the sample and its analysis
    u32 state, why, sig, settle_at, done_at, analyse_from, began_ms;
    u32 sig_slot;                  // version 6: the slot + 1 whose sample `sig` is (one word serves every drum sound's page)
    s32 prev;
    u32 dropped[SLOTS];
    u32 dropped_stale[SLOTS];      // a `dropped` the sample is no longer (TE's own drop rendered over it): not its end
    // the views
    u32 chop;                      // the CHOP view
    u32 mode, sens, parts, note, map, play, seed, gap_ms;
    u32 struck_seen, key;
    u32 clicks_seen[4], clicks_shift_seen[4];
    int rest[4], turned_seen[4];
    u32 fine, zoom;                // the KEY view's mirror of the unit's page: fine pitch shown; 0, 1 in, 2 out zoom
    // undo and the clipboard
    u32 undo[KEYS][3];             // start, end, mode of each key before the CHOP view's first write
    u32 has_undo, wrote;
    u32 clip[REC_WORDS], has_clip, copy_seen, paste_seen, snap_seen, snap_all_seen, drum_cancel_seen, hold_seen[HOLDS];
    // the drop
    u32 drop_seen, drop_job, drop_place, autochop;
    u32 keep_seen;
    // lazy
    u32 taps_seen;
    // a message in the header
    u32 msg, msg_at, msg_ms;
    // the sample's end (the ghost tail): every key's points stay inside [0, limit); the slot's memory past it is cleared
    u32 limit, analysed, last_nz;      // the end in frames (0 until analysed); the frames analysed; the last sound + 1
    u32 clamp_all, clamps, clamp_logs;  // after a drop: every key brought inside at once; keys brought inside so far
    u32 tail_at, tail_end, tail_found, tail_slot, tail_done_logs;   // the clear under way: frames [tail_at, tail_end)
    u32 tail_drop;                      // the clear follows a drop: a keep after it, so the sound's file loses the tail
    u32 tail_words, tail_dropped;       // the sample the clear began on: stopped if either changes
    u32 tail_from;                      // where the clear under way began
    u32 tail_head;                      // the sum of its sample's first frames (head_sum) when it began
    u32 hash;                           // version 5: a sum of the frames analysed, for the log (held against the kit's file by sum)
    u32 mode_turns_seen;
    u32 owed, owed_from, owed_slot;     // version 6: a clear owed (the sample analysed): begun only once drumchop writes
    u32 point_turns_seen, points_open_until;   // version 6: TE's in or out knob turned; a key's move is taken as its until then (ms)
    u32 clean_slot, clean_from, clean_words, clean_dropped;   // the last clear done: its slot + 1, start and sample
    u32 disk;
    // what is drawn
    u32 rec[REC_WORDS], starts[KEYS], ends[KEYS];
    u32 version, painted[2], hold_ok;
    u32 shown_mask;                // the groups shown, as last set
    int ruler_in, ruler_out;
    u32 texts_set;
    u32 head_play, head_x;
    u32 logs, stood, ctl_seen, key_seen, ctl_logs, key_proved, ctl_proved;
    u32 stale_said, stale_logs;
    u32 points_slot;                    // the slot (+ 1) whose points starts[] and ends[] hold, 0 none
    // version 16: the CHOP view's trim (shift + ochre, shift + grey): the region every way chops inside, its start and end
    // as turned (frames; 0 the sample's start, or its end), each written at the nearest zero crossing. Never written into
    // the sample: only the keys' points lie inside it. Forgotten with the sample.
    u32 trim_lo, trim_hi;
    // the chop the keys hold now (this visit of the CHOP view, this sample): its region, the point picked (a cut, shift +
    // blue or a key struck) and where shift + orange has moved it (frames, before its zero crossing)
    u32 plan_ok, plan_lo, plan_hi, pick, nudge_f, nudge_ok, pick_seen;
    int rest_s[4], turned_s_seen[4];
    // LAZY: key 1's points before LAZY made it the whole region in this visit (put back when no tap is kept)
    u32 lazy_k0[3], lazy_k0_saved, lazy_k0_pm, lazy_k0_mark;
} st;

static Analysis* an;
static Smp where;                                    // this frame's sample (version 16: declared here, read by the views too)
static inline u32 plan_now();
static inline u32 first_point();
static inline u32 points_n();
static void finish_lazy();

// The frames of drumchop's last drop into the slot while they are still its sample's, else 0. The base keeps `dropped`
// until a sound is loaded there; TE's own drop (the drop key on T2..T4) renders over the sample without changing it.
static inline u32 dropped_of(u32 slot) { return slot < (u32)SLOTS && st.dropped[slot] != st.dropped_stale[slot] ? st.dropped[slot] : 0u; }


// The words the unit counts for a drum slot's sample (its object's length word), 0 when the object is not where it
// should be.
static u32 words_of(u32 slot) {
    if (slot >= (u32)SLOTS) return 0;
    const u32 h = peek32(SLOT_SAMPLES + 4u * slot);
    if (!span_ok(h, 4, RAM_LO, RAM_HI)) return 0;
    const u32 obj = peek32(h);
    if (!span_ok(obj, (u32)SAMPLE_OBJ_SIZE, RAM_LO, RAM_HI)) return 0;
    return peek32(obj + (u32)WORDS_AT);
}

// The drum sound's sample, every address checked. Answers W_OK or why not.
static u32 locate(Smp& w, u32 slot) {
    w.slot = slot; w.words = w.stereo = w.frames = 0; w.d = 0;
    w.table = KEY_RECORDS + slot * (u32)SLOT_REC_SIZE;
    if (slot >= (u32)SLOTS || !span_ok(w.table, (u32)SLOT_REC_SIZE, RAM_LO, RAM_HI)) return W_NO_SLOT;
    const u32 h = peek32(SLOT_SAMPLES + 4u * slot);
    if (!span_ok(h, 4, RAM_LO, RAM_HI)) return W_NO_OBJECT;
    const u32 obj = peek32(h);
    if (!span_ok(obj, (u32)SAMPLE_OBJ_SIZE, RAM_LO, RAM_HI)) return W_NO_OBJECT;
    w.words = peek32(obj + (u32)WORDS_AT);
    Op1fSample got;
    got.bytes = 0;
    if (op1f_sample_get(CARD, (u32)OP1F_PLACE_DRUM + slot, &got) != 0 || got.data == 0) return W_NO_OBJECT;
    w.d = got.data;
    w.stereo = got.stereo != 0 ? 1u : 0u;
    st.dropped[slot] = got.dropped;
    if (w.words < 8u) return W_NO_SAMPLE;
    w.frames = (w.words - 8u) >> w.stereo;
    if (dropped_of(slot)) w.frames = got.dropped; // a drop leaves the object's word count at the old sample's
    if (w.frames > cap_of(w.stereo)) w.frames = cap_of(w.stereo);
    if (w.frames < 4410u) return W_SHORT;          // less than 4,410 frames: too short to cut
#ifndef DC_HOST
    if (!span_ok((u32)(unsigned long)w.d, w.frames << (1u + w.stereo), RAM_LO, RAM_HI)) return W_NO_SAMPLE;
#endif
    return W_OK;
}

// What says "the same sample": its place, length, channels and a few of its words.
static u32 signature(const Smp& w) {
    u32 s = (u32)(unsigned long)w.d ^ (w.frames << 1) ^ w.stereo ^ (w.slot << 28);
    const u32 step = w.frames >> 3;
    for (u32 i = 0; i < 8u; ++i) {
        const u32 f = 16u + i * step;
        if (f >= w.frames) break;
        const u32 at = w.stereo ? 2u * f : f;
        s = (s << 5 | s >> 27) ^ ((u32)(u16)w.d[at] | (u32)(u16)w.d[at + 1u] << 16);
    }
    return s ? s : 1u;
}

static void say(u32 m, u32 ms) { st.msg = m; st.msg_at = ms; st.msg_ms = m == (u32)MS_FIRST20 || m == (u32)MS_FIRST12 ? 2500u : 1500u; ++st.version; }

// ---------------------------------------------------------------- the key records
static inline u32 rec_at(u32 slot, u32 key) { return KEY_RECORDS + slot * (u32)SLOT_REC_SIZE + key * (u32)KEY_REC_SIZE; }

// The play mode of a key drumchop chops (version 5, the owner, 2026-11-28: "default mode should be regular -> that stops
// playing once you let off the key"). The CHOP view's orange knob starts at TE's gate (the plain arrow: the key sounds
// while it is held), and every chop sets it on the keys it writes, over the kit's own (many kits are one shot, the arrow
// to a bar). A key whose mode the owner set by hand (TE's orange knob turned in the KEY view while the key is shown, or
// a paste onto it) keeps it at the next chop, unless the owner turned the CHOP view's orange knob in this visit of the
// view: that is a mode asked for every key. A new sample (another kit, a drop) forgets the hand-set keys. TE keeps the mode in the top three bits of the record's +0xc: the mode is the word >> 29
// (0 gate, 1 one shot, 2 group, 3 loop), the bits below the knob's place inside it; a mode's middle is (2m + 1) << 28.
enum { PM_KIT = 0, PM_OURS = 1, PM_HAND = 2 };
static u8 pm_state[KEYS], pm_undo_state[KEYS];
static u32 pm_mark[KEYS], pm_undo_mark[KEYS];
static u32 pm_slot1;                                    // the slot + 1 whose keys pm_state and pm_mark are of; 0 none
static u32 play_chosen;                                 // the owner turned the CHOP view's orange knob in this visit

static u32 pm_keys;                                     // version 10: pm_slot1's keys hashed as the page last saw them (0 none)
static void pm_forget() { pm_slot1 = 0; pm_keys = 0; for (u32 k = 0; k < (u32)KEYS; ++k) { pm_state[k] = PM_KIT; pm_mark[k] = 0; } }

// The play mode for key k of the slot, at a chop.
static void set_play(u32 slot, u32 k, u32 play) {
    if (pm_slot1 != slot + 1u) { pm_forget(); pm_slot1 = slot + 1u; }
    const u32 at = rec_at(slot, k) + 4u * (u32)R_MODE;
    const u32 cur = peek32(at), word = (2u * play + 1u) << 28;
    if (pm_state[k] == PM_HAND && !play_chosen) return;                                        // the owner's own: left so
    if ((cur >> 29) != play) poke32(at, word);
    pm_state[k] = PM_OURS;
    pm_mark[k] = peek32(at);
    pm_keys = 0;                                        // drumchop's own write: the watch below starts again from the page
}

// One key's start and end written, in the order that keeps the start before the end at every moment.
static void write_points(u32 slot, u32 key, u32 s, u32 e) {
    const u32 at = rec_at(slot, key);
    if (s > 0x7fffffffu) s = 0x7fffffffu;
    if (e > 0x7fffffffu) e = 0x7fffffffu;
    if (e < s + (u32)MIN_Q) { if (s + (u32)MIN_Q <= 0x7fffffffu) e = s + (u32)MIN_Q; else { s = e - (u32)MIN_Q; } }
    const u32 old_end = peek32(at + 4u * (u32)R_END);
    if (s < old_end) { poke32(at + 4u * (u32)R_START, s); poke32(at + 4u * (u32)R_END, e); }
    else { poke32(at + 4u * (u32)R_END, e); poke32(at + 4u * (u32)R_START, s); }
}

static void take_undo(u32 slot) {
    if (st.has_undo) return;
    for (u32 k = 0; k < (u32)KEYS; ++k) {
        const u32 at = rec_at(slot, k);
        st.undo[k][0] = peek32(at + 4u * (u32)R_START);
        st.undo[k][1] = peek32(at + 4u * (u32)R_END);
        st.undo[k][2] = peek32(at + 4u * (u32)R_MODE);
        pm_undo_state[k] = pm_slot1 == slot + 1u ? pm_state[k] : (u8)PM_KIT;
        pm_undo_mark[k] = pm_slot1 == slot + 1u ? pm_mark[k] : 0u;
    }
    st.has_undo = 1;
}

static COLD void put_undo(u32 slot) {
    if (!st.has_undo) return;
    for (u32 k = 0; k < (u32)KEYS; ++k) {
        write_points(slot, k, st.undo[k][0], st.undo[k][1]);
        poke32(rec_at(slot, k) + 4u * (u32)R_MODE, st.undo[k][2]);
        pm_state[k] = pm_undo_state[k]; pm_mark[k] = pm_undo_mark[k];   // each mode's owner as it was too
    }
    pm_slot1 = slot + 1u;
    pm_keys = 0;
    st.has_undo = 0;
    keep_pending = 1;
    st.points_slot = 0;                               // the points put back exactly as they were: not taken for a knob's move
}

// ---------------------------------------------------------------- the chop
static Cuts cuts;
static Slices slices;
static int keymap[KEYS];

static u32 frames_of_ms(u32 ms) { return ms * 44u + ms / 10u; }   // 44.1 frames a ms

// A cut moved to the nearest place at or before it where the mix crosses zero (within 6 ms), a little before the hit.
static u32 snap(const Smp& w, u32 f) {
    if (f == 0u || f >= w.frames) return f < w.frames ? f : 0u;
    u32 g = f > 66u ? f - 66u : 0u;                  // 1.5 ms of the hit's own start kept
    const u32 sh = w.stereo, step = 1u + sh;
    const s32 mask = -(s32)sh;
    const u32 lo = g > 264u ? g - 264u : 0u;
    s32 last = 0;
    const s16* p = w.d + ((g + 1u) << sh);
    for (u32 i = g + 1u; i > lo; --i) {
        p -= step;                                        // frame i - 1
        const s32 m = mix_sum(p, sh, mask);
        if (i != g + 1u && ((m <= 0 && last > 0) || (m >= 0 && last < 0) || m == 0)) return i - 1u;
        last = m;
    }
    return g;
}

// A lazy tap: a finger is late, so the hit the tap meant is the onset found 60 ms before it to 10 ms after (the
// nearest before the tap first); with none there, the tap's own place at a zero crossing.
static u32 lazy_cut(const Smp& w, u32 tap) {
    const u32 early = frames_of_ms(60), late = frames_of_ms(10);
    u32 best = 0xffffffffu;
    for (u32 i = 0; i < an->ncands; ++i) {
        const u32 f = an->cands[i].frame;
        if (f + early < tap || f > tap + late) continue;
        if (best == 0xffffffffu || (f <= tap && (best > tap || f > best)) || (best > tap && f < best)) best = f;
    }
    if (best != 0xffffffffu) return refine_onset(w.d, w.stereo, w.frames, best);
    return snap(w, tap);
}

// The nearest frame to f where the mix crosses zero, either way, within 512 frames; f when none.
static u32 nearest_zero(const Smp& w, u32 f) {
    if (f >= w.frames) return f;
    const u32 sh = w.stereo, step = 1u + sh;
    const s32 mask = -(s32)sh;
    const s16* down = w.d + (f << sh);                    // frame f - k, walking back
    const s16* up = down;                                 // frame f + k, walking on
    s32 prev_lo = 0, prev_hi = 0;
    for (u32 k = 0; k <= 512u; ++k) {
        if (f >= k) {
            const u32 j = f - k;
            const s32 m = mix_sum(down, sh, mask);
            if (m == 0 || (k && (m < 0) != (prev_lo < 0))) return m == 0 ? j : j + 1u;
            prev_lo = m;
            if (j != 0u) down -= step;
        }
        if (f + k < w.frames) {
            const u32 j = f + k;
            const s32 m = mix_sum(up, sh, mask);
            if (m == 0 || (k && (m < 0) != (prev_hi < 0))) return j;
            prev_hi = m;
            up += step;
        }
    }
    return f;
}

static u32 tempo_beat8() {
    const u32 bpm16 = bpm16_of_bits(peek32(TEMPO));
    return beat8_of_bpm16(bpm16 ? bpm16 : 120u * 16u);
}

// Version 16: the region the CHOP view chops inside, [lo, hi): the trim's start and end at their nearest zero
// crossings, the whole sample (0, its end) where none is set; at least 0.1 s, else the whole sample.
enum { REGION_LEAST = 4410 };
static void region(const Smp& w, u32& lo, u32& hi) {
    const u32 frames = an->frames;
    lo = st.trim_lo && st.trim_lo < frames ? nearest_zero(w, st.trim_lo) : 0u;
    hi = st.trim_hi && st.trim_hi < frames ? nearest_zero(w, st.trim_hi) : frames;
    if (hi > frames) hi = frames;
    if (lo >= hi || hi - lo < (u32)REGION_LEAST) { lo = 0; hi = frames; }
}

// The cuts of the CHOP view's settings, snapped; the slices and the keys' map. Version 16: inside the region.
static void plan(const Smp& whole) {
    Smp w = whole;                                 // the sample to its end: nothing past it is cut or played
    const u32 frames = an->frames;
    if (w.frames > frames) w.frames = frames;
    u32 lo, hi;
    region(w, lo, hi);
    const u32 len = hi - lo;
    if (st.mode == (u32)M_TRANSIENT) chop_transient(*an, st.sens, frames_of_ms(st.gap_ms), cuts, lo, hi);
    else if (st.mode == (u32)M_EVEN) { chop_even(len, st.parts, cuts); for (u32 i = 0; i < cuts.n; ++i) cuts.at[i] += lo; }
    else if (st.mode == (u32)M_BEAT) { chop_beat(len, tempo_beat8(), st.note, cuts); for (u32 i = 0; i < cuts.n; ++i) cuts.at[i] += lo; }
    else {                                           // LAZY: the taps alone (each slice from a tap to the next), each
        cuts.n = 0;                                  // moved onto the hit it meant; a tap outside the region left out
        const u32 n = taps_n;
        for (u32 i = 0; i < n && i < (u32)CUTS_MOST; ++i) {
            const u32 c = lazy_cut(w, taps_at[i]);
            if (c >= lo && c < hi) cuts_add(cuts, c, frames_of_ms(20));
        }
    }
    const s16* d = w.d;
    if (st.mode == (u32)M_TRANSIENT)
        for (u32 i = 1; i < cuts.n; ++i) cuts.at[i] = refine_onset(d, w.stereo, frames, cuts.at[i]);
    else if (st.mode != (u32)M_LAZY)
        for (u32 i = 1; i < cuts.n; ++i) cuts.at[i] = snap(w, cuts.at[i]);
    for (u32 i = 1; i < cuts.n; ++i) if (cuts.at[i] < cuts.at[i - 1u]) cuts.at[i] = cuts.at[i - 1u];   // never before the one before (nor the region)
    slices_of(an, cuts, hi, slices);
    map_keys(slices, st.mode == (u32)M_LAZY ? (u32)MAP_ORDER : st.map, st.seed, st.mode == (u32)M_LAZY ? 1u : 0u, keymap);
    st.plan_lo = lo; st.plan_hi = hi;
    st.plan_ok = st.sig;                             // the keys hold this chop of this sample (until the view is left)
    st.nudge_ok = 0;                                 // a point moved before is the plan's no longer
    const u32 first = st.mode == (u32)M_LAZY ? 0u : 1u;
    if (st.pick < first || st.pick >= cuts.n) st.pick = cuts.n > first ? first : 0u;
}

// Writes the plan onto the 24 keys of the slot (LAZY: key 0 the whole sample), and the play mode for all unless KEEP.
static void apply(const Smp& w) {
    take_undo(w.slot);
    const u32 stereo = w.stereo;
    // LAZY with no tap yet: only the lowest key (the whole sample) is written; the others keep what they had
    const u32 last = (st.mode == (u32)M_LAZY && slices.n == 0u) ? 1u : (u32)KEYS;
    if (st.mode == (u32)M_LAZY && !st.lazy_k0_saved) {   // version 16: key 1 as it was, for a LAZY left with no tap
        const u32 at = rec_at(w.slot, 0);
        st.lazy_k0[0] = peek32(at + 4u * (u32)R_START); st.lazy_k0[1] = peek32(at + 4u * (u32)R_END); st.lazy_k0[2] = peek32(at + 4u * (u32)R_MODE);
        st.lazy_k0_pm = pm_slot1 == w.slot + 1u ? pm_state[0] : (u32)PM_KIT; st.lazy_k0_mark = pm_slot1 == w.slot + 1u ? pm_mark[0] : 0u;
        st.lazy_k0_saved = 1;
    }
    for (u32 k = 0; k < last; ++k) {
        u32 s = st.plan_lo, e = st.plan_hi;             // version 16: LAZY's key 1, the whole region
        const int i = keymap[k];
        if (i >= 0) { s = slices.start[i]; e = slices.end[i]; }
        const u32 qs = q31_of_frame(s, stereo);
        const u32 qe = q31_of_frame(e > s + 1u ? e - 1u : s + 1u, stereo);
        write_points(w.slot, k, qs, qe);
        if (st.play < 4u) set_play(w.slot, k, st.play);   // gate unless the owner asks otherwise; a hand-set mode stays
    }
    st.wrote = 1;
    keep_pending = 1;
    ++st.version;
    if ((st.logs & 0x100u) == 0u || cuts.n == 0u) {
        st.logs |= 0x100u;
        op1f_log(3, LOG_FILE, 20, "drumchop: drum %u chopped: %s, %u slice(s), map %s, play %u, %u frames %s",
                 w.slot + 1u, MODE_WORDS[st.mode], slices.n, MAP_WORDS[st.map], st.play, an->frames, stereo ? "stereo" : "mono");
    }
}

static void start_tail(const Smp& w, u32 from, u32 drop);
static void owe_tail(const Smp& w, u32 from);

// ---------------------------------------------------------------- the analysis, over frames
enum { BUDGET = 16384 };                              // frames read a frame: 64 KiB of a stereo sample, about 0.35 M cycles (sim-bfin)

static void analyse_begin(const Smp& w, u32 ms) {
    an->frames = w.frames;
    an->stereo = w.stereo;
    an->peaks = (w.frames + (u32)PEAK - 1u) / (u32)PEAK;
    if (an->peaks > (u32)PEAKS_MOST) an->peaks = (u32)PEAKS_MOST;
    an->hops = (w.frames + (u32)HOP - 1u) / (u32)HOP;
    if (an->hops > (u32)HOPS_MOST) an->hops = (u32)HOPS_MOST;
    an->ncands = 0;
    st.analyse_from = 0;
    st.prev = 0;
    st.last_nz = 0;
    st.limit = 0;
    st.analysed = w.frames;
    st.hash = 0;
    st.state = S_ANALYSE;
    st.began_ms = ms;
}

// The last frame of [from, to) where either channel is not 0, plus one; 0 when all are.
static u32 last_sound(const Smp& w, u32 from, u32 to) {
    // no branch on the layout inside the loop (see analyse_step): sh 1 stereo, 0 mono (the one channel read twice)
    const u32 sh = w.stereo ? 1u : 0u, step = 1u + sh;
    const s16* pl = w.d + (to << sh);
    const s16* pr = pl + sh;
    for (u32 f = to; f > from; --f) {
        pl -= step; pr -= step;
        if ((*pl | *pr) != 0) return f;
    }
    return 0;
}

static void analyse_some(const Smp& w, u32 ms) {
    u32 to = st.analyse_from + (u32)BUDGET;
    if (to > w.frames) to = w.frames;
    analyse_step(*an, w.d, st.analyse_from, to, st.prev);
    {   // the frames as the sound's file holds them: a word a stereo frame (left low), a halfword a mono one
        u32 h = st.hash;
        if (w.stereo) { const u32* p = (const u32*)(const void*)w.d; for (u32 f = st.analyse_from; f < to; ++f) h = (h << 5 | h >> 27) ^ p[f]; }
        else for (u32 f = st.analyse_from; f < to; ++f) h = (h << 5 | h >> 27) ^ (u32)(u16)w.d[f];
        st.hash = h;
    }
    const u32 nz = last_sound(w, st.analyse_from, to);
    if (nz > st.last_nz) st.last_nz = nz;
    st.analyse_from = to;
    if (to < w.frames) return;
    find_onsets(*an);
    // The sample's end. After a drop it is the frames the unit rendered (what the base says, until a sound is loaded
    // there). Otherwise the frames the unit counts for it, but for a sound loaded at its whole memory: the unit keeps a
    // drum sound's whole memory in its file (20 s less 4 frames), so after a restart what lay past a shorter sample
    // comes back as part of it. v4 clears that memory to silence before every keep, so there the last sound marks the
    // end (a kit that is shorter keeps its own length, silent end and all).
    const u32 dropped = dropped_of(w.slot);
    const u32 whole = cap_of(w.stereo) - 4u;
    st.limit = dropped ? (dropped < w.frames ? dropped : w.frames) : w.frames >= whole ? st.last_nz : w.frames;
    an->frames = st.limit;
    st.state = st.limit < 4410u ? S_EMPTY : S_READY;
    if (st.state == S_EMPTY) st.autochop = 0;
    if (st.msg == (u32)MS_ANALYSING || st.msg == (u32)MS_NO_SAMPLE || st.msg == (u32)MS_SHORT) st.msg = MS_NONE;
    st.done_at = ms;
    ++st.version;
    op1f_log(3, LOG_FILE, 30, "drumchop: drum %u analysed: %u frames %s, %u onsets, in %u ms; the sample ends at %u (%s); sum %08x",
             w.slot + 1u, w.frames, w.stereo ? "stereo" : "mono", an->ncands, ms - st.began_ms, st.limit,
             dropped ? "the drop's frames" : "its last sound", st.hash);
    // the memory past the sample's end, to its capacity, cleared before anything is kept (a kit's leftovers, a drop's
    // old tail): from the frames the unit counts for the sound, or the drop's end. Version 6: owed, not begun: a kit
    // loaded is left as the unit put it until drumchop writes (pay_tail)
    if (st.state == S_READY && st.tail_end == 0u) owe_tail(w, dropped ? st.limit : w.frames);
}

static void ov_forget();
static u32 cols_version;
static u32 sig_switched = 1;
// ---------------------------------------------------------------- the memory past the sample's end
// The drum sampler plays whatever its 20 s of memory hold between a key's points, and TE's knobs move a key's points
// anywhere in those 20 s. The unit's own drop renders the cut over the start of that memory and leaves the rest as it
// was, so the old sample's tail plays past a shorter cut (stock does the same, seen 2026-11-27); a load
// leaves what lay past a shorter kit. drumchop clears that memory to silence, a part each frame, before anything is
// kept (a keep writes the whole 20 s into the sound's file), and keeps every key's points inside the sample.
enum { TAIL_BUDGET = 65536 };                         // frames looked at a frame: 256 KiB of a stereo sample at most

// A sum of the sample's first 64 frames: a load writes from the start, so a clear stops at once if it changes.
static u32 head_sum(const Smp& w) {
    if (!w.d) return 0;
    u32 s = 0;
    const u32 n = w.stereo ? 128u : 64u;
    for (u32 i = 0; i < n; ++i) s = (s << 3 | s >> 29) ^ (u32)(u16)w.d[i];
    return s;
}

static void start_tail(const Smp& w, u32 from, u32 drop) {
    const u32 cap = cap_of(w.stereo);
    if (from >= cap) return;
    // memory cleared already for this very sample (a drop's clear, then its analysis): nothing to look at again
    if (!drop && st.clean_slot == w.slot + 1u && from >= st.clean_from && w.words == st.clean_words && st.dropped[w.slot] == st.clean_dropped) return;
    st.tail_at = from; st.tail_from = from; st.tail_end = cap; st.tail_slot = w.slot; st.tail_found = 0; st.tail_drop = drop;
    st.tail_words = w.words; st.tail_dropped = st.dropped[w.slot];
    st.tail_head = head_sum(w);
    tail_busy = 1;
}

// Version 6: a clear owed once the sample is analysed (the owner's rule, 2026-11-28: loading a kit must not change
// it). Nothing is cleared yet; no keep is asked while it is owed (tail_busy), and it is begun at the first frame in
// which drumchop has written the keys (keep_pending: a chop, a paste, a snap, an undo, a key brought back inside).
static void owe_tail(const Smp& w, u32 from) {
    if (from >= cap_of(w.stereo)) return;
    if (st.clean_slot == w.slot + 1u && from >= st.clean_from && w.words == st.clean_words && st.dropped[w.slot] == st.clean_dropped) return;
    st.owed = 1; st.owed_from = from; st.owed_slot = w.slot;
    tail_busy = 1;
}

// The owed clear let go: the sample it was owed for is not the slot's any more (a new sample, another slot).
static void forget_owed() {
    if (!st.owed) return;
    st.owed = 0;
    if (!st.tail_end) tail_busy = 0;
}

// The owed clear begun, once drumchop has written: from then on as version 4's (a part each frame, then the keep).
static void pay_tail(const Smp& w, u32 why) {
    if (!st.owed || !keep_pending || st.tail_end) return;
    st.owed = 0;
    if (why == (u32)W_OK && w.slot == st.owed_slot) start_tail(w, st.owed_from, 0);
    if (!st.tail_end) tail_busy = 0;
}

static void clear_tail(const Smp& w, u32 why) {
    if (!st.tail_end) return;
    const int located = why == (u32)W_OK || why == (u32)W_SHORT;    // a cut under 0.1 s is short, not gone: cleared too
    if (!located || w.slot != st.tail_slot || w.words != st.tail_words || st.dropped[w.slot] != st.tail_dropped || head_sum(w) != st.tail_head) {
        op1f_log(2, LOG_FILE, 81, "drumchop: drum %u's memory past %u left as it is: the sample changed while it was cleared", st.tail_slot + 1u, st.tail_at);
        st.tail_end = 0; tail_busy = 0; st.tail_drop = 0;
        return;
    }
    const u32 cap = cap_of(w.stereo);
#ifndef DC_HOST
    if (!span_ok((u32)(unsigned long)w.d, cap << (1u + w.stereo), RAM_LO, RAM_HI)) { st.tail_end = 0; tail_busy = 0; return; }
#endif
    u32 to = st.tail_at + (u32)TAIL_BUDGET;
    if (to > st.tail_end) to = st.tail_end;
    u32 found = 0;
    if (w.stereo) {                                   // a frame is one word: left and right
        volatile u32* p = (volatile u32*)(void*)w.d;
        for (u32 f = st.tail_at; f < to; ++f) if (p[f]) { p[f] = 0; ++found; }
    } else {
        volatile s16* p = (volatile s16*)(void*)w.d;
        for (u32 f = st.tail_at; f < to; ++f) if (p[f]) { p[f] = 0; ++found; }
    }
    st.tail_found += found;
    st.tail_at = to;
    if (to < st.tail_end) return;
    // version 11: the wave of the memory as it is now, made again once the clear is done (not at each part of it)
    if (st.tail_found) { ov_forget(); cols_version = 0; ++st.version; }
    if (st.tail_done_logs < 32u) {
        ++st.tail_done_logs;
        op1f_log(3, LOG_FILE, 80, "drumchop: drum %u's memory past the sample cleared to its 20 s: %u frames held sound%s",
                 st.tail_slot + 1u, st.tail_found, st.tail_drop ? " (after a drop: the sound's file is kept again)" : "");
    }
    if (st.tail_drop) { keep_pending = 1; keep_soon = 1; }
    st.clean_slot = st.tail_slot + 1u; st.clean_from = st.tail_from; st.clean_words = st.tail_words; st.clean_dropped = st.tail_dropped;
    st.tail_end = 0; st.tail_drop = 0;
    tail_busy = 0;
}

// ---------------------------------------------------------------- the page
static void* doc;
static u32 doc_tried;
enum { G_HK = 0, G_HS, G_HC, G_PMG, G_TN, G_MS, G_RI, G_RU, G_CL, G_CR, G_CM, G_CA, G_CB, G_PN, G_AB, G_DF, G_DR,
       G_P0, G_P1, G_P2, G_P3, G_Q0, G_Q1, G_Q2, G_Q3, G_S0, G_S1, G_S2, G_S3, G_IC, G_PCM, G_OV, G_PI, G_COUNT };
// tn and ms are text parts: once a text is set the part is a label, so each is shown and hidden through a group of
// its own (tnw, msw); hk, hs and hc hold their texts the same way
static const char* const GROUP[G_COUNT] = { "hk", "hs", "hc", "pmg", "tnw", "msw", "ri", "ru", "cl", "cr", "cm", "ca", "cb",
                                            "pn", "ab", "df", "dr", "p0", "p1", "p2", "p3", "q0", "q1", "q2", "q3",
                                            "s0", "s1", "s2", "s3", "ic", "pcm", "ov", "pi" };
static void* node[G_COUNT];
static void* needle_pan;
static void* needle_ab;
static u32 shown_bits;

static void show(u32 g, int on) {
    const u32 bit = 1u << g;
    if (!node[g]) return;
    if (!!(shown_bits & bit) == !!on && (st.logs & 0x80000000u)) return;
    op1f_show(node[g], on);
    if (on) shown_bits |= bit; else shown_bits &= ~bit;
}

static void text(const char* part, const char* t, unsigned align) {
    if (doc) op1f_text_set(doc, part, t, 0, align);
}

static inline u32 div10(u32 v) { return mulhi(v, 0xcccccccdu) >> 3; }   // v / 10, no library

static char* put_u(char* p, u32 v) {
    char b[12];
    int n = 0;
    do { const u32 q = div10(v); b[n++] = (char)('0' + (v - q * 10u)); v = q; } while (v && n < 11);
    while (n) *p++ = b[--n];
    *p = 0;
    return p;
}
static char* put_s(char* p, const char* s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char* put_signed(char* p, s32 v) { *p++ = v < 0 ? '-' : '+'; return put_u(p, (u32)(v < 0 ? -v : v)); }

// A needle of the pan dial turned to the pan word as TE's page turns it (version 11, read and held against TE's matrices
// on a running unit model): the angle in radians 5 p - 2.5 (p the pan word / 2^31 divided by 32767 / 32768, in TE's float
// arithmetic), in 1024ths cut to a whole number; its step of TE's own sine table (1,024 steps a turn, the unit's
// memory at TE_SINES, filled at its start) by x 2^20 / 2 pi; the cosine a quarter turn on; about the dial's middle
// (177723, 18789 in 1024ths of a pixel).
enum : u32 { TE_SINES = 0x08011684u };
static void turn_needle(void* part, u32 pan) {
    if (!part || !span_ok(TE_SINES, 4096u, SD_LO, SD_HI)) return;
    const fl p = te_norm(pan);
    const s32 ang = fl_trunc(fl_mul(fl_sub(fl_mul(0x40a00000u, p), 0x40200000u), 0x44800000u));   // (5 p - 2.5) x 1024
    // (ang x 166886) >> 20, as TE's 64-bit product: |ang| under 2^12, so the product fits 32 bits
    const s32 step = (ang * 166886) >> 20;
    const s32 sn = (s32)peek32(TE_SINES + 4u * ((u32)step & 1023u)), cs = (s32)peek32(TE_SINES + 4u * ((u32)(step + 256) & 1023u));
    const s32 cx = 177723, cy = 18789;
    const s32 e = cx + ((-cx * cs + cy * sn) >> 10);
    const s32 f = cy + ((-cx * sn - cy * cs) >> 10);
    const int m[9] = { (int)cs, (int)sn, 0, (int)-sn, (int)cs, 0, (int)e, (int)f, 1024 };
    op1f_move(part, m);
}

static void move_x(void* part, s32 x1024) {
    if (!part) return;
    const int m[9] = { 1024, 0, 0, 0, 1024, 0, (int)x1024, 0, 1024 };
    op1f_move(part, m);
}

// ---------------------------------------------------------------- the view's geometry
// Version 11: the KEY view's wave, the zooms' and the strip's are TE's own drum sampler page's, column for column
// (dc_core.h, "the drum sampler's key wave"): TE's view in its own float arithmetic, its 474 columns from x 3, each
// column's value from the sample's 64-frame blocks (or the frames themselves in a zoom), the key's gain, the smoothing,
// the bars both ways from the middle row. The strip: 264 columns from x 158, the left and right blocks mixed.
enum { PX0 = 3, PW = 475, TW = 474, LTOP = 40, LBOT = 125, RTOP = 130, RBOT = 215, MIDROW = 42, OVX = 158, OVW = 264,
       OVY = 18, BOX_TOP = 9, BOX_BOT = 29, OV_HALFWORDS = 27563 };
enum { TE_HALF = 43520, TE_HALF_MONO = 89600, MIDROW_MONO = 87, TE_OV_HALF = 10289 };   // half a panel's height (85 rows; mono 175) and the strip's, in 1024ths
static const u32 C_WAVE = OP1F_COLOUR(0x1e, 0x25, 0x2b),
                 C_LIGHT = OP1F_COLOUR(0xcd, 0xd0, 0xc2), C_SEAM = OP1F_COLOUR(0x00, 0x00, 0x00),
                 C_HEAD = OP1F_COLOUR(0xe5, 0x28, 0x17),
                 C_DIM_SHADE = 0x4249u,                  // a flat column in the grey outside the key: the wave 70 %, the grey 30 %
                 C_DIM_STRIP = 0x8c90u;                  // a flat column of the strip outside the key's box: the light 70 %, black

struct View { u32 v0, v1; u32 kin, kout; int xin, xout; u32 zoom; TeSpan sp; fl a, b; u32 ri_on, ro_on;
              s32 si, so;                     // version 12: the in's and the out's share of the view, 1024ths, not cut
              s32 fa0, fa1, fr0, fr1;         // version 12: the fade's ranges, attack [fa0, fa1) and release [fr0, fr1)
              s32 line_k; u32 fade;           // version 12: the attack as TE's line takes it, and the fade mode
              s32 cl, cr;                     // version 12: TE's grey outside the key: columns [0, cl) and [cr, 474)
              u32 wi, wo; };                  // version 12: the key's in and out words the view was made of (the strip's box)
static View view;
// Version 12: what the frame shows and what the picture will show. A change of the picture (a ruler moved, the grey,
// a part shown) is drawn by the unit at the next frame, while drumchop paints into this one: so a new view is set into
// the picture now (view_next) and painted from the next frame on (view), and each frame's wave and picture agree. TE's
// page draws both in one frame; drumchop 11 painted a new view a frame before its rulers moved (the ease into a zoom
// showed it: wave and rulers a step apart)
static View view_next;
static u32 next_pending, next_build, next_gain, next_frame;
static u32 fresh_up;   // version 15: the page's first frame (or another drum's): its view painted at once, nothing on the screen to agree with
static int same_view(const View& a, const View& b) {
    const u32* p = (const u32*)(const void*)&a;
    const u32* q = (const u32*)(const void*)&b;
    for (u32 i = 0; i < (u32)(sizeof(View) / 4u); ++i) if (p[i] != q[i]) return 0;
    return 1;
}
// Version 12: column x (3..476) lies in TE's grey outside the key (the KEY view and the zooms); the CHOP view's own rule
// as before (none here: its grey is its own)
static inline int out_of_key(int x) {
    if (st.chop) return 0;
    const int c = x - (int)PX0;
    return c < view.cl || c >= view.cr;
}
static s16 col_v[2][TW];                        // each column's value before the gain (a sample >> 5: 1024 full scale)
static u8 col_top[2][TW], col_bot[2][TW];       // each column's bar, rows from the panel's top, both inclusive
static u32 cols_gain = 1024u;                   // TE's gain factor the rows were made with (1024: 0 dB)
static s16 ov_v[OVW];
static u8 ov_top[OVW], ov_bot[OVW];

// x (in 1024ths of a pixel) of frame f in the view: TE's columns, x 3 + (f - sf) / step
static s32 x_of(const View& v, u32 f) {
    if ((s32)f <= v.sp.sf || v.sp.ef <= v.sp.sf) return (s32)(PX0 * 1024);
    const u32 span = (u32)(v.sp.ef - v.sp.sf);
    u32 d = (u32)((s32)f - v.sp.sf);
    if (d > span) d = span;
    const u32 px = udiv(d * (u32)TW, span);              // d x 474 fits 32 bits for d under 9 M frames
    const u32 frac = udiv((d * (u32)TW - px * span) << 10 >> 0, span);
    return (s32)(PX0 * 1024 + (px << 10) + (frac > 1023u ? 1023u : frac));
}

// The sample at memory frame f of channel ch, 0 outside the sound's memory
static inline s32 mem_at(const Smp& w, s32 f, u32 ch) {
    if (f < 0 || (u32)f >= cap_of(w.stereo)) return 0;
    return w.stereo ? w.d[((u32)f << 1) + (ch & 1u)] : w.d[f];
}
// TE's overview, halfword h (stereo: block h / 2, left then right; mono: block h): the block's first sample of the
// greatest size, from the memory as it is now (TE makes it when a sample loads; drumchop reads the frames, so a memory
// it cleared shows as silence)
// TE's overview kept as it is worked out (version 11: a view's columns read each block once while the sample stays;
// forgotten when the sample changes or drumchop clears its memory): 64 frames a block read once, both channels
static s16 ov_cache[OV_HALFWORDS];
static u32 ov_valid[(OV_HALFWORDS + 31) / 32];
static u32 ov_gen;                                   // version 12: counts each forgetting (the strip is kept until one)
static void ov_forget() { for (u32 i = 0; i < (u32)(OV_HALFWORDS + 31) / 32u; ++i) ov_valid[i] = 0; ++ov_gen; }
static s32 ov_half(const Smp& w, s32 h) {
    if (h < 0 || h >= (s32)OV_HALFWORDS) return 0;
    const u32 uh = (u32)h;
    if (ov_valid[uh >> 5] & (1u << (uh & 31u))) return ov_cache[uh];
    const u32 b = w.stereo ? uh >> 1 : uh;
    const u32 cap = cap_of(w.stereo);
    u32 f0 = b << 6, f1 = f0 + 64u;
    if (f1 > cap) f1 = cap;
    if (w.stereo) {
        s32 bl = 0, br = 0;
        if (f0 < cap) {
            // a frame a word (left low); the size of each half without a branch: |x|, 32768 taken as 32767
            const u32* p = (const u32*)(const void*)(w.d + (f0 << 1));
            s32 sl = 0, sr = 0;
            for (u32 f = f0; f < f1; ++f) {
                const u32 v = *p++;
                const s32 l = (s32)(s16)(v & 0xffffu), r = (s32)v >> 16;
                s32 al = (l ^ (l >> 31)) - (l >> 31), ar = (r ^ (r >> 31)) - (r >> 31);
                al -= al >> 15; ar -= ar >> 15;
                if (al > sl) { sl = al; bl = l; }
                if (ar > sr) { sr = ar; br = r; }
            }
        }
        const u32 hl = uh & ~1u;
        ov_cache[hl] = (s16)bl;
        if (hl + 1u < (u32)OV_HALFWORDS) ov_cache[hl + 1u] = (s16)br;
        ov_valid[hl >> 5] |= 3u << (hl & 31u);           // hl even: both bits in the one word
    } else {
        s32 best = 0;
        if (f0 < cap) { const s16* p = w.d + f0; for (u32 f = f0; f < f1; ++f, ++p) if (te_size(*p) > te_size(best)) best = *p; }
        ov_cache[uh] = (s16)best;
        ov_valid[uh >> 5] |= 1u << (uh & 31u);
    }
    return ov_cache[uh];
}

// The values of n columns over span s: mode 0 left, 1 right, 2 the strip (left and right mixed)
static void te_columns(const Smp& w, const TeSpan& s, u32 n, u32 mode, s16* out) {
    const s32 per = w.stereo ? 2 : 1;
    const s32 off = mode == 1u && w.stereo ? 1 : 0;
    if (mode == 2u || te_coarse(s)) {
        for (u32 i = 0; i < n; ++i) {
            const s32 h = per * fl_trunc(fl_scale2(te_x(s, i), -6)) + (mode == 2u ? 0 : off);
            if (mode == 2u) {
                // TE: each half >> 1, added with saturation, >> 5
                s32 m = (ov_half(w, h) >> 1) + (ov_half(w, h + 1) >> 1);
                m = m > 32767 ? 32767 : m < -32768 ? -32768 : m;
                out[i] = (s16)(m >> 5);
            } else out[i] = (s16)(ov_half(w, h) >> 5);
        }
        return;
    }
    s32 cnt = fl_trunc(s.step);
    if (cnt < 1) cnt = 1;
    const u32 ch = (u32)off;
    for (u32 i = 0; i < n; ++i) {
        const s32 f = fl_trunc(te_x(s, i));
        s32 best = 0;
        for (s32 j = 0; j < cnt; ++j) { const s32 x = mem_at(w, f + j, ch); if (te_size(x) > te_size(best)) best = x; }
        out[i] = (s16)(best >> 5);
    }
}

// Version 12: a stereo sound's columns of TE's overview (the KEY view) for both channels in one pass: one block a
// column, its place worked out once for both halves
static void te_columns_coarse_lr(const Smp& w, const TeSpan& s, u32 n, s16* outl, s16* outr) {
    for (u32 i = 0; i < n; ++i) {
        const s32 h = 2 * fl_trunc(fl_scale2(te_x(s, i), -6));
        outl[i] = (s16)(ov_half(w, h) >> 5);
        outr[i] = (s16)(ov_half(w, h + 1) >> 5);
    }
}
// Version 12: a stereo sound's columns of the frames themselves (a zoom, the ease into one) for both channels in one
// pass, as te_columns finds each: the first frame of greatest saturated size over the column's frames, a channel apart;
// the column's place worked out once for both, and the frames read a word at a time
static void te_columns_lr(const Smp& w, const TeSpan& s, u32 n, s16* outl, s16* outr) {
    s32 cnt = fl_trunc(s.step);
    if (cnt < 1) cnt = 1;
    const s32 cap = (s32)cap_of(1u);
    const u32* p = (const u32*)(const void*)w.d;
    for (u32 i = 0; i < n; ++i) {
        const s32 f = fl_trunc(te_x(s, i));
        s32 bl = 0, br = 0, sl = 0, sr = 0;
        const s32 j0 = f < 0 ? -f : 0, j1 = f + cnt > cap ? cap - f : cnt;   // frames outside the memory read as 0
        for (s32 j = j0; j < j1; ++j) {
            const u32 v = p[f + j];
            const s32 l = (s32)(s16)(v & 0xffffu), r = (s32)v >> 16;
            s32 al = (l ^ (l >> 31)) - (l >> 31), ar = (r ^ (r >> 31)) - (r >> 31);
            al -= al >> 15; ar -= ar >> 15;
            if (al > sl) { sl = al; bl = l; }
            if (ar > sr) { sr = ar; br = r; }
        }
        outl[i] = (s16)(bl >> 5); outr[i] = (s16)(br >> 5);
    }
}

// Each column's bar from its value and the gain: the KEY view's smoothed both ways, a zoom's from the middle to the
// value (version 10's gain turn remakes only this, from the kept values)
static void rows_of_values() {
    const u32 k = cols_gain;
    const u32 mono = an && !an->stereo;                  // a mono sound: one panel from row 40 to 215 (TE's page)
    const s32 mid = mono ? (s32)MIDROW_MONO : (s32)MIDROW, half = mono ? (s32)TE_HALF_MONO : (s32)TE_HALF, most = mono ? 175 : 85;
    for (u32 ch = 0; ch < (mono ? 1u : 2u); ++ch) {
        s32 sm = 0;
        for (u32 c = 0; c < (u32)TW; ++c) {
            const s32 v = te_scaled(col_v[ch][c], k);
            s32 top, bot;
            if (view.zoom) {
                const s32 a = (v * half >> 10) >> 10;
                top = a > 0 ? mid - a : mid; bot = a > 0 ? mid : mid - a;
            } else {
                sm = te_smooth(sm, v);
                const s32 a = (sm * half >> 10) >> 10;
                top = mid - a; bot = mid + a;
            }
            col_top[ch][c] = (u8)clampi(top, 0, most); col_bot[ch][c] = (u8)clampi(bot, 0, most);
        }
    }
}

static void build_columns(const Smp& w) {
    const u32 n = (u32)TW;
#ifndef DC_HOST
    if (!span_ok((u32)(unsigned long)w.d, cap_of(w.stereo) << (1u + w.stereo), RAM_LO, RAM_HI)) {
        for (u32 ch = 0; ch < 2u; ++ch) for (u32 c = 0; c < n; ++c) col_v[ch][c] = 0;
        for (u32 c = 0; c < (u32)OVW; ++c) ov_v[c] = 0;
        rows_of_values();
        return;
    }
#endif
    if (w.stereo && !te_coarse(view.sp)) te_columns_lr(w, view.sp, n, col_v[0], col_v[1]);   // version 12: one pass
    else if (w.stereo) te_columns_coarse_lr(w, view.sp, n, col_v[0], col_v[1]);
    else { te_columns(w, view.sp, n, 0, col_v[0]); te_columns(w, view.sp, n, 1, col_v[1]); }
    rows_of_values();
    // the strip: the whole capacity over 264 columns (as TE's: a sample shorter than 20 s ends before the strip does);
    // version 12: made again only when the sample (or what drumchop cleared of its memory) changed, not with the view
    static u32 strip_sig = 0, strip_gen = 0xffffffffu, strip_stereo = 2u;
    if (strip_sig == st.sig && strip_gen == ov_gen && strip_stereo == w.stereo && st.sig) return;
    strip_sig = st.sig; strip_gen = ov_gen; strip_stereo = w.stereo;
    TeSpan whole;
    te_span(0u, (fl)FL_ONE, cap_of(w.stereo), (u32)OVW, whole);
    te_columns(w, whole, (u32)OVW, 2, ov_v);
    s32 sm = 0;
    for (u32 c = 0; c < (u32)OVW; ++c) {
        sm = te_smooth(sm, ov_v[c]);
        const s32 a = (sm * (s32)TE_OV_HALF >> 10) >> 10;
        ov_top[c] = (u8)(OVY - a); ov_bot[c] = (u8)(OVY + a);
    }
}

// ---------------------------------------------------------------- painting

static u32 dark_on;                                      // version 16: the option DARK MODE, read at each frame

// Version 12: a column of pixels written straight into the frame's canvas (480 columns of 256 pixels, the column of
// x = 479 first, as canvas_at reads it): the base's op1f_paint_box writes the same words, one call each; the panels'
// thousand columns a picture cost more in calls than in pixels. Cut to the screen as the base cuts.
static inline void paint_col(void* cv, int x, int y, int h, u32 colour) {
#ifdef DC_HOST
    op1f_paint_box(cv, x, y, 1, h, colour);
#else
    if (x < 0 || x > 479 || h <= 0) return;
    if (y < 0) { h += y; y = 0; }
    if (y + h > 224) h = 224 - y;
    if (h <= 0) return;
    volatile u16* at = (volatile u16*)cv + (u32)y + ((479u - (u32)x) << 8);
    const u16 c = (u16)colour;
    // version 16: two pixels a store (a column's rows lie one after another): half the stores for the same pixels
    int i = 0;
    if ((u32)at & 2u) at[i++] = c;
    volatile u32* w = (volatile u32*)(at + i);
    const u32 cc = (u32)c | ((u32)c << 16);
    for (; i + 1 < h; i += 2) *w++ = cc;
    if (i < h) at[i] = c;
#endif
}

static void bar(void* cv, int x, int y0, int y1, int top, unsigned colour) {
    (void)top;                                   // version 11: TE's wave covers the L and R letters, as the unit's page
    if (y1 > y0) paint_col(cv, x, y0, y1 - y0, colour);
}

// The canvas's pixel at (x, y): the frame's buffer, 480 columns of 256 pixels, the column of x = 479 first (the base's
// paint unit says so); the page check's canvas is rows of 480
static inline u32 canvas_at(void* cv, int x, int y) {
#ifdef DC_HOST
    return host_canvas_at(cv, x, y);
#else
    return ((const volatile u16*)cv)[(u32)y + ((479u - (u32)x) << 8)];
#endif
}
// TE draws the L and R letters, the panels' round corners and the rulers over its wave; drumchop's wave is painted
// after the picture, so there it reads what the picture put on the canvas. A pixel of the ground gets the wave. A
// pixel that a letter, corner or ruler covers (wholly or at its edge) has colour p = c over the ground at a coverage
// the picture's drawing chose, in 256ths, each RGB565 channel cut down: the coverages that give p in every channel are
// found, and c is drawn over the wave at their middle (what TE's own drawing gives, held against its page in the
// stock page pixel for pixel).
static const u32 C_SHADE = OP1F_COLOUR(0xa2, 0xa4, 0xa6), C_RIN = OP1F_COLOUR(0x8a, 0x65, 0x3c),
                 C_ROUT = OP1F_COLOUR(0x5b, 0x66, 0x70);
static u32 recompose_work(u32 p, u32 bg, u32 c, u32 w);
static u32 recompose_work8(u32 p, u32 bg, u32 c, u32 w);
static u32 recompose(u32 p, u32 bg, u32 c, u32 w) {     // a few hundred pixels a frame, most of them alike: kept
    if (p == c) return c;                                // wholly covered
    static u32 in_[64][2], out_[64];
    const u32 a = p << 16 | bg, b = c << 16 | w;
    const u32 i = (a * 0x9e3779b1u ^ b * 0x85ebca6bu) >> 26;
    if (in_[i][0] == a && in_[i][1] == b && (a | b)) return out_[i];
    const u32 v = recompose_work(p, bg, c, w);
    in_[i][0] = a; in_[i][1] = b; out_[i] = v;
    return v;
}
// Version 12: TE's own blend of a colour over the canvas (its anti-aliased filler, 0x8fc39b38): the alpha in 32nds, the
// colours split into 0x07e0f81f, bg + ((c - bg) x a >> 5) in 32-bit words, then joined again
static inline u32 te_split(u32 c) { return (c | c << 16) & 0x07e0f81fu; }
static inline u32 te_blend(u32 c, u32 bg, u32 a) {
    const u32 b = te_split(bg), r = (b + (((te_split(c) - b) * a) >> 5)) & 0x07e0f81fu;
    return (r | r >> 16) & 0xffffu;
}
static u32 recompose_work(u32 p, u32 bg, u32 c, u32 w) {
    // the alphas (of 32) at which c over bg gives p, as TE's filler blends; c over w at their middle
    u32 lo = 33u, hi = 0u;
    for (u32 a = 0; a <= 32u; ++a) if (te_blend(c, bg, a) == p) { if (lo > 32u) lo = a; hi = a; }
    if (lo <= 32u) return te_blend(c, w, (lo + hi) >> 1);
    return recompose_work8(p, bg, c, w);                 // none: version 11's 256ths
}
static u32 recompose_work8(u32 p, u32 bg, u32 c, u32 w) {
    static const u8 SH[3] = { 11, 5, 0 }, MASK[3] = { 31, 63, 31 };
    s32 lo = 0, hi = 256;
    for (u32 k = 0; k < 3u; ++k) {
        const s32 P = (s32)((p >> SH[k]) & MASK[k]), B = (s32)((bg >> SH[k]) & MASK[k]), C = (s32)((c >> SH[k]) & MASK[k]);
        if (C == B) continue;
        // (B x 256 + (C - B) a) >> 8 == P
        s32 a0, a1;
        if (C < B) {
            const u32 d = (u32)(B - C);
            const s32 n0 = B * 256 - P * 256 - 255, n1 = B * 256 - P * 256;
            a0 = n0 <= 0 ? 0 : (s32)udiv((u32)n0 + d - 1u, d);
            a1 = n1 < 0 ? -1 : (s32)udiv((u32)n1, d);
        } else {
            const u32 d = (u32)(C - B);
            const s32 n0 = P * 256 - B * 256, n1 = P * 256 + 255 - B * 256;
            a0 = n0 <= 0 ? 0 : (s32)udiv((u32)n0 + d - 1u, d);
            a1 = n1 < 0 ? -1 : (s32)udiv((u32)n1, d);
        }
        if (a0 > lo) lo = a0;
        if (a1 < hi) hi = a1;
    }
    if (p == c) return c;                                // wholly covered
    if (lo > hi) return p;                               // nothing of c over the ground gives p: leave it
    const u32 a = (u32)((lo + hi) >> 1);
    u32 out = 0;
    for (u32 k = 0; k < 3u; ++k) {
        const u32 C = (c >> SH[k]) & MASK[k], W = (w >> SH[k]) & MASK[k];
        out |= ((C * a + W * (256u - a)) >> 8) << SH[k];
    }
    return out;
}
static u32 recompose_cover(u32 w, u32 a) {             // black at cover a (256ths) over w
    return (((w >> 11 & 31u) * (256u - a)) >> 8) << 11 | (((w >> 5 & 63u) * (256u - a)) >> 8) << 5 | (((w & 31u) * (256u - a)) >> 8);
}
static void bar_under(void* cv, int x, int y0, int y1, u32 colour, u32 bg, u32 over, int top) {
    int run = -1;                                        // pixels of one colour painted a run at a time
    u32 run_c = 0;
    for (int y = y0; y < y1; ++y) {
        u32 p = canvas_at(cv, x, y);
        if (y == top && p == C_SEAM) p = bg;             // the row above the picture's panel: TE's wave reaches it
        const int keep = p == over;                      // wholly under the letter, corner or ruler: nothing to paint
        const u32 c = keep ? 0u : p == bg ? colour : recompose(p, bg, over, colour);
        if (run >= 0 && (keep || c != run_c)) { paint_col(cv, x, run, y - run, run_c); run = -1; }
        if (!keep && run < 0) { run = y; run_c = c; }
    }
    if (run >= 0) paint_col(cv, x, run, y1 - run, run_c);
}

// Version 12: the last row of column c (0..473) of a panel that TE's fade greys (top when none: no fade, or the CHOP view)
static inline s32 fade_row(u32 c, s32 top, s32 bot) {
    if (st.chop || (view.fa1 <= view.fa0 && view.fr1 <= view.fr0)) return top;
    return fade_split(c, view.fa0, view.fa1, view.fr0, view.fr1, top, bot);
}
// A pixel of the picture over the light ground (a letter's, a corner's or a ruler's edge, or the ground itself) made the
// same over TE's grey: the cover found from the pixel, then the colour over the grey at it
static inline u32 over_grey(u32 p, u32 over) {
    if (p == C_LIGHT) return C_SHADE;
    if (p == over) return over;
    return recompose(p, C_LIGHT, over, C_SHADE);
}
// Version 12: the rulers' columns and the picture's pixel of each at its panel's second row (the ruler over the ground,
// alike all the way down), read before anything is painted in the frame
enum { RCOLS = 6 };
static int rul_x[RCOLS], rul_n;
static u32 rul_over[RCOLS], rul_p0[2][RCOLS], rul_ps[RCOLS];
static void rulers_read(void* cv, u32 mono) {
    const int rin0 = (view.xin >> 10) - 1, rout0 = (view.xout >> 10) - 1;
    rul_n = 0;
    for (int k = 0; k < 3; ++k) {
        if (view.ri_on && rin0 + k >= (int)PX0 && rin0 + k <= 476) { rul_x[rul_n] = rin0 + k; rul_over[rul_n++] = C_RIN; }
        if (view.ro_on && rout0 + k >= (int)PX0 && rout0 + k <= 476) { rul_x[rul_n] = rout0 + k; rul_over[rul_n++] = C_ROUT; }
    }
    for (u32 ch = 0; ch < (mono ? 1u : 2u); ++ch)
        for (int n = 0; n < rul_n; ++n) rul_p0[ch][n] = canvas_at(cv, rul_x[n], (ch ? RTOP : LTOP) + 1);
    // version 12: and over the black between the panels (stereo): a second reading of the same edge's alpha
    for (int n = 0; n < rul_n; ++n) rul_ps[n] = mono ? 0xffffffffu : canvas_at(cv, rul_x[n], 127);
}
// A ruler's edge pixel over the wave (or anything): the alphas at which the ruler over its ground gives the picture's
// pixel, narrowed by the same edge over the black between the panels; the ruler over w at their middle
static u32 ruler_over(int x, u32 ch, u32 bg, u32 over, u32 w) {
    int n = 0;
    while (n < rul_n && rul_x[n] != x) ++n;
    const u32 p0 = n < rul_n ? rul_p0[ch][n] : C_LIGHT, ps = n < rul_n ? rul_ps[n] : 0xffffffffu;
    if (p0 == over) return over;
    if (p0 == bg) return w;
    u32 lo = 33u, hi = 0u;
    for (u32 a = 0; a <= 32u; ++a)
        if (te_blend(over, bg, a) == p0 && (ps > 0xffffu || te_blend(over, 0u, a) == ps)) { if (lo > 32u) lo = a; hi = a; }
    if (lo <= 32u) return te_blend(over, w, (lo + hi) >> 1);
    return recompose(p0, bg, over, w);
}
// Version 12: a ruler's head (the picture's rect at rows 35..39 and 215..219, which TE's page draws over the panel's
// first row, 40, and the right panel's last, 215) over the wave where the wave reaches that row
static void head_over(void* cv, int x, int y, u32 bg, u32 colour) {
    const u32 p = canvas_at(cv, x, y);
    if (p == bg) { paint_col(cv, x, y, 1, colour); return; }
    const int din = x - (view.xin >> 10), dout = x - (view.xout >> 10);
    const u32 over = (din < 0 ? -din : din) <= (dout < 0 ? -dout : dout) ? C_RIN : C_ROUT;
    paint_col(cv, x, y, 1, p == over ? over : recompose(p, bg, over, colour));
}
static u32 ruler_p0(u32 ch, int x) { for (int n = 0; n < rul_n; ++n) if (rul_x[n] == x) return rul_p0[ch][n]; return C_LIGHT; }
// Version 12: TE's fade shade: the rows of each column from the panel's top + 1 down to the split greyed, under the wave
// (the wave's rows are left as painted), the picture's letters, corners and rulers over the grey as over the light
static void paint_fade(void* cv, u32 mono) {
    if (st.chop || (view.fa1 <= view.fa0 && view.fr1 <= view.fr0)) return;
    const int rin0 = (view.xin >> 10) - 1, rout0 = (view.xout >> 10) - 1;
    for (u32 c = 0; c < (u32)TW; ++c) {
        const int x = (int)PX0 + (int)c;
        const int on_in = view.ri_on && x >= rin0 && x <= rin0 + 2, on_out = view.ro_on && x >= rout0 && x <= rout0 + 2;
        const int shaded = out_of_key(x);
        if (shaded && !on_in && !on_out) continue;           // outside the key: grey already
        const u32 over = on_in ? C_RIN : on_out ? C_ROUT : C_SEAM;
        for (u32 ch = 0; ch < (mono ? 1u : 2u); ++ch) {
            const s32 top = ch ? RTOP : LTOP, pb = top + (mono ? 175 : 85);
            const s32 split = fade_row(c, top, pb);
            if (split <= top) continue;
            const s32 y0 = top + col_top[ch][c], y1 = top + col_bot[ch][c] + 1;   // the wave's rows [y0, y1)
            const int edge = x <= 18 || x >= 471;
            const u32 p0 = (on_in || on_out) ? ruler_p0(ch, x) : 0u;
            for (s32 y = top + 1; y <= split; ) {
                if (y >= y0 && y < y1) { y = y1; continue; }
                const s32 end = y < y0 && y0 <= split + 1 ? y0 : split + 1;   // a run of ground rows
                if (on_in || on_out) { paint_col(cv, x, y, end - y, shaded ? p0 : over_grey(p0, over)); y = end; continue; }
                if (!edge) { paint_col(cv, x, y, end - y, C_SHADE); y = end; continue; }
                for (; y < end; ++y) {                       // the letters' and corners' rows: each pixel as it is
                    const u32 p = (y < top + 19 || y > pb - 4) ? canvas_at(cv, x, y) : C_LIGHT;
                    paint_col(cv, x, y, 1, over_grey(p, over));
                }
            }
        }
    }
}
// Version 12: TE's fade line, while shift is held: one per range and panel, through TE's own line (0x11a0a29c: two points
// in 1024ths of a pixel, the half width, the colour; drawn where the page draws), from the in at the panel's bottom to the
// attack's end at its top (the release: from its start at the top to the out at the bottom). TE draws it under the
// picture: the rulers' columns are made again over it (the ground or wave under each ruler first, the line, then the
// ruler over what the line left).
#ifdef DC_HOST
void host_line(const s32* p1, const s32* p2, s32 half, u32 colour);
#endif
typedef void (*LineFn)(u32 unused, const s32* p1, const s32* p2, s32 half, const u32* colour);
static const u32 TE_LINE = 0x11a0a29cu, TE_LINE_COLOUR = 0xff70665bu;
static void te_line(s32 x1, s32 y1, s32 x2, s32 y2) {
    const s32 p1[2] = { x1, y1 }, p2[2] = { x2, y2 };
    static const u32 colour = TE_LINE_COLOUR;
#ifdef DC_HOST
    host_line(p1, p2, 1024, colour);
#else
    ((LineFn)TE_LINE)(0u, p1, p2, 1024, &colour);
#endif
}
static inline s32 x474(s32 i) { return 474 * i + (i >> 1); }   // (i x 485888) >> 10: i x 474.5, cut down
static void paint_fade_line(void* cv, u32 mono) {
    // TE draws the line by the fade mode alone: at ATTACK 0 too (then upright, over the in ruler and half a pixel past it)
    const u32 att = view.fade == 0u || view.fade == 2u, rel = view.fade == 1u || view.fade == 2u;
    if (st.chop || (!att && !rel)) return;
    const s32 xi = x474(view.si) + 3072, xo = x474(view.so) + 3072;
    const u32 span = view.so > view.si ? (u32)(view.so - view.si) : 0u;
    const s32 m = (s32)((span * (u32)(view.line_k < 0 ? 0 : view.line_k)) >> 10), len = x474(m);
    // the rulers' columns: where the line may reach one (within 3 px of it), their ground or wave put back under them
    // first, the picture's pixel kept to lay over the line after; the rest of each column is left as it is
    enum { RROWS = 178 };
    static u32 keep_px[RCOLS][RROWS];
    static u8 near_px[RCOLS][RROWS];
    const int nc = rul_n;
    for (u32 ch = 0; ch < (mono ? 1u : 2u); ++ch) {
        const s32 top = ch ? RTOP : LTOP, pb = top + (mono ? 175 : 85), h = pb - top;
        const s32 t1024 = top << 10, b1024 = pb << 10;
        for (int n = 0; n < nc; ++n) {
            const int x = rul_x[n];
            const u32 c = (u32)(x - (int)PX0);
            const int shaded = out_of_key(x);
            const s32 split = fade_row(c, top, pb), y0 = top + col_top[ch][c], y1 = top + col_bot[ch][c] + 1;
            const u32 wave = col_top[ch][c] == col_bot[ch][c] && shaded ? C_DIM_SHADE : C_WAVE;
            const s32 mid = (x << 10) + 512;
            const int core = rul_p0[ch][n] == rul_over[n];                  // the ruler's whole column: no ground to put back
            // the rows (from the bottom, 0 .. h) where a line's middle lies within 3 px of this column's: its x moves
            // len over h rows, so they are an interval, found by two divisions (all or none for an upright line)
            u32 lo = 0xffffffffu, hi = 0;
            for (int k = 0; k < 2; ++k) {
                if (k == 0 ? !att : !rel) continue;
                const s32 x0 = k == 0 ? xi : xo, sign = k == 0 ? 1 : -1;        // the line's x at the bottom row
                // x(r) = x0 + sign x len x r / h, r = bottom - y; |x(r) - mid| < 3072
                const s32 d = mid - x0;                                         // the distance at the bottom
                if (len == 0) { if (d > -3072 && d < 3072) { lo = 0; hi = (u32)h; } continue; }
                // sign x len x r / h in (d - 3072, d + 3072)
                const s32 e0 = sign > 0 ? d - 3072 : -(d + 3072), e1 = sign > 0 ? d + 3072 : -(d - 3072);   // len r / h in (e0, e1)
                if (e1 <= 0) continue;
                const u32 r0 = e0 < 0 ? 0u : udiv((u32)e0 * (u32)h, (u32)len), r1 = udiv((u32)e1 * (u32)h + (u32)len - 1u, (u32)len);
                if (r0 > (u32)h) continue;
                if (r0 < lo) lo = r0;
                if ((r1 > (u32)h ? (u32)h : r1) > hi) hi = r1 > (u32)h ? (u32)h : r1;
            }
            for (s32 y = top; y <= pb + 1; ++y) near_px[n][y - top] = 0;
            if (lo > hi) continue;
            // rows pb - hi .. pb - lo, and the seams next to them (one row past each end of the line)
            const s32 ya = pb - (s32)hi - 1 < top ? top : pb - (s32)hi - 1, yb = pb - (s32)lo + 1 > pb + 1 ? pb + 1 : pb - (s32)lo + 1;
            s32 run = -1; u32 run_c = 0;
            for (s32 y = ya; y <= yb; ++y) {
                const int seam_row = y == top || y == pb + 1;
                near_px[n][y - top] = 1;
                if (core && !seam_row) {                            // the ruler's whole: put back over the line after
                    if (run >= 0) { paint_col(cv, x, run, y - run, run_c); run = -1; }
                    continue;
                }
                if (seam_row) keep_px[n][y - top] = canvas_at(cv, x, y);
                const u32 g = seam_row ? C_SEAM : (y >= y0 && y < y1) ? wave : (shaded || y <= split) ? C_SHADE : C_LIGHT;
                if (run >= 0 && g != run_c) { paint_col(cv, x, run, y - run, run_c); run = -1; }
                if (run < 0) { run = y; run_c = g; }
            }
            if (run >= 0) paint_col(cv, x, run, yb + 1 - run, run_c);
            continue;
            if (run >= 0) paint_col(cv, x, run, pb + 2 - run, run_c);
        }
        // the rulers' heads (the picture's rects over the panel's first row, and the right panel's last) where a line
        // ends under them: kept, to lay over the line after, as TE's picture lies over its line
        enum { HEADS = 32 };
        s32 hx[HEADS], hy[HEADS]; u32 hp[HEADS]; int hn = 0;
        for (int k = 0; k < 2; ++k) {
            if (k == 0 ? !att : !rel) continue;
            const s32 xt = k == 0 ? xi + len : xo - len;                       // the line's end at the top row
            const s32 xb = k == 0 ? xi : xo;                                   // and at the bottom
            for (int e = 0; e < 2; ++e) {
                const s32 y = e == 0 ? top : pb;
                if (e == 1 && !(ch || mono)) continue;                         // the left panel's last row has no head
                const s32 xm = (e == 0 ? xt : xb) >> 10;
                for (s32 x = xm - 3; x <= xm + 3 && hn < HEADS; ++x) {
                    if (x < (s32)PX0 || x > 476) continue;
                    int on_rul = 0;
                    for (int n = 0; n < nc; ++n) if (rul_x[n] == x) on_rul = 1;
                    if (on_rul) continue;                                       // the rulers' columns are made again below
                    const u32 p = canvas_at(cv, x, y);
                    if (p != C_RIN && p != C_ROUT) continue;                    // only the heads' whole pixels
                    hx[hn] = x; hy[hn] = y; hp[hn] = p; ++hn;
                }
            }
        }
        if (att) te_line(xi, b1024, xi + len, t1024);
        if (rel) te_line(xo - len, t1024, xo, b1024);
        for (int k = 0; k < hn; ++k) paint_col(cv, hx[k], hy[k], 1, hp[k]);
        for (int n = 0; n < nc; ++n) {
            const int x = rul_x[n];
            const u32 over = rul_over[n];
            const u32 base = rul_p0[ch][n];                   // the ruler over the light (or the grey outside the key)
            const int shaded = out_of_key(x);
            s32 run = -1; u32 run_c = 0;
            for (s32 y = top; y <= pb + 1; ++y) {
                const int near = near_px[n][y - top];
                u32 out = 0;
                if (near) {
                    const u32 now = canvas_at(cv, x, y);
                    const int seam = y == top || y == pb + 1;
                    const u32 was = keep_px[n][y - top];
                    const u32 pic = seam ? was : base, bg = seam ? C_SEAM : shaded ? C_SHADE : C_LIGHT;
                    out = pic == over ? over : pic == bg ? now : recompose(pic, bg, over, now);
                }
                if (run >= 0 && (!near || out != run_c)) { paint_col(cv, x, run, y - run, run_c); run = -1; }
                if (near && run < 0) { run = y; run_c = out; }
            }
            if (run >= 0) paint_col(cv, x, run, pb + 2 - run, run_c);
        }
    }
}

// Version 16: the columns dark mode reads whole (a ruler and the column before it, TE's fade, the panel's two edge
// columns); every other column of a panel it paints from what it knows, so there the light wave is not painted first.
static inline int dark_reads(int x, u32 c, s32 top, s32 pb) {
    const int xin = view.xin >> 10, xout = view.xout >> 10;
    return (view.ri_on && x >= xin - 2 && x <= xin + 1) || (view.ro_on && x >= xout - 2 && x <= xout + 1)
        || fade_row(c, top, pb) > top || x == (int)PX0 || x == 476;
}
static void paint_panels(void* cv, u32 shift) {
    const int rin0 = (view.xin >> 10) - 1, rout0 = (view.xout >> 10) - 1;   // the rulers' columns (x - 1 .. x + 1)
    const u32 mono = !an->stereo;
    if (mono) {
        // one panel: the rows between the picture's two panels (and their round corners there) as a row of the panel
        // with no corner, the rulers and the grey in it
        for (int x = (int)PX0; x <= 477; ++x) {
            const int edge = x < 9 || x > 470;
            const u32 p = canvas_at(cv, x, 100);
            paint_col(cv, x, edge ? 120 : 126, edge ? 16 : 5, p);
        }
    }
    // TE's panels end at x 476: the picture's panels' last column is black on its page
    paint_col(cv, 477, LTOP, RBOT + 1 - LTOP, C_SEAM);
    const int ri = (int)view.ri_on, ro = (int)view.ro_on;   // the rulers shown (version 12: as TE shows them)
    rulers_read(cv, mono);
    for (u32 c = 0; c < (u32)TW; ++c) {
        const int x = (int)PX0 + (int)c;
        const int on_in = ri && x >= rin0 && x <= rin0 + 2, on_out = ro && x >= rout0 && x <= rout0 + 2;
        const int shaded = out_of_key(x);
        const int under = x <= 18 || x >= 471 || on_in || on_out;   // the letters, round corners and rulers lie over the wave
        const u32 over = on_in ? C_RIN : on_out ? C_ROUT : C_SEAM;
        // version 12: within a ruler's head (its rects from x - 10 to x + 10 of its middle, as the picture draws them)
        const int view_heads = (ri && x >= (view.xin >> 10) - 11 && x <= (view.xin >> 10) + 11) || (ro && x >= (view.xout >> 10) - 11 && x <= (view.xout >> 10) + 11);
        for (u32 ch = 0; ch < (mono ? 1u : 2u); ++ch) {
            const int top = ch ? RTOP : LTOP;
            const int y0 = top + col_top[ch][c], y1 = top + col_bot[ch][c] + 1;
            const u32 colour = col_top[ch][c] == col_bot[ch][c] && shaded ? C_DIM_SHADE : C_WAVE;   // TE: a flat column, one row
            const u32 bg = shaded ? C_SHADE : C_LIGHT;
            if (on_in || on_out) {
                // a ruler's column is alike from the panel's second row down (the picture has no wave): read once
                if (y0 == top) {                             // version 12: the panel's first row: the ruler over the black seam
                    const u32 pt = canvas_at(cv, x, top);
                    paint_col(cv, x, top, 1, pt == over ? over : pt == C_SEAM ? colour : recompose(pt, C_SEAM, over, colour));
                }
                const int r0 = y0 > top ? y0 : top + 1;
                if (y1 > r0) {
                    const u32 p0 = canvas_at(cv, x, top + 1);
                    if (p0 != over) paint_col(cv, x, r0, y1 - r0, ruler_over(x, ch, bg, over, colour));
                }
            }
            else if (under) {
                // the letters (and mono's mark) and the round corners lie in the panel's top 19 rows and bottom 4:
                // only there is the canvas read
                const int pb = top + (mono ? 175 : 85), a = top + 19, b = pb - 4;
                if (y0 < a) bar_under(cv, x, y0, y1 < a ? y1 : a, colour, bg, over, top);
                const int m0 = y0 > a ? y0 : a, m1 = y1 < b ? y1 : b;
                if (m1 > m0) paint_col(cv, x, m0, m1 - m0, colour);
                if (y1 > b) bar_under(cv, x, y0 > b ? y0 : b, y1, colour, bg, over, top);
            }
            else if (y1 > y0) {
                // version 12: the rulers' heads stay over the wave in the panel's first row (and the right panel's last)
                const int pb = top + (mono ? 175 : 85);
                const int h0 = y0 == top && view_heads ? top + 1 : y0, h1 = y1 > pb && (ch || mono) && view_heads ? pb : y1;
                if (h0 != y0) head_over(cv, x, top, C_SEAM, colour);
                if (h1 > h0 && (!dark_on || dark_reads(x, c, top, pb))) paint_col(cv, x, h0, h1 - h0, colour);   // version 16: else dark paints them
                if (h1 != y1) head_over(cv, x, pb, bg, colour);
            }
            // version 12: TE's panel is square under its corner masks: at x 3 the picture's round corner reaches the
            // 4th and 5th rows from either end, where TE has its plain ground (or the wave)
            if (x == (int)PX0 && !shaded) {
                const int pb = top + (mono ? 175 : 85);
                const int rows[4] = { top + 4, top + 5, pb - 4, pb - 3 };
                for (int k = 0; k < 4; ++k) paint_col(cv, x, rows[k], 1, rows[k] >= y0 && rows[k] < y1 ? colour : bg);
            }
        }
    }
    paint_fade(cv, mono);                                // version 12: TE's attack (or release) shade
    if (shift) paint_fade_line(cv, mono);                // and its line, while shift is held
    // the round corners: TE's corner masks over its square panels (not the picture's round panels under them); each
    // mask's cover of a pixel in 256ths, read off TE's page on a running unit model (over its two grounds, the same cover)
    static const u8 TL[2][3][5] = { { { 222, 222, 168, 80, 23 }, { 248, 120, 0, 0, 0 }, { 145, 0, 0, 0, 0 } },     // L's (and mono's)
                                    { { 255, 239, 159, 72, 16 }, { 233, 80, 0, 0, 0 }, { 110, 0, 0, 0, 0 } } };    // R's
    static const u8 BL[3][5] = { { 255, 248, 168, 88, 23 }, { 240, 88, 0, 0, 0 }, { 110, 0, 0, 0, 0 } };          // rows 0, -1, -2
    static const u8 TR[3][5] = { { 0, 88, 176, 248, 254 }, { 0, 0, 0, 105, 248 }, { 0, 0, 0, 0, 145 } };          // x 472..476
    static const u8 BR[3][5] = { { 40, 95, 183, 248, 254 }, { 0, 0, 0, 120, 248 }, { 0, 0, 0, 0, 151 } };
    for (u32 pn = 0; pn < (mono ? 1u : 2u); ++pn) {
        const int top = pn ? RTOP : LTOP, bot = mono ? RBOT : pn ? RBOT : LBOT;
        for (int r = 0; r < 3; ++r)
            for (int i = 0; i < 5; ++i)
                for (int k = 0; k < 4; ++k) {                // top left, bottom left, top right, bottom right
                    const u32 a = k == 0 ? TL[pn][r][i] : k == 1 ? BL[r][i] : k == 2 ? TR[r][i] : BR[r][i];
                    if (!a) continue;
                    const int x = k < 2 ? 3 + i : 472 + i, y = (k & 1) ? bot - r : top + 1 + r;
                    const u32 c = (u32)(x - (int)PX0), rel = (u32)(y - top);
                    const int shaded = out_of_key(x);
                    const int in_bar = rel >= col_top[pn][c] && rel <= col_bot[pn][c];
                    const int faded = !in_bar && y <= fade_row(c, top, mono ? RBOT : top + 85);   // version 12: the fade's grey
                    const u32 w = in_bar ? (col_top[pn][c] == col_bot[pn][c] && shaded ? C_DIM_SHADE : C_WAVE) : (shaded || faded) ? C_SHADE : C_LIGHT;
                    paint_col(cv, x, y, 1, recompose_cover(w, a));
                }
    }
}


// ---------------------------------------------------------------- version 16: dark mode (the option DARK MODE, off by default)
// The owner's mockup (unit/compare/drumchop-dark-mockup, 2026-12-06): inside the key (the KEY view) or the region shown
// light (the CHOP view) the panel near black and the wave off-white; outside it darker still, the wave a mid grey; the
// header, the strip, the rulers, the play head and every mark of TE's colours as they are. Two changes to the mockup:
// the panels' rounded edge a faint grey (they vanished into the black), and the L and R letters light grey.
// Done after the panels are painted, over the panels' rows only, pixel by pixel: each colour of the light page (TE's
// ground, its grey, the wave, a flat column) to its dark one; a pixel blended at an edge (a letter, a corner, a ruler,
// the fade line over the ground or the wave) is taken apart (the colour over the ground at a cover) and blended again
// over the dark ground. Off, nothing of it runs: the page is the light one pixel for pixel.
static const u32 D_GIN = OP1F_COLOUR(26, 28, 30), D_WIN = OP1F_COLOUR(226, 230, 222),
                 D_GOUT = OP1F_COLOUR(10, 10, 10), D_WOUT = OP1F_COLOUR(110, 110, 110), D_DIM = OP1F_COLOUR(80, 80, 80),
                 D_EDGE = OP1F_COLOUR(58, 61, 64), D_LETTER = OP1F_COLOUR(172, 174, 176), D_SEAM = OP1F_COLOUR(128, 132, 136),
                 C_LINE = 0x5b2eu;                       // TE's fade line (os/drum-sampler.md, 0x8fc438c0)
static inline u32 rgb_of(u32 c, u32 k) { return k == 0u ? c >> 11 : k == 1u ? (c >> 5) & 63u : c & 31u; }
// colour o over b at a (0..256)
static inline u32 mix256(u32 o, u32 b, u32 a) {
    u32 out = 0;
    for (u32 k = 0; k < 3u; ++k) {
        const u32 O = rgb_of(o, k), B = rgb_of(b, k), v = (O * a + B * (256u - a) + 128u) >> 8;
        out |= k == 0u ? v << 11 : k == 1u ? v << 5 : v;
    }
    return out;
}
// The cover at which o over b gives p (each channel within a step), or -1.
static s32 cover_of(u32 p, u32 o, u32 b) {
    u32 kb = 0, db = 0;
    for (u32 k = 0; k < 3u; ++k) {                        // the channel where o and b differ most (in eighths of its range)
        const s32 d = (s32)rgb_of(o, k) - (s32)rgb_of(b, k);
        const u32 dd = (u32)(d < 0 ? -d : d) << (k == 1u ? 0 : 1);
        if (dd > db) { db = dd; kb = k; }
    }
    if (db < 6u) return -1;
    const s32 O = (s32)rgb_of(o, kb), B = (s32)rgb_of(b, kb), P = (s32)rgb_of(p, kb);
    const s32 num = (P - B) * 256, den = O - B;
    const u32 q = udiv((u32)(num < 0 ? -num : num) + (u32)((den < 0 ? -den : den) >> 1), (u32)(den < 0 ? -den : den));
    const s32 a = ((num < 0) != (den < 0)) ? -(s32)q : (s32)q;
    if (a < 0 || a > 256) return -1;
    const u32 m = mix256(o, b, (u32)a);
    for (u32 k = 0; k < 3u; ++k) { const s32 d = (s32)rgb_of(m, k) - (s32)rgb_of(p, k); if (d > 1 || d < -1) return -1; }
    return a;
}
// A pixel of the light page to the dark: `out` outside the key (or region), `zone` 1 the letters, 2 a round corner.
static u32 dark_of(u32 p, int out, int zone) {
    if (p == C_LIGHT) return out ? D_GOUT : D_GIN;
    if (p == C_WAVE) return out ? D_WOUT : D_WIN;
    if (p == C_SHADE) return D_GOUT;
    if (p == C_DIM_SHADE) return D_DIM;
    if (p == C_SEAM) return zone == 1 ? D_LETTER : C_SEAM;
    if (p == C_RIN || p == C_ROUT || p == C_HEAD || p == C_LINE) return p;
    static const u32 OVER[4] = { C_SEAM, C_RIN, C_ROUT, C_LINE };
    const u32 under[3] = { C_LIGHT, C_SHADE, C_WAVE };
    for (u32 j = 0; j < 3u; ++j)
        for (u32 i = 0; i < 4u; ++i) {
            const s32 a = cover_of(p, OVER[i], under[j]);
            if (a < 0) continue;
            u32 b = j == 2u ? (out ? D_WOUT : D_WIN) : j == 1u ? D_GOUT : (out ? D_GOUT : D_GIN);
            if (i == 0u && zone == 2 && j != 2u) b = D_EDGE;    // the round corner's edge: faint grey into black
            const u32 o = i == 0u && zone == 1 ? D_LETTER : OVER[i];
            return mix256(o, b, (u32)a);
        }
    return out ? D_GOUT : D_GIN;                          // nothing known: the ground
}
static inline int dark_out(int x) {
    if (!st.chop) return out_of_key(x);
    return x < (view.xin >> 10) || x >= (view.xout >> 10);   // the CHOP view: outside the rulers (the grey's span)
}
// One pixel by its colour (the edges, letters, corners, rulers, the fade): the slow way.
// dark_of's answers kept by colour, place and zone (it depends on nothing else): a blended pixel (a ruler's column, a
// letter's edge) costs its search once, not at every pixel and frame
static u32 dk_key[64], dk_val[64];
static inline void dark_px(void* cv, int x, int y, int out, int zone, int edge) {
    const u32 p = canvas_at(cv, x, y);
    const u32 key = (p | ((u32)out << 16) | ((u32)zone << 17)) + 1u, h = (p ^ (p >> 6) ^ (p >> 11) ^ ((u32)out << 5) ^ ((u32)zone << 3)) & 63u;
    u32 d;
    if (dk_key[h] == key) d = dk_val[h];
    else { d = dark_of(p, out, zone); dk_key[h] = key; dk_val[h] = d; }
    if (edge && (d == D_GIN || d == D_GOUT)) d = D_EDGE;   // the faint edge: the panel's outermost ground pixels
    if (d != p) paint_col(cv, x, y, 1, d);
}
// Most of each panel is known without reading it: the picture's ground (TE's light, or its grey outside the key) and
// drumchop's own wave rows (col_top .. col_bot), so those rows are written at once, in three runs; only the rows where the
// picture draws over the wave (the letters, the corners, a ruler and its head, the fade's grey and line) are read
// pixel by pixel.
static void paint_dark(void* cv) {
    const u32 mono = !an->stereo;
    const int xin = view.xin >> 10, xout = view.xout >> 10;
    for (u32 pn = 0; pn < (mono ? 1u : 2u); ++pn) {
        const int top = pn ? RTOP : LTOP, pb = top + (mono ? 175 : 85);
        for (int x = (int)PX0; x <= 476; ++x) {
            const u32 c = (u32)(x - (int)PX0);
            const int out = dark_out(x);
            const int head = (view.ri_on && x >= xin - 11 && x <= xin + 11) || (view.ro_on && x >= xout - 11 && x <= xout + 11);
            const int cx = x <= 7 || x >= 472, lx = x <= 19;
            int ga = top + 1, gb = pb + 1;                 // rows [top + 1, ga) and [gb, pb] read; [ga, gb) written at once
            if (dark_reads(x, c, top, pb)) ga = pb + 1;   // read whole
            else {
                if (lx) ga = top + 20; else if (cx) ga = top + 4;
                if (lx || cx) gb = pb - 3; else if (head && (pn || mono)) gb = pb;
            }
            for (int y = top + 1; y < ga && y <= pb; ++y)
                dark_px(cv, x, y, out, cx && (y <= top + 3 || y >= pb - 2) ? 2 : lx && y <= top + 19 ? 1 : 0, y == top + 1 || y == pb || x == (int)PX0 || x == 476);
            for (int y = gb; y <= pb; ++y)
                dark_px(cv, x, y, out, cx && y >= pb - 2 ? 2 : 0, y == pb || x == (int)PX0);
            if (ga >= gb) continue;
            const int y0 = top + (int)col_top[pn][c], y1 = top + (int)col_bot[pn][c] + 1;
            const u32 wave = col_top[pn][c] == col_bot[pn][c] && out_of_key(x) ? D_DIM : out ? D_WOUT : D_WIN;
            const u32 ground = out ? D_GOUT : D_GIN;
            if (y0 == top) {                               // TE's wave reaches the row above the panel
                if (head) dark_px(cv, x, top, out, 0, 0);  // under a ruler's head: the head over the wave, again
                else paint_col(cv, x, top, 1, wave);
            }
            // ground [ga, y0), wave [y0, y1), ground [y1, gb), each cut to [ga, gb); the first and last rows the edge
            const int w0 = y0 < ga ? ga : y0 > gb ? gb : y0, w1 = y1 < ga ? ga : y1 > gb ? gb : y1;
            int g0 = ga, g1 = w0;
            if (g1 > g0) {
                if (g0 == top + 1) { paint_col(cv, x, g0, 1, D_EDGE); ++g0; }
                if (g1 > g0) paint_col(cv, x, g0, g1 - g0, ground);
            }
            if (w1 > w0) paint_col(cv, x, w0, w1 - w0, wave);
            g0 = w1; g1 = gb;
            if (g1 > g0) {
                const int last = g1 - 1 == pb;
                if (g1 - last > g0) paint_col(cv, x, g0, g1 - last - g0, ground);
                if (last) paint_col(cv, x, pb, 1, D_EDGE);
            }
        }
    }
}

// The shade outside the key: the four rects of ours moved and widened to the spans before the in and after the out.
static void shade(u32 g, s32 x0_1024, s32 x1_1024) {
    if (!node[g]) return;
    const s32 w = x1_1024 - x0_1024;
    if (w < 512) { show(g, 0); return; }
    const int m[9] = { (int)w, 0, 0, 0, 1024, 0, (int)x0_1024, 0, 1024 };
    op1f_move(node[g], m);
    show(g, 1);
}

static void place_shade(const View& view) {
    const s32 left = 3 * 1024, right = 477 * 1024;      // version 11: TE's grey covers x 3 .. 476
    if (st.chop) {                                       // the CHOP view (drumchop's own): to the rulers' middles
        shade(G_S0, left, view.xin); shade(G_S2, left, view.xin);
        shade(G_S1, view.xout, right); shade(G_S3, view.xout, right);
        return;
    }
    // version 12: whole columns, as TE's renderer greys them (no part of a column: the in ruler's right edge lay over
    // a light ground where TE has grey, one step of blue)
    const s32 l1 = (3 + view.cl) * 1024, r0 = (3 + view.cr) * 1024;
    shade(G_S0, left, l1); shade(G_S2, left, l1);
    shade(G_S1, r0, right); shade(G_S3, r0, right);
}

static void paint_seams(void* cv) {
    // every key's start in the whole view, a black column through both panels (not on a ruler)
    const int rin0 = (view.xin >> 10) - 1, rout0 = (view.xout >> 10) - 1;
    u32 done[16];
    for (u32 i = 0; i < 16u; ++i) done[i] = 0;
    for (u32 k = 0; k < (u32)KEYS; ++k) {
        const u32 f = frame_of_q31(st.starts[k], an->stereo);
        if (f == 0u || f >= an->frames) continue;
        const int x = x_of(view, f) >> 10;
        if (x <= PX0 + 4 || x >= PX0 + PW - 5) continue;
        if ((x >= rin0 && x <= rin0 + 2) || (x >= rout0 && x <= rout0 + 2)) continue;
        const u32 bit = (u32)x;
        if (done[bit >> 5] & (1u << (bit & 31u))) continue;
        done[bit >> 5] |= 1u << (bit & 31u);
        const u32 c = dark_on ? D_SEAM : C_SEAM;         // version 16: a light seam over the dark panels
        bar(cv, x, LTOP, LBOT, LTOP, c);
        bar(cv, x, RTOP, RBOT, RTOP, c);
    }
}

static void paint_overview(void* cv, u32 kin, u32 kout) {
    // the key's box (x from the capacity's 264 parts), then TE's strip: light bars outside it, dark inside, a flat
    // column one dim row outside the box
    // version 12: the box is TE's range of the whole sample's view in 1024ths, s = trunc(in x 1024.f) (the in and out
    // as the page's floats), whole columns c with 264 s_in <= 1024 c < 264 s_out (drumchop 11 placed it by frames: a
    // column off on the mono kit)
    (void)kin; (void)kout;
    const fl si = te_norm(view.wi), so0 = te_norm(view.wo);
    const s32 qi = fl_trunc(fl_mul(si, 0x44800000u)), qo = fl_trunc(fl_mul(fl_lt(si, so0) ? so0 : si, 0x44800000u));
    const int bx0 = (int)OVX + (qi <= 0 ? 0 : (264 * qi + 1023) >> 10), bx1 = (int)OVX + (qo <= 0 ? 0 : (264 * qo + 1023) >> 10);
    if (bx1 > bx0) op1f_paint_box(cv, bx0, BOX_TOP, bx1 - bx0, BOX_BOT - BOX_TOP, C_LIGHT);
    for (u32 c = 0; c < (u32)OVW; ++c) {
        const int x = (int)OVX + (int)c;
        const int inbox = x >= bx0 && x < bx1;
        const u32 colour = inbox ? C_WAVE : ov_top[c] == ov_bot[c] ? C_DIM_STRIP : C_LIGHT;
        paint_col(cv, x, ov_top[c], ov_bot[c] + 1 - ov_top[c], colour);
    }
}

// ---------------------------------------------------------------- the page's parts, set from the state
static void set_texts(const u32* r, u32 key, u32 shift) {
    char b[24];
    // the key's note: f2 .. e4
    {
        char* p = put_s(b, NAME[key % 12u]);
        put_u(p, key < 7u ? 2u : key < 19u ? 3u : 4u);
        text("tn", b, OP1F_CENTRE);                       // version 12: TE makes its note label centred
    }
    if (!shift) {
        const s32 semis = (s32)r[R_PITCH] >> 25;
        char* p = put_signed(b, semis);
        if (st.fine) {
            const u32 cents = mulhi(r[R_PITCH] & 0x1ffffffu, 100u << 7);   // the fine part, hundredths
            *p++ = '.';
            const u32 tens = div10(cents);
            *p++ = (char)('0' + (tens - div10(tens) * 10u));
            *p++ = (char)('0' + (cents - tens * 10u));
            *p = 0;
        }
        text("tp", b, OP1F_LEFT);
        // version 11: with two decimals TE's page moves the note and the pitch 16 px left
        static s32 tp_at = 0;
        static void* tp_node;
        static void* tp_doc;
        const s32 want = st.fine ? -16 * 1024 : 0;
        if (doc != tp_doc || !tp_node) { tp_doc = doc; tp_node = doc ? op1f_text_node(doc, "tp") : 0; tp_at = 0; }   // a page made again
        if (tp_node && node[G_PI] && want != tp_at) { move_x(node[G_PI], want); move_x(tp_node, want); tp_at = want; }
    } else {
        // version 12: TE's header makes one label of its 'fade' group, "attack N" ("release N", "att+rel N" by the fade
        // mode, the direction word's two low bits: shift and the grey click), laid out by the unit as it lays TE's
        // out; the picture's number place stays empty
        const u32 fade = r[R_DIR] & 3u;
        char* p = put_s(b, fade == 1u ? "release " : fade == 2u ? "att+rel " : "attack ");
        put_u(p, te_percent(r[R_ATTACK]));
        text("fa", b, OP1F_LEFT);
        text("tf", "", OP1F_LEFT);
        const s32 db = te_db(r[R_GAIN]);
        if (db == -1000) put_s(b, "-inf"); else put_signed(b, db);
        text("tg", b, OP1F_LEFT);
    }
}

// Version 16: seconds with two places, "1.25 s" (frames at 44.1 kHz: hundredths are frames / 441)
static char* put_secs(char* p, u32 frames) {
    const u32 h = udiv(frames, 441u), whole = udiv(h, 100u), c = h - whole * 100u, t = div10(c);
    p = put_u(p, whole);
    *p++ = '.';
    *p++ = (char)('0' + t); *p++ = (char)('0' + (c - t * 10u));
    return put_s(p, " s");
}

static void set_chop_texts(u32 shift) {
    char b[24];
    if (shift) {                                      // version 16: the trim and the point picked
        u32 lo = 0, hi = an->frames;
        if (plan_now()) { lo = st.plan_lo; hi = st.plan_hi; }
        else { Smp w = where; w.frames = an->frames; region(w, lo, hi); }
        // each in its knob's colour: blue the point picked (shift + blue), ochre the start (the in ruler's colour), grey the end
        const u32 n = plan_now() ? points_n() : 0u;
        if (n) { char* p = put_s(b, "point "); put_u(p, st.pick - first_point() + 1u); }   // its number (no room for more)
        else b[0] = 0;
        text("c1", b, OP1F_LEFT);
        put_secs(b, lo);
        text("c2", b, OP1F_LEFT);
        put_secs(b, hi);
        text("c3", b, OP1F_LEFT);
        text("k4", "", OP1F_RIGHT);
        return;
    }
    text("c1", MODE_WORDS[st.mode], OP1F_LEFT);
    if (st.mode == (u32)M_TRANSIENT) { char* p = put_s(b, "sens "); put_u(p, st.sens); }
    else if (st.mode == (u32)M_EVEN) { char* p = put_u(b, st.parts); put_s(p, st.parts == 1u ? " part" : " parts"); }
    else if (st.mode == (u32)M_BEAT) put_s(b, NOTE_WORDS[st.note]);
    else { const u32 n = taps_n; if (n) { char* p = put_s(b, "taps "); put_u(p, n); } else put_s(b, "tap a key"); }
    text("c2", b, OP1F_LEFT);
    text("c3", st.mode == (u32)M_LAZY ? "" : MAP_WORDS[st.map], OP1F_LEFT);
    text("k4", st.play >= 4u ? "keep" : "", OP1F_RIGHT);
}

static void dress(u32 shift, u32 chop, u32 key, const u32* r, u32 msg) {
    const u32 mode = r[R_MODE] >> 29 & 3u;
    const u32 rev = r[R_DIR] >= 0x40000000u;
    const u32 ab = r[R_PAN] & 1u;
    const int key_view = !chop;
    show(G_MS, msg != 0u);
    show(G_HK, key_view && !shift && !msg);
    show(G_HS, key_view && shift && !msg);
    show(G_HC, chop && !msg);
    show(G_TN, key_view && !msg);
    // the play mode's icon: the key's in the KEY view; in the CHOP view the one set for all (none for KEEP)
    const u32 pm = chop ? st.play : mode;
    const int pm_on = !msg && ((key_view && !shift) || (chop && !shift && st.play < 4u));   // version 16: not over the trim
    show(G_PMG, pm_on);
    for (u32 i = 0; i < 4u; ++i) {
        show(G_P0 + i, pm == i && !(rev && key_view));
        show(G_Q0 + i, pm == i && rev && key_view);
    }
    show(G_DF, !rev); show(G_DR, rev);
    show(G_PN, !ab); show(G_AB, ab);
    const u32 stereo = an ? an->stereo : 1u;
    show(G_CL, stereo && !ab); show(G_CR, stereo && !ab);
    show(G_CA, stereo && ab); show(G_CB, stereo && ab);
    show(G_CM, !stereo);
    show(G_PCM, stereo);                              // version 11: a mono sound's one panel, as TE's
    show(G_OV, 0);                                    // version 11: TE's strip has no middle line of the picture's
    // drumchop's mark: TE's level bars beside the strip, so the KEY view is told from the stock drum sampler's page at a
    // glance; it gives way to a message and to the fine pitch (the blue click), which reach its place (the CHOP view's
    // header is drumchop's own: no mark there)
    show(G_IC, key_view && !msg && !(!shift && st.fine));
    // version 12: a ruler shows where TE shows it: its point inside the view (a zoom on a key shorter than the view
    // shows both, as TE's page does)
    const View& vn = next_pending ? view_next : view;   // version 12: what the picture will show
    show(G_RI, st.state != S_READY || vn.ri_on);
    show(G_RU, st.state != S_READY || vn.ro_on);
    st.logs |= 0x80000000u;                           // from here on show() skips what is already so
}

// ---------------------------------------------------------------- TE's frame time (version 12)
// The milliseconds TE's render loop hands its page's draw (the loop at 0x8fc26628, OS 1.7.3+0): the cycle counter's
// stamp it keeps at 0x0802feec (64 bits) at each turn, the cycles since the stamp before x 1024 over its clock's word
// (0x8491bd38, or the 64-bit 0x848d2584 while that reads -1), cut. drumchop's frame runs once a turn of that loop, so it
// takes the same difference of the same stamps. The ease into a zoom runs on it (te_ease). The base's milliseconds
// when the stamp is not readable (the host's checks).
static const u32 TE_STAMP = 0x0802feecu, TE_CLOCK = 0x8491bd38u, TE_CLOCK_64 = 0x848d2584u;
static u32 dt_lo, dt_hi, dt_ms, dt_have;
// (nh:nl) / d, d not 0 and nh below d (a quotient of 32 bits)
static u32 udiv64(u32 nh, u32 nl, u32 d) {
    u32 q = 0, r = nh;
    for (u32 bit = 0x80000000u; bit != 0u; bit >>= 1) {
        const u32 top = r >> 31;
        r = (r << 1) | ((nl & bit) ? 1u : 0u);
        if (top || r >= d) { r -= d; q |= bit; }
    }
    return q;
}
// The stamps of this frame and the frame before, taken at every frame; the division only when a zoom eases
static u32 st_lo, st_hi, st_ms, st_have;
static void te_stamp_take(u32 ms) {
    dt_lo = st_lo; dt_hi = st_hi; dt_ms = st_ms; dt_have = st_have;
    st_lo = peek32(TE_STAMP); st_hi = peek32(TE_STAMP + 4u); st_ms = ms; st_have = 1;
}
static u32 te_frame_ms() {
    const u32 lo = st_lo, hi = st_hi, ms = st_ms;
    u32 r = ms - dt_ms;
    if (dt_have && (lo != dt_lo || hi != dt_hi)) {
        const u32 dl = lo - dt_lo, dh = hi - dt_hi - (lo < dt_lo ? 1u : 0u);
        const u32 nh = (dh << 10) | (dl >> 22), nl = dl << 10;
        const u32 w = peek32(TE_CLOCK);
        const u32 d = w != 0xffffffffu ? w : peek32(TE_CLOCK_64 + 4u) == 0u ? peek32(TE_CLOCK_64) : 0u;
        if (d != 0u && !(d >> 31) && nh < d && !(dh >> 31)) r = udiv64(nh, nl, d);
    }
    return r;
}

// ---------------------------------------------------------------- the frame

static COLD void first_frame() {
    op1f_log(3, LOG_FILE, 1, "drumchop: version %u runs: the drum sampler's page, and a chop of its sample onto the 24 keys (%s)",
             (u32)VERSION, op1f_drum_engine_1 && op1f_hold_1 ? "base 43" : "?");
    st.mode = M_TRANSIENT; st.sens = 50; st.parts = 8; st.note = 2; st.map = MAP_ORDER; st.play = 0; st.seed = 0x2545f491u;   // play 0: TE's gate (version 5; 4 was KEEP)
    st.gap_ms = 60;
}

static COLD void on_page(u32 slot, u32 ms) {
    if (st.chop && slot != st.slot) finish_lazy();     // version 16: another drum sound's page: the CHOP view left, kept
    st.slot = slot;
    st.points_slot = 0;
    st.chop = 0;
    view_chop = 0;
    st.has_undo = 0;
    st.zoom = 0;
    ++st.version;
    op1f_log(3, LOG_FILE, 2, "drumchop: the page of drum %u is up (the drum slot the unit plays: %u)", slot + 1u, peek32(SLOT_NOW) & 7u);
    if (slot < (u32)SLOTS) {
        const u32 a = rec_at(slot, 0), b = rec_at(slot, 1), c = rec_at(slot, 23);
        op1f_log(3, LOG_FILE, 4, "drumchop: drum %u keys 1, 2, 24: %08x-%08x %08x-%08x %08x-%08x, key 1 %08x %08x %08x %08x %08x",
                 slot + 1u, peek32(a + 4u), peek32(a + 8u), peek32(b + 4u), peek32(b + 8u), peek32(c + 4u), peek32(c + 8u),
                 peek32(a), peek32(a + 12u), peek32(a + 16u), peek32(a + 20u), peek32(a + 28u));
    }
    (void)ms;
}

// The knobs of the CHOP view: steps since the last frame, 1024 a step, the rest kept.
static int steps(u32 i) {
    const int now_total = knob_turn[i];                  // the input function only adds; the frame keeps what it saw
    const int t = now_total - st.turned_seen[i];
    st.turned_seen[i] = now_total;
    st.rest[i] += t;
    int s = 0;
    while (st.rest[i] >= 1024) { st.rest[i] -= 1024; ++s; }
    while (st.rest[i] <= -1024) { st.rest[i] += 1024; --s; }
    return s;
}

// Version 16: shift and the knobs in the CHOP view, the same steps.
static int steps_shift(u32 i) {
    const int now_total = knob_turn_shift[i];
    const int t = now_total - st.turned_s_seen[i];
    st.turned_s_seen[i] = now_total;
    st.rest_s[i] += t;
    int s = 0;
    while (st.rest_s[i] >= 1024) { st.rest_s[i] -= 1024; ++s; }
    while (st.rest_s[i] <= -1024) { st.rest_s[i] += 1024; --s; }
    return s;
}

// Version 16: the points of the chop the keys hold: the cuts after the region's start (LAZY: every tap's), n of them
// from the first.
static inline u32 first_point() { return st.mode == (u32)M_LAZY ? 0u : 1u; }
static inline u32 points_n() { return cuts.n > first_point() ? cuts.n - first_point() : 0u; }
static inline u32 plan_now() { return st.plan_ok && st.plan_ok == st.sig && st.state == S_READY && where.frames == st.analysed; }

// Version 16 (a user's ask, 2026-12-06: after EVEN places its points, move them in the CHOP view before going back):
// shift and the knobs in the CHOP view, as the KEY view's knobs are for a key (TE's grammar: ochre the in, grey the out):
//   shift + ochre: the region's start (the trim), shift + grey: its end; every way chops inside it, the sample untouched;
//   shift + blue: the point picked (a cut between two slices; a key struck picks its slice's start);
//   shift + orange: the point moved, a column of the view a step, onto the nearest zero crossing, kept between its
//   neighbours; the slices and the keys follow at once (each key keeps its slice: the map is not dealt again).
// A turn of the way's knobs (blue, ochre, grey, orange) chops again and forgets the points moved, as any chop does.
static void chop_shift_knobs(u32 ms) {
    if (st.state != S_READY || where.frames != st.analysed) { for (u32 i = 0; i < 4u; ++i) steps_shift(i); return; }
    Smp w = where;
    w.frames = an->frames;
    u32 col = udiv(an->frames, (u32)TW);              // a column of the CHOP view
    if (!col) col = 1u;
    int s1 = steps_shift(1), s2 = steps_shift(2);
    if (s1 || s2) {
        const u32 frames = an->frames;
        u32 lo, hi;
        region(w, lo, hi);
        s32 nlo = (s32)(st.trim_lo ? st.trim_lo : lo), nhi = (s32)(st.trim_hi ? st.trim_hi : hi);
        if (s1) nlo = clampi(nlo + s1 * (s32)col, 0, nhi - (s32)REGION_LEAST);   // the start stops short of the end
        if (s2) nhi = clampi(nhi + s2 * (s32)col, nlo + (s32)REGION_LEAST, (s32)frames);
        st.trim_lo = (u32)nlo; st.trim_hi = (u32)nhi >= frames ? 0u : (u32)nhi;
        plan(where); apply(where);
        if ((st.logs & 0x200u) == 0u) { st.logs |= 0x200u;
            op1f_log(3, LOG_FILE, 61, "drumchop: drum %u chopped inside %u..%u of its %u frames", st.slot + 1u, st.plan_lo, st.plan_hi, frames); }
    }
    int s0 = steps_shift(0), s3 = steps_shift(3);
    if (!s0 && !s3 && (pick_asked == st.pick_seen || !plan_now())) { st.pick_seen = pick_asked; return; }   // a key alone never chops
    if (!plan_now()) { plan(where); apply(where); }    // no chop yet in this visit: the settings shown chop first
    if (pick_asked != st.pick_seen) {                  // a key struck: its slice's start, when it is a point
        st.pick_seen = pick_asked;
        const u32 key = hit_word & 0xffu;              // the frame takes the key struck after the knobs: read it here
        const int i = key < (u32)KEYS ? keymap[key] : -1;
        const u32 at = st.mode == (u32)M_LAZY && key == 0u ? 0xffffffffu : (u32)i;
        if (i >= 0 && at >= first_point() && at < cuts.n && at != st.pick) { st.pick = at; st.nudge_ok = 0; ++st.version; }
    }
    const u32 n = points_n();
    if (s0 && n) {
        const s32 p = clampi((s32)(st.pick - first_point()) + s0, 0, (s32)n - 1);
        if ((u32)p + first_point() != st.pick) { st.pick = (u32)p + first_point(); st.nudge_ok = 0; ++st.version; }
    }
    if (!s3 || !n || st.pick < first_point() || st.pick >= cuts.n) return;
    const u32 p = st.pick, gap = frames_of_ms(10);
    const u32 below = (p ? cuts.at[p - 1u] : st.plan_lo) + gap, above = (p + 1u < cuts.n ? cuts.at[p + 1u] : st.plan_hi);
    if (above < below + gap) return;                   // no room to move it
    if (!st.nudge_ok) { st.nudge_f = cuts.at[p]; st.nudge_ok = 1; }
    s32 f = clampi((s32)st.nudge_f + s3 * (s32)col, (s32)below, (s32)(above - gap));
    st.nudge_f = (u32)f;
    u32 c = nearest_zero(w, (u32)f);
    if (c < below) c = below;
    if (c > above - gap) c = above - gap;
    if (c == cuts.at[p]) return;
    cuts.at[p] = c;
    slices_of(an, cuts, st.plan_hi, slices);           // the slices follow; each key keeps its slice (keymap)
    apply(where);
    (void)ms;
}

static void chop_knobs(u32 ms) {
    int changed = 0;
    int s = steps(0);
    if (s) {
        const s32 m = clampi((s32)st.mode + s, 0, (s32)MODES - 1);
        if ((u32)m != st.mode) {
            if (st.mode == (u32)M_LAZY || (u32)m == (u32)M_LAZY) taps_n = 0;
            if ((u32)m == (u32)M_LAZY) st.lazy_k0_saved = 0;   // version 16: key 1 as the way before left it
            st.mode = (u32)m; changed = 1;
        }
    }
    s = steps(1);
    if (s) {
        if (st.mode == (u32)M_TRANSIENT) { const s32 v = clampi((s32)st.sens + s, 0, 99); changed |= (u32)v != st.sens; st.sens = (u32)v; }
        else if (st.mode == (u32)M_EVEN) { const s32 v = clampi((s32)st.parts + s, 1, 24); changed |= (u32)v != st.parts; st.parts = (u32)v; }
        else if (st.mode == (u32)M_BEAT) { const s32 v = clampi((s32)st.note + s, 0, (s32)NOTES - 1); changed |= (u32)v != st.note; st.note = (u32)v; }
        else if (s < 0 && taps_n) { taps_n = taps_n - 1u; changed = 1; }   // LAZY: the last tap taken back
    }
    s = steps(2);
    if (s && st.mode != (u32)M_LAZY) {
        const s32 v = clampi((s32)st.map + s, 0, (s32)MAPS - 1);
        if ((u32)v == (u32)MAP_SHUFFLE) xorshift(st.seed);              // every turn onto or along SHUFFLE deals again
        changed |= (u32)v != st.map || (u32)v == (u32)MAP_SHUFFLE;
        st.map = (u32)v;
    }
    s = steps(3);
    if (s) {
        const s32 v = clampi((s32)st.play + s, 0, 4);                     // 0..3 a play mode for all keys, 4 KEEP
        changed |= (u32)v != st.play;
        st.play = (u32)v;
        play_chosen = 1;                                                  // a mode asked for every key, the owner's own too
    }
    // the clicks: ochre clears LAZY's taps; grey deals SHUFFLE again
    // the ochre click: LAZY clears the taps; the other ways chop now with the settings shown
    if (clicks[1] != st.clicks_seen[1]) { st.clicks_seen[1] = clicks[1]; if (st.mode != (u32)M_LAZY || taps_n) { taps_n = 0; changed = 1; } }
    if (clicks[2] != st.clicks_seen[2]) { st.clicks_seen[2] = clicks[2]; if (st.map == (u32)MAP_SHUFFLE) { xorshift(st.seed); changed = 1; } }
    if (clicks[0] != st.clicks_seen[0]) st.clicks_seen[0] = clicks[0];
    for (u32 i = 0; i < 3u; ++i) st.clicks_shift_seen[i] = clicks_shift[i];
    if (st.taps_seen != taps_n) { st.taps_seen = taps_n; changed = 1; }
    lazy_armed = st.mode == (u32)M_LAZY;
    if (changed) {
        ++st.version;
        if (st.state == S_READY) { plan(where); apply(where); }
    }
    chop_shift_knobs(ms);
}

// Version 16 (a user's report, 2026-12-06: after a LAZY chop, back in the KEY view, the first key played the whole
// sample instead of stopping where key 2 starts): LAZY makes key 1 the whole region while the CHOP view is up (the key
// played to tap along); kept, key 1 is the head of the chop, from the region's start to the first cut (key 2's start).
// Left with no tap kept, key 1 is put back as it was before LAZY took it.
static void finish_lazy() {
    if (!st.chop || st.mode != (u32)M_LAZY || !st.lazy_k0_saved || st.slot >= (u32)SLOTS) return;
    if (!st.plan_ok || st.plan_ok != st.sig || !an) return;   // no chop of this sample in this visit: nothing of LAZY's
    if (cuts.n) {
        const u32 stereo = an->stereo, s = st.plan_lo, e = cuts.at[0];
        write_points(st.slot, 0, q31_of_frame(s, stereo), q31_of_frame(e > s + 1u ? e - 1u : s + 1u, stereo));
    } else {
        write_points(st.slot, 0, st.lazy_k0[0], st.lazy_k0[1]);
        poke32(rec_at(st.slot, 0) + 4u * (u32)R_MODE, st.lazy_k0[2]);
        if (pm_slot1 == st.slot + 1u) { pm_state[0] = (u8)st.lazy_k0_pm; pm_mark[0] = st.lazy_k0_mark; pm_keys = 0; }   // its mode's owner too
    }
    keep_pending = 1;
    ++st.version;
}

static void leave_chop(u32 undo, u32 ms) {
    if (undo) { put_undo(st.slot); say(MS_UNDONE, ms); }
    else finish_lazy();
    st.plan_ok = 0; st.lazy_k0_saved = 0;
    st.chop = 0;
    view_chop = 0;
    lazy_armed = 0;
    st.has_undo = 0;
    ++st.version;
}

static void enter_chop() {
    st.msg = MS_NONE;
    st.chop = 1;
    play_chosen = 0;
    view_chop = 1;
    st.has_undo = 0;
    st.plan_ok = 0; st.lazy_k0_saved = 0; st.nudge_ok = 0; st.pick = 0; st.pick_seen = pick_asked;
    for (u32 i = 0; i < 4u; ++i) { st.rest[i] = 0; st.turned_seen[i] = knob_turn[i]; st.rest_s[i] = 0; st.turned_s_seen[i] = knob_turn_shift[i]; }
    lazy_armed = st.mode == (u32)M_LAZY;
    // coming back into LAZY: the lowest key is made the whole sample at once, ready for the taps (undo puts it back)
    if (st.mode == (u32)M_LAZY && st.state == S_READY && where.frames == st.analysed) { taps_n = 0; plan(where); apply(where); }
    ++st.version;
}

static void watch_drop(u32 ms) {
    const u32 asked = drop_count;
    if (asked != st.drop_seen) {
        st.drop_seen = asked;
        const int a = drop_reply;
        const u32 place = asked & 0xffu;
        if (a > 0) { st.drop_job = (u32)a; st.drop_place = place; say(MS_DROPPING, ms); }
        else say(msg_of_refusal(a, st.disk), ms);
        op1f_log(3, LOG_FILE, 40, "drumchop: drop into drum %u asked: %d (the cut %u frames)", place - (u32)OP1F_PLACE_DRUM + 1u, a, drop_length);
    }
    if (st.drop_job) {
        Op1fSample got;
        got.bytes = 0;
        if (op1f_sample_get(CARD, st.drop_place, &got) == 0 && got.done == st.drop_job) {
            op1f_log(3, LOG_FILE, 41, "drumchop: drop %u into drum %u done: answer %d, %u frames, stereo %u", st.drop_job,
                     st.drop_place - (u32)OP1F_PLACE_DRUM + 1u, got.answer, got.dropped, got.stereo);
            st.drop_job = 0;
            if (got.answer > 0) {
                st.autochop = 1; st.msg = MS_NONE; st.state = S_NONE; ++st.version;
                const u32 slot = st.drop_place - (u32)OP1F_PLACE_DRUM;
                // a cut longer than the sound's memory: the unit took its first 20 s (12 s mono)
                if (drop_length > (u32)got.answer) {
                    say(got.stereo ? MS_FIRST20 : MS_FIRST12, ms);
                    op1f_log(3, LOG_FILE, 42, "drumchop: the cut was %u frames: the unit took its first %u", drop_length, got.answer);
                }
                // the old sample past the cut: cleared now (a part each frame), and every key brought inside the cut
                // once it is analysed
                if (slot < (u32)SLOTS) {
                    st.dropped[slot] = got.dropped;
                    st.dropped_stale[slot] = 0;               // drumchop's own drop: its frames are the sample's
                    Smp w;
                    w.frames = 0; w.table = 0;
                    w.slot = slot; w.stereo = got.stereo != 0 ? 1u : 0u; w.words = words_of(slot); w.d = got.data;
                    start_tail(w, (u32)got.answer, 1);
                    st.clamp_all = 1;
                }
            } else say(msg_of_refusal(got.answer, st.disk), ms);
        }
    }
}

// Shift and the orange click in the KEY view: the struck key's in and out moved to the nearest zero crossings.
// Version 15: shift and the orange held, every key of the kit.
static void snap_one(const Smp& w, u32 k, u32 st_, int all) {
    const u32 at = rec_at(st.slot, k);
    const u32 s0 = frame_of_q31(peek32(at + 4u * (u32)R_START), st_), e0 = frame_of_q31(peek32(at + 4u * (u32)R_END), st_);
    const u32 s1 = nearest_zero(w, s0 < w.frames ? s0 : w.frames - 1u), e1 = nearest_zero(w, e0 < w.frames ? e0 : w.frames - 1u);
    write_points(st.slot, k, q31_of_frame(s1, st_), q31_of_frame(e1 > s1 ? e1 : s1 + 1u, st_));
    if (!all) op1f_log(3, LOG_FILE, 51, "drumchop: key %u of drum %u snapped: %u-%u to %u-%u", k + 1u, st.slot + 1u, s0, e0, s1, e1);
}

static void snap_key(u32 ms) {
    const u32 a = snap_asked, b = hold_asked[HOLD_SNAP];
    if (a == st.snap_seen && b == st.snap_all_seen) return;
    const int all = b != st.snap_all_seen;
    st.snap_seen = a; st.snap_all_seen = b;
    if (st.state != S_READY || where.frames != st.analysed || where.stereo != an->stereo) return;
    const u32 st_ = an->stereo;
    Smp w = where;                                  // the sample to its end
    w.frames = an->frames;
    take_undo(st.slot);
    if (all) { for (u32 k = 0; k < (u32)KEYS; ++k) snap_one(w, k, st_, 1); }
    else snap_one(w, st.key, st_, 0);
    keep_pending = 1;
    say(all ? MS_SNAP_ALL : MS_SNAPPED, ms);
    if (all) op1f_log(3, LOG_FILE, 58, "drumchop: every key of drum %u snapped to zero crossings", st.slot + 1u);
}

// The holds (version 16; version 13's blue): an up the page never heard is read off the keyboard's map (once trusted:
// knobs 61..63, bits 29..31 of its second word); a press held long enough fires here, while still held.
static void holds_frame(u32 ms) {
    const u32 hi = peek32(KEY_MAP_HI);
    for (u32 i = 0; i < 4u; ++i) {
        if (i < 3u) {
            const u32 b = hi & (1u << (29u + i));
            if (hold_down[i] && b) knob_in_map[i] = 1;
            if (hold_down[i] && knob_in_map[i] && map_live && !b) hold_down[i] = 0;
        }
        if (hold_down[i]) hold_judge(i, ms);
    }
}

// No hold carried over the page's absence, a slot switch or a missing sample (version 14).
static void holds_drop() {
    for (u32 i = 0; i < 4u; ++i) hold_down[i] = 0;
    for (u32 w = 0; w < (u32)HOLDS; ++w) st.hold_seen[w] = hold_asked[w];
    st.snap_all_seen = hold_asked[HOLD_SNAP];
}

// A hold fired: the shown key's value of that knob written into every key of the kit, and kept. Snap is snap_key's.
static const char* const HOLD_WORDS[HOLDS] = { "pitch", "direction", "", "pan", "attack", "play mode", "gain" };
static void set_all(u32 ms) {
    for (u32 w = 0; w < (u32)HOLDS; ++w) {
        if (w == (u32)HOLD_SNAP) continue;
        const u32 a = hold_asked[w];
        if (a == st.hold_seen[w]) continue;
        st.hold_seen[w] = a;
        const u32 src = rec_at(st.slot, st.key);
        u32 v = 0, msg = MS_PITCH_ALL;
        for (u32 k = 0; k < (u32)KEYS; ++k) {
            const u32 at = rec_at(st.slot, k);
            if (w == (u32)HOLD_PITCH) { v = peek32(src + 4u * (u32)R_PITCH); poke32(at + 4u * (u32)R_PITCH, v); }
            else if (w == (u32)HOLD_DIR) {             // the direction; the fade mode in the word's two low bits stays the key's
                v = peek32(src + 4u * (u32)R_DIR);
                poke32(at + 4u * (u32)R_DIR, (v & ~3u) | (peek32(at + 4u * (u32)R_DIR) & 3u));
                msg = MS_DIR_ALL;
            } else if (w == (u32)HOLD_PAN) { v = peek32(src + 4u * (u32)R_PAN); poke32(at + 4u * (u32)R_PAN, v); msg = MS_PAN_ALL; }
            else if (w == (u32)HOLD_FADE) {            // the attack (or release) and the fade mode
                v = peek32(src + 4u * (u32)R_ATTACK);
                const u32 fm = peek32(src + 4u * (u32)R_DIR) & 3u;
                poke32(at + 4u * (u32)R_ATTACK, v);
                poke32(at + 4u * (u32)R_DIR, (peek32(at + 4u * (u32)R_DIR) & ~3u) | fm);
                msg = fm == 1u ? MS_RELEASE_ALL : fm == 2u ? MS_ATTREL_ALL : MS_ATTACK_ALL;
            } else if (w == (u32)HOLD_PLAY) {
                v = peek32(src + 4u * (u32)R_MODE); poke32(at + 4u * (u32)R_MODE, v); msg = MS_PLAY_ALL;
                if (pm_slot1 != st.slot + 1u) { pm_forget(); pm_slot1 = st.slot + 1u; }
                pm_state[k] = PM_HAND; pm_mark[k] = v;   // set by hand, as TE's orange knob on each key: a chop keeps it
            } else { v = peek32(src + 4u * (u32)R_GAIN); poke32(at + 4u * (u32)R_GAIN, v); msg = MS_GAIN_ALL; }
        }
        if (w == (u32)HOLD_PLAY) pm_keys = 0;
        keep_pending = 1;
        ++st.version;
        say(msg, ms);
        if (w == (u32)HOLD_PITCH) op1f_log(3, LOG_FILE, 54, "drumchop: key %u's pitch %08x set on all keys of drum %u", st.key + 1u, v, st.slot + 1u);
        else op1f_log(3, LOG_FILE, 59, "drumchop: key %u's %s %08x set on all keys of drum %u", st.key + 1u, HOLD_WORDS[w], v, st.slot + 1u);
    }
}

static void copy_paste(u32 ms) {
    const u32 c = copy_asked;
    if (c != st.copy_seen) {
        st.copy_seen = c;
        const u32 at = rec_at(st.slot, c & 0xffu);
        for (u32 i = 0; i < (u32)REC_WORDS; ++i) st.clip[i] = peek32(at + 4u * i);
        st.has_clip = 1;
        say(MS_COPIED, ms);
        op1f_log(3, LOG_FILE, 52, "drumchop: key %u of drum %u copied", (c & 0xffu) + 1u, st.slot + 1u);
    }
    const u32 p = paste_asked;
    if (p != st.paste_seen) {
        st.paste_seen = p;
        if (!st.has_clip) {
            say(MS_NOTHING_COPIED, ms);
            op1f_log(3, LOG_FILE, 53, "drumchop: drop with key %u of drum %u held: nothing copied yet", (p & 0xffu) + 1u, st.slot + 1u);
            return;
        }
        const u32 k = p & 0xffu;
        const u32 at = rec_at(st.slot, k);
        u32 s0 = st.clip[R_START], e0 = st.clip[R_END];
        if (st.state == S_READY && st.limit) {          // a copy from before a drop: its points inside this sample
            const u32 le = q31_of_frame(st.limit - 1u, an->stereo), ls = le > (u32)MIN_Q ? le - (u32)MIN_Q : 0u;
            if (e0 > le) e0 = le;
            if (s0 > ls) s0 = ls;
        }
        write_points(st.slot, k, s0, e0);
        for (u32 i = 0; i < (u32)REC_WORDS; ++i) if (i != (u32)R_START && i != (u32)R_END) poke32(at + 4u * i, st.clip[i]);
        if (pm_slot1 == st.slot + 1u) { pm_state[k] = PM_HAND; pm_mark[k] = st.clip[R_MODE]; pm_keys = 0; }   // the pasted mode is the owner's
        keep_pending = 1;
        say(MS_PASTED, ms);
        op1f_log(3, LOG_FILE, 50, "drumchop: key %u of drum %u pasted", k + 1u, st.slot + 1u);
    }
}

// ---------------------------------------------------------------- version 6: every drum sampler sound rides drum chop
// While KITS is ALL, each drum sound whose engine type is the drum sampler's is asked to ride the engine at every frame,
// as the drum's engine list asks when the owner picks 'drum chop' there: the base's entry of the drum's pick takes the
// engine's id on such a sound, starts (or keeps) the ride, and makes no pick of the firmware's, so the sound stays as it
// is. Asked every frame, the base's grace after a pick never runs out, so every kit the list (or anything else) loads on
// the sound keeps the ride, and the page is up on T1 as soon as the list closes. Never on dbox (its type is another), in
// the disk mode, nor unless the base holds the drum engine for this card and its entry stands at the drum's pick.
static struct { u32 checked, ok, place, stand, all1, claimed, logs; u32 claims; u32 wait; } ride;

static COLD void ride_check() {
    ride.checked = 1;
    ride.place = peek32(DRUM_PICK);
    ride.stand = (u32)op1f_page_stand_in(CARD, ASK_ENGINE, doc);
    ride.ok = (ride.place & 0xffffu) == JUMP_A && ride.stand == 1u ? 1u : 0u;
    op1f_log(3, LOG_FILE, 100, "drumchop: every drum sampler sound may ride drum chop: %s (the drum's pick begins %08x: %s; the drum engine's page %s)",
             ride.ok ? "yes" : "no", ride.place, (ride.place & 0xffffu) == JUMP_A ? "the base's entry" : "not the base's",
             ride.stand == 1u ? "held by drumchop" : "not drumchop's");
}

static COLD void ride_said(u32 all) {
    ride.all1 = all + 1u;
    op1f_log(3, LOG_FILE, 101, "drumchop: KITS %s: %s", all ? "ALL" : "PICKED",
             all ? "every drum sound on the drum sampler rides drum chop" : "a drum sound rides drum chop where it is picked in the list");
}

static void ride_frame(const Op1fFrame* now) {
    if (!ride.checked) ride_check();
    const int opt = op1f_option(CARD, OPT_KITS);
    const u32 all = opt == (int)KITS_PICKED ? 0u : 1u;     // below 0 (no such option on this base): ALL, its first
    if (ride.all1 != all + 1u) ride_said(all);
    if (!ride.ok || !all || now->disk) { ride.claimed = 0; return; }
    // Version 7 (base 50, 0.32: a drum engine picked after the list loaded kits on the way makes the base pick the
    // sound's own kit again): never asked while the drum sound list (screen 45) shows, so the kits the owner walks and
    // picks there are plain picks, and the ride is asked again from the first frame after the list closes, on the kit
    // the list left. On base 49 and earlier the same: the ride ends at the list's first pick and starts at its close.
    // Version 8: and not on the first frame after the list closed. Base 50 takes the kit the list left as the sound's
    // own at its frame; a ride asked before it makes the base pick the kit the sound had before the list (the soak's
    // S11C-s2: amen picked, 3am put back)
    if (now->screen == (u32)SCREEN_DRUM_LIST) { ride.wait = 2u; return; }
    if (ride.wait) { --ride.wait; return; }
    for (u32 s = 0; s < (u32)SLOTS; ++s) {
        const u32 bit = 1u << s;
        if (peek32(DRUM_TYPE + 4u * s) != (u32)TYPE_SAMPLER) { ride.claimed &= ~bit; continue; }
#ifdef DC_HOST
        host_pick((u32)ENGINE_ID, s);
#else
        ((PickFn)DRUM_PICK)((u32)ENGINE_ID, s);
#endif
        ++ride.claims;
        if (ride.claimed & bit) continue;
        ride.claimed |= bit;
        if (ride.logs < 32u) {
            ++ride.logs;
            op1f_log(3, LOG_FILE, 102, "drumchop: drum %u plays the drum sampler: asked to ride drum chop (KITS ALL)", s + 1u);
        }
    }
}

// The page's picture, its parts, and its labels (each made by its first text, with its alignment for good: the note
// centred, the play mode's KEEP right, the rest from the left), once
static COLD void make_doc() {
    doc_tried = 1;
    doc = op1f_picture(CARD, "drumchop.svg");
    if (doc) for (u32 g = 0; g < (u32)G_COUNT; ++g) node[g] = op1f_node(doc, GROUP[g]);
    if (doc) { needle_pan = op1f_node(doc, "pm"); needle_ab = op1f_node(doc, "an"); }
    op1f_log(3, LOG_FILE, 3, "drumchop: the page's picture %s", doc ? "made on the unit from its own drum2.svg" : "not made: the blank page");
    if (!doc) return;
    static const char* const LEFT[] = { "tp", "fa", "tf", "tg", "ms", "c1", "c2", "c3" };
    text("tn", "", OP1F_CENTRE);
    for (u32 i = 0; i < sizeof LEFT / sizeof LEFT[0]; ++i) text(LEFT[i], "", OP1F_LEFT);
    text("k4", "", OP1F_RIGHT);
    // version 15: the KEY view's parts alone from the start (the picture as made shows every part of both views and
    // the unit draws it so at the page's first frame, before any change of that frame reaches the screen: the owner's
    // unit, every start on the drum page, parts over each other for a few moments)
    static const u32 ZERO_REC[REC_WORDS] = {};
    dress(0, 0, 0, ZERO_REC, 0);
}

// version 12: the view set into the picture at a frame before is this frame's: its columns made, painted from now
static void take_next() {
    view = view_next; next_pending = 0;
    if (next_build == 1u) {
        if (cols_version != st.sig) ov_forget();      // another sample: its overview worked out anew
        cols_gain = next_gain; build_columns(where); cols_version = st.sig;
    } else if (next_gain != cols_gain) { cols_gain = next_gain; rows_of_values(); }
    ++st.version;                                     // both pictures painted again with it
}

extern "C" void drumchop_frame(const Op1fFrame* now) OP1F_NAMED("drumchop_frame");
extern "C" void drumchop_frame(const Op1fFrame* now) {
    if (now->bytes < 40u) return;
    const u32 ms = now->ms;
    if (!st.started) { st.started = 1; first_frame(); }
    list_up = now->screen == (u32)SCREEN_DRUM_LIST ? 1u : 0u;
    ride_frame(now);
    if (!an) an = (Analysis*)op1f_memory(CARD, ASK_MEMORY);
    st.disk = now->disk ? 1u : 0u;
    // the keyboard's map, trusted once it is seen holding a key whose down the page saw (lifts and drops then ask both)
    if (!map_live) { const u32 h = noted_held(); if (h && (map_keys_held() & h)) { map_live = 1; op1f_log(3, LOG_FILE, 90, "drumchop: the keyboard's map of keys held follows the keys (%06x)", h); } }
    if (stale_seen != st.stale_said && st.stale_logs < 16u) {
        st.stale_said = stale_seen; ++st.stale_logs;
        op1f_log(2, LOG_FILE, 91, "drumchop: a key noted held was up in the keyboard's map at a lift or drop (%u time(s)): not taken as held", stale_seen);
    }
    // version 8 (the soak's S9B-s2, base 50): a keep owed for the sound's sample is dropped, with the play modes drumchop
    // set, once that sound holds another sample while the page is away (a kit picked in the list): the next key event on
    // the page would otherwise keep the new kit (a write of its records and a long save of its sample)
    // The same kit picked again (its sample the same) rewrites the 24 keys: the keys are watched too, from the last frame
    // the page was up (the soak's S10C-s2)
    // version 8: said in the frame after the keep, whatever the screen (it was said when the page showed again, and
    // then read the kit loaded meanwhile: the soak's S13C-s2 took that for a keep of the new kit)
    if (keep_asked != st.keep_seen) {
        st.keep_seen = keep_asked;
        u32 ours = 0, other = 0, hand = 0;            // version 5: the play modes drumchop set, for the log (a soak checks them)
        if (pm_slot1 == keep_slot + 1u)
            for (u32 k = 0; k < (u32)KEYS; ++k) {
                if (pm_state[k] == PM_OURS) ours |= 1u << k;
                if (pm_state[k] == PM_HAND) hand |= 1u << k;
                if ((peek32(rec_at(keep_slot, k) + 4u * (u32)R_MODE) >> 29) != st.play) other |= 1u << k;
            }
        op1f_log(3, LOG_FILE, 60, "drumchop: drum %u kept: the keys copied into its record %u time(s) (%u refused: not 1.7.3+0's word), the unit asked to keep it: %d; play %u, keys set %06x, at another mode %06x, set by hand %06x",
                 keep_slot + 1u, copied_to_file, copy_refused, keep_answer, st.play, ours, other, hand);
    }
    if (keep_pending && st.sig_slot && !st.drop_job && !now->disk) {
        const u32 ks = st.sig_slot - 1u;
        u32 kh = 0x9e3779b9u;
        for (u32 k = 0; k < (u32)KEYS; ++k) for (u32 i = 1; i <= 3u; ++i) kh = (kh << 7 | kh >> 25) ^ peek32(rec_at(ks, k) + 4u * i);
        if (drum_page_up() && now->page == CARD && now->screen != (u32)SCREEN_DRUM_LIST) keep_keys = kh;   // the list over the page is away
        else if (!keep_keys) keep_keys = kh;           // owed since the page's last frame: the keys as they are now
        else {
            Smp w; const u32 y = locate(w, ks);
            if (y != W_OK || signature(w) != st.sig || kh != keep_keys) {
                keep_pending = 0; keep_soon = 0; keep_keys = 0; pm_forget(); forget_owed();
                op1f_log(3, LOG_FILE, 92, "drumchop: drum %u holds another sample or kit while the page is away: the keep owed for the one before dropped", st.sig_slot);
            }
        }
    }
    // version 10 (seen in its long run): the same kit picked again in the list after a keep (no keep owed, so
    // the watch above was off) rewrote the 24 keys and their modes as the kit has them, and drumchop still counted them as
    // the modes it set (a later chop then took the kit's modes for its own). The keys of the slot whose modes drumchop
    // owns are watched at every frame: rewritten while the page is away or the list is over it, those modes are forgotten.
    if (pm_slot1) {
        const u32 ps = pm_slot1 - 1u;
        u32 ph = 0x9e3779b9u;
        for (u32 k = 0; k < (u32)KEYS; ++k) for (u32 i = 1; i <= 3u; ++i) ph = (ph << 7 | ph >> 25) ^ peek32(rec_at(ps, k) + 4u * i);
        if (ph == 0u) ph = 1u;
        if (drum_page_up() && now->page == CARD && now->screen != (u32)SCREEN_DRUM_LIST) pm_keys = ph;
        else if (pm_keys && ph != pm_keys) {
            pm_forget();
            op1f_log(3, LOG_FILE, 93, "drumchop: drum %u's keys rewritten while the page was away (a kit picked): the play modes drumchop set forgotten", ps + 1u);
        }
    }
    const int up = drum_page_up() && now->page == CARD;
    if (!up) {
        // version 12: the page's picture and its labels made at the first frame after the start, not when the page first
        // comes up (about 9 M cycles, 23 ms, which made the page's first frame the longest of its first second)
        if (!doc_tried) make_doc();
        if (st.was_up) { st.was_up = 0; if (st.chop) leave_chop(0, ms); }
        holds_drop(); st.drum_cancel_seen = drum_cancel;   // version 14: no hold carried over the page's absence
        if (st.drop_job) watch_drop(ms);
        if (st.tail_end && an) { Smp w; const u32 why = locate(w, st.tail_slot); clear_tail(w, why); }
        return;
    }
    if (!doc_tried) make_doc();
    if (doc && !st.stood) st.stood = (u32)op1f_page_stand_in(CARD, ASK_ENGINE, doc);
    const u32 slot = shown_where - (u32)OP1F_PLACE_DRUM;
    fresh_up = !st.was_up || slot != st.slot;
    if (fresh_up) { st.was_up = 1; on_page(slot, ms); holds_drop(); }
    if (!an) return;

    // the sample first (every step below works on this frame's): analysed again when it changes, once it has stayed
    // so for 300 ms (a load rewrites the keys after)
    const u32 why = locate(where, slot);
    if (st.owed && st.owed_slot != slot) forget_owed();
    if (why != W_OK) {
        forget_owed();
        holds_drop();                                 // version 14: no hold kept for a sample not there
        st.autochop = 0;                              // a drop too short to chop (or gone): no chop later on another sample
        if (st.state != S_REFUSED || st.why != why) { st.state = S_REFUSED; st.why = why; ++st.version;
            op1f_log(2, LOG_FILE, 31, "drumchop: drum %u has no sample to show: %u", slot + 1u, why); }
    } else {
        const u32 sig = signature(where);
        // version 11: another drum sound's sample (already loaded) is drawn at once; a sample changed on the sound shown
        // (a kit loading, a drop rendering, over many frames) is drawn once it has settled (its 0.3 s), as TE's page
        // keeps its picture until then (a wave made again while it was written cost up to 67 ms a frame in the soak)
        static u32 prev_slot = 0xffffffffu;
        sig_switched = slot != prev_slot;
        prev_slot = slot;
        // the sample changed under a settled drop of drumchop's with no drop of its own under way: TE's own drop rendered
        // over it (the drop key on T2..T4, or shift and drop). Its end is found anew, never taken from the old drop
        // version 6: only when `sig` is this sound's: another drum sound's page between (its sample's signature in `sig`)
        // is no drop of TE's (the soak's S6B-s1: drumchop's drop on drum 2, drum 1's page, back: the drop's length was lost)
        if (sig != st.sig && st.sig_slot == slot + 1u && (st.state == S_READY || st.state == S_EMPTY) && dropped_of(slot) && !st.drop_job) {
            st.dropped_stale[slot] = st.dropped[slot];
            op1f_log(3, LOG_FILE, 83, "drumchop: drum %u's sample changed with no drop of drumchop's (TE's own drop): its end found anew", slot + 1u);
        }
        if (sig != st.sig || st.state == S_REFUSED || st.state == S_NONE) {
            if (sig != st.sig || st.state != S_SETTLE) {
                st.sig = sig; st.sig_slot = slot + 1u; st.state = S_SETTLE; st.settle_at = ms + 300u; st.has_undo = 0; pm_forget(); forget_owed();
                st.trim_lo = st.trim_hi = 0; st.plan_ok = 0; st.lazy_k0_saved = 0;   // version 16: the trim is the sample's
                // version 11: the KEY view draws the new sample from its memory at once, as TE's page does (the owner,
                // 2026-12-02: drum sounds switched, the wave "glitches around a bit until it loads")
                if (an) { an->stereo = where.stereo; an->frames = where.frames; }
                ++st.version;
            }
        }
        if (st.state == S_SETTLE && (int)(ms - st.settle_at) >= 0) analyse_begin(where, ms);
        if (st.state == S_ANALYSE) analyse_some(where, ms);
        if (st.state == S_READY && st.autochop) {
            st.autochop = 0;
            if (!st.chop) enter_chop();
            plan(where); apply(where);
        }
    }
    watch_drop(ms);
    if (st.tail_end) { if (st.tail_slot == slot) clear_tail(where, why); else { Smp w; const u32 y = locate(w, st.tail_slot); clear_tail(w, y); } }
    copy_paste(ms);
    if (why == W_OK) { holds_frame(ms); snap_key(ms); set_all(ms); }
    // the views
    if (clicks[3] != st.clicks_seen[3]) {
        st.clicks_seen[3] = clicks[3];
        if (!st.chop) enter_chop(); else leave_chop(0, ms);
    }
    if (drum_cancel != st.drum_cancel_seen) {          // version 15: DRUM closes the CHOP view, changing nothing
        st.drum_cancel_seen = drum_cancel;
        if (st.chop) leave_chop(0, ms);
    }
    if (clicks_shift[3] != st.clicks_shift_seen[3]) {
        st.clicks_shift_seen[3] = clicks_shift[3];
        if (st.chop) leave_chop(1, ms);
    }
    if (!st.chop) {
        // the KEY view's mirror of the unit's own page: blue's click shows the fine pitch; ochre's and grey's zoom
        for (u32 i = 0; i < 3u; ++i) {
            if (clicks[i] == st.clicks_seen[i]) continue;
            st.clicks_seen[i] = clicks[i];
            if (i == 0u) st.fine ^= 1u;
            else st.zoom = st.zoom == i ? 0u : i;
            ++st.version;
        }
    } else chop_knobs(ms);
    if (mode_turns != st.mode_turns_seen) {            // the owner turned TE's play mode on the key the page shows
        st.mode_turns_seen = mode_turns;
        if (pm_slot1 == slot + 1u && st.key < (u32)KEYS) pm_state[st.key] = PM_HAND;
    }
    const u32 s = hit_word;
    if (s != st.struck_seen) {
        st.struck_seen = s;
        const u32 k = s & 0xffu;
        if (k != st.key) st.zoom = 0, st.fine = 0;   // the unit's page lets its click go at another key
        st.key = k < (u32)KEYS ? k : 0u;
        ++st.version;
    }
    // the unit's own words, once they have been seen to agree with what the page watched (a key struck, a click):
    // then they win, so the page shows exactly what the unit's own page would
    {
        const u32 ks = peek32(KEY_SHOWN);
        const s32 kn = (s32)peek32(DRUM_CTL_KNOB);
        const s32 mirror = st.zoom == 1u ? 1 : st.zoom == 2u ? 2 : st.fine ? 0 : -1;
        if (!st.key_proved && ks == st.key && st.struck_seen) st.key_proved = 1;
        if (!st.ctl_proved && kn == mirror && kn >= 0) st.ctl_proved = 1;
        if (st.key_proved && ks < (u32)KEYS && ks != st.key) { st.key = ks; ++st.version; }
        if (st.ctl_proved && kn >= -1 && kn <= 3) {
            const u32 fine = kn == 0, zoom = kn == 1 ? 1u : kn == 2 ? 2u : 0u;
            if (fine != st.fine || zoom != st.zoom) { st.fine = fine; st.zoom = zoom; ++st.version; }
        }
        if ((u32)kn != st.ctl_seen || ks != st.key_seen) {
            st.ctl_seen = (u32)kn; st.key_seen = ks;
            if (st.ctl_logs < 24u) {
                ++st.ctl_logs;
                op1f_log(3, LOG_FILE, 70, "drumchop: the unit's page: key %u, knob clicked %d (the page's own: key %u, %d; trusted %u %u)",
                         ks, kn, st.key, mirror, st.key_proved, st.ctl_proved);
            }
        }
    }
    if (st.msg && (int)(ms - st.msg_at) > (int)st.msg_ms) { st.msg = MS_NONE; ++st.version; }
    if (st.state == S_ANALYSE && !st.msg && st.chop) say(MS_ANALYSING, ms);   // version 6: the KEY view draws meanwhile
    if (st.state == S_REFUSED && st.msg != MS_NO_SAMPLE && st.msg != MS_SHORT) say(st.why == W_SHORT ? MS_SHORT : MS_NO_SAMPLE, ms);
    if (st.state == S_EMPTY && st.msg != MS_SHORT) say(MS_SHORT, ms);

    // every key's points: the page follows what the unit's own page changes, and keeps them inside the sample. A key
    // TE's knobs moved past the sample's end (in, out, fine or zoomed; TE lets a key reach the whole 20 s) is brought
    // back to it at once, and after a drop every key is; a key no one moved is left as its kit has it.
    u32 changed = 0;
    // the sample's end the keys are kept inside: after a drop the frames the unit rendered (known in the drop's own frame,
    // before any analysis, so a chop's undo already holds keys inside the cut); else the end the analysis found; a
    // sample under 0.1 s (never analysed) to its frames. None while a new sample settles or is analysed.
    u32 end_at = 0;
    if ((why == (u32)W_OK || why == (u32)W_SHORT) && where.slot == slot) {
        if (dropped_of(slot)) end_at = where.frames;
        else if (st.state == S_READY || st.state == S_EMPTY) end_at = st.limit;
        else if (why == (u32)W_SHORT) end_at = where.frames;
    }
    const int inside = end_at != 0u;
    const u32 lim_e = inside ? q31_of_frame(end_at - 1u, where.stereo) : 0x7fffffffu;
    const u32 lim_s = lim_e > (u32)MIN_Q ? lim_e - (u32)MIN_Q : 0u;
    // version 6: a key's points that changed are TE's knobs' only within 0.6 s of a turn of the ochre or grey knob on this
    // page; any other change (a load rewrites all 24 keys, some time after the sample) is the kit's own and left as it is
    if (point_turns != st.point_turns_seen) { st.point_turns_seen = point_turns; st.points_open_until = ms + 600u; }
    const u32 knobs_moved = (int)(st.points_open_until - ms) > 0 ? 1u : 0u;
    for (u32 k = 0; k < (u32)KEYS; ++k) {
        const u32 a = rec_at(slot, k);
        u32 s0 = peek32(a + 4u * (u32)R_START), e0 = peek32(a + 4u * (u32)R_END);
        const u32 moved = knobs_moved && st.points_slot == slot + 1u && ((s0 ^ st.starts[k]) | (e0 ^ st.ends[k])) != 0u;
        if (inside && (moved || st.clamp_all) && (e0 > lim_e || s0 > lim_s)) {
            write_points(slot, k, s0 > lim_s ? lim_s : s0, e0 > lim_e ? lim_e : e0);
            if (st.clamp_logs < 24u) {
                ++st.clamp_logs;
                op1f_log(3, LOG_FILE, 82, "drumchop: key %u of drum %u brought inside the sample (%u frames): %08x-%08x to %08x-%08x",
                         k + 1u, slot + 1u, end_at, s0, e0, peek32(a + 4u * (u32)R_START), peek32(a + 4u * (u32)R_END));
            }
            s0 = peek32(a + 4u * (u32)R_START); e0 = peek32(a + 4u * (u32)R_END);
            ++st.clamps;
            keep_pending = 1;
        }
        changed |= (s0 ^ st.starts[k]) | (e0 ^ st.ends[k]);
        st.starts[k] = s0; st.ends[k] = e0;
    }
    st.points_slot = slot + 1u;
    if (inside) st.clamp_all = 0;
    pay_tail(where, why);                              // version 6: the memory past the end cleared once drumchop wrote
    // the key's record, for the KEY view
    const u32 at = rec_at(slot, st.key);
    for (u32 i = 0; i < (u32)REC_WORDS; ++i) { const u32 v = peek32(at + 4u * i); changed |= v ^ st.rec[i]; st.rec[i] = v; }
    if (changed) ++st.version;
    // the lazy play head
    u32 head = 0;
    int playing = -1;
    if (st.chop && st.mode == (u32)M_LAZY) playing = key0_voice(&head);
    if (playing >= 0 || st.head_play) { st.head_play = playing >= 0; ++st.version; }

    const u32 shift = now->shift ? 1u : 0u;
    {   // version 16: the option DARK MODE (a base without it answers below 0: off)
        const u32 dk = op1f_option(CARD, OPT_DARK) == 1 ? 1u : 0u;
        if (dk != dark_on) { dark_on = dk; ++st.version; }
    }
    static u32 last_shift = 2u;
    if (shift != last_shift) { last_shift = shift; ++st.version; }
    const u32 ready = st.state == S_READY;
    // version 6: the KEY view is drawn while the sample is analysed, from what is analysed so far (as TE's page shows a
    // kit at once); the header is the key's, with no message. While a new sample settles (0.3 s) the panels stay empty.
    // version 11: and while it settles (0.3 s), from the memory, which is the sound's own (no blank panels between)
    const u32 early = !ready && !st.chop && (st.state == S_ANALYSE || st.state == S_SETTLE) && where.d && where.frames == an->frames ? 1u : 0u;
    const u32 drawn = ready || early;
    // version 11: nothing on the page changes while the analysis goes on (the wave is the memory's, made at once), so the
    // page is held then: the analysis's frames paint nothing (version 10 painted the page whole at every one of them)
    static u32 was_early;
    if (early != was_early) { was_early = early; ++st.version; }
    const u32 waiting = st.state == S_SETTLE || st.state == S_ANALYSE || st.state == S_NONE;
    const u32 msg = st.msg ? st.msg : (!ready ? (st.state == S_REFUSED ? (st.why == W_SHORT ? (u32)MS_SHORT : (u32)MS_NO_SAMPLE)
                                                : (waiting && !st.chop) ? 0u : (u32)MS_ANALYSING) : 0u);

    // version 12: the view set into the picture at a frame before is this frame's: its columns made, painted from now
    if (next_pending && now->frame != next_frame) take_next();
    // version 12: TE's ease into a zoom, at every frame the KEY view is drawn (its time runs on while nothing else
    // changes): the view it lands on is kept for the next frame, as TE keeps its own
    static fl ease_a, ease_b, ease_t;
    static u32 ease_kept;
    fl key_a = 0, key_b = 0;
    te_stamp_take(ms);
    if (drawn && !st.chop) {
        if (st.zoom) {
            fl ta, tb;
            te_view_zoom(st.rec[st.zoom == 1u ? R_START : R_END], cap_of(an->stereo), ta, tb);
            if (!ease_kept) { ease_a = ta; ease_b = tb; }
            te_ease(ease_a, ease_b, ta, tb, ease_t, te_frame_ms(), key_a, key_b);
        } else {
            // the KEY view's own, worked out again only when the key's in or out changed (its floats cost a few
            // thousand cycles a frame otherwise)
            static u32 kv_in = 0xffffffffu, kv_out = 0xffffffffu;
            static fl kv_a, kv_b;
            if (st.rec[R_START] != kv_in || st.rec[R_END] != kv_out) {
                kv_in = st.rec[R_START]; kv_out = st.rec[R_END];
                te_view_key(kv_in, kv_out, kv_a, kv_b);
            }
            key_a = kv_a; key_b = kv_b; ease_t = 0u;
        }
        ease_a = key_a; ease_b = key_b; ease_kept = 1;
        // a new picture only when what is drawn changes: the frames of the view, the rulers' shares (the ease's last
        // frames move the view by a ulp or two, which TE draws again to the same pixels)
        if (st.zoom != view.zoom) ++st.version;
        else if (key_a != view.a || key_b != view.b) {
            TeSpan sp;
            te_span(key_a, key_b, cap_of(an->stereo), (u32)TW, sp);
            const fl si = te_norm(st.rec[R_START]), so0 = te_norm(st.rec[R_END]);
            if (sp.sf != view.sp.sf || sp.ef != view.sp.ef || sp.step != view.sp.step ||
                te_share(si, key_a, key_b) != view.si || te_share(fl_lt(si, so0) ? so0 : si, key_a, key_b) != view.so) ++st.version;
        }
    } else { ease_kept = 0; ease_t = 0u; }

    // the document: groups, texts, rulers (each op1f_ call only where something changed: the base redraws for those)
    static u32 dressed = 0xffffffffu;
    if (dressed != st.version) {
        dressed = st.version;
        if (drawn) {
            View v;
            const u32 frames = an->frames, cap = cap_of(an->stereo);
            // the rulers stand at the record's points (TE's page does not cut them to the sample); the CHOP view's at
            // the sample's
            u32 kin = frame_of_q31(st.rec[R_START], an->stereo), kout = frame_of_q31(st.rec[R_END], an->stereo);
            if (kout < kin) kout = kin;
            v.zoom = 0; v.a = v.b = 0u; v.ri_on = v.ro_on = 1u; v.si = v.so = 0; v.fa0 = v.fa1 = v.fr0 = v.fr1 = 0; v.line_k = 0; v.fade = 3u; v.cl = 0; v.cr = TW;
            if (st.chop) {                               // drumchop's own view: the whole sample, in TE's columns
                if (shift && ready) {                    // version 16: with shift, the trim's rulers and the grey outside it
                    if (plan_now()) { kin = st.plan_lo; kout = st.plan_hi; }
                    else { Smp w = where; w.frames = an->frames; region(w, kin, kout); }
                }
                if (kin > frames) kin = frames;
                if (kout > frames) kout = frames;
                v.sp.sf = 0; v.sp.ef = (s32)frames; v.sp.sff = 0u;
                v.sp.step = fl_div(fl_of_int((s32)frames), fl_of_int((s32)TW));
            } else {                                     // version 11: TE's own view, in its float arithmetic
                const fl a = key_a, b = key_b;            // version 12: the eased view (above)
                v.zoom = st.zoom; v.a = a; v.b = b;
                te_span(a, b, cap, (u32)TW, v.sp);
                // the rulers where TE puts them: its own move of the ruler, the share of the view in 1024ths; each
                // shown while its share lies in 0..1024 (version 12, as TE's page)
                const fl si = te_norm(st.rec[R_START]), so0 = te_norm(st.rec[R_END]);
                const s32 ki = te_share(si, a, b), ko = te_share(fl_lt(si, so0) ? so0 : si, a, b);
                v.xin = te_ruler_of(ki) + 2560; v.xout = te_ruler_of(ko) + 2560;
                v.ri_on = ki >= 0 && ki <= 1024 ? 1u : 0u; v.ro_on = ko >= 0 && ko <= 1024 ? 1u : 0u;
                // version 12: the attack's (or release's) shade and line, as TE's page draws them (fade_ranges)
                v.si = ki; v.so = ko; v.fade = st.rec[R_DIR] & 3u;
                fade_ranges(ki, ko, fl_trunc(fl_mul(te_norm(st.rec[R_ATTACK]), 0x44800000u)), v.fade, v.fa0, v.fa1, v.fr0, v.fr1);
                v.line_k = fl_trunc(fl_mul(te_norm(st.rec[R_ATTACK]), 0x43cccccdu));
                // version 12: TE's grey outside the key is whole columns: column c before the in where 1024 c < 474 i, after
                // the out where 1024 c >= 474 o (its renderer's ranges), never a part of a column
                v.cl = ki <= 0 ? 0 : clampi((474 * ki + 1023) >> 10, 0, TW);
                v.cr = ko <= 0 ? 0 : clampi((474 * ko + 1023) >> 10, 0, TW);
            }
            v.v0 = (u32)v.sp.sf; v.v1 = (u32)v.sp.ef;
            v.kin = kin; v.kout = kout; v.wi = st.rec[R_START]; v.wo = st.rec[R_END];
            if (st.chop) { v.xin = x_of(v, kin); v.xout = x_of(v, kout); }
            const int moved = v.sp.sf != view.sp.sf || v.sp.ef != view.sp.ef || v.sp.step != view.sp.step || v.zoom != view.zoom;
            // version 10: the KEY view's wave drawn with the key's gain, as TE's page does (the CHOP view: the sample);
            // version 11: TE's factor, (gain x gain) x 16384 in its float arithmetic, 1024 at 0 dB
            const u32 gq = st.chop ? 1024u : te_gain_k(st.rec[R_GAIN]);
            const int need = moved || cols_version != st.sig;
            const int steady = sig_switched || st.state == S_ANALYSE || st.state == S_READY || !cols_version;
            if (need && !steady) ++st.version;          // the memory still being written: the picture kept
            else {
                // version 12: into the picture now, painted from the next frame (above)
                if (need || gq != cols_gain || !same_view(v, view)) {
                    view_next = v; next_pending = 1; next_frame = now->frame; next_gain = gq; next_build = need ? 1u : 0u;
                    if (fresh_up) take_next();   // version 15: the page's first frame painted whole, not black panels
                    move_x(node[G_RI], (s32)v.xin - 2560);
                    move_x(node[G_RU], (s32)v.xout - 2560);
                    place_shade(v);
                }
            }
        }
        dress(shift, st.chop, st.key, st.rec, msg);
        if (msg) text("ms", MSG_WORDS[msg], OP1F_LEFT);
        else if (st.chop) set_chop_texts(shift && ready);
        else set_texts(st.rec, st.key, shift);
        if (!st.chop && shift) { turn_needle(needle_pan, st.rec[R_PAN]); turn_needle(needle_ab, st.rec[R_PAN]); }
    }

    // painting: over a page drawn whole always; over a held one only when nothing changed since that picture was
    // painted (then nothing is painted at all). A change asks two whole frames, painted as they come.
    void* cv = now->canvas;
    const u32 pic = op1f_frame_picture(now);
    const u32 held = op1f_frame_held(now);
    const int moving = st.head_play;
    u32 redraw = 0;
    if (cv && drawn) {
        if (!held) {
            paint_panels(cv, shift);
            if (dark_on) paint_dark(cv);                 // version 16: dark mode
            if (st.chop) paint_seams(cv);
            if (st.chop && shift && plan_now() && points_n() && st.pick < cuts.n) {   // version 16: the point picked, red
                const int x = x_of(view, cuts.at[st.pick]) >> 10;
                op1f_paint_box(cv, x, LTOP, 2, LBOT - LTOP, C_HEAD);
                op1f_paint_box(cv, x, RTOP, 2, RBOT - RTOP, C_HEAD);
            }
            if (!st.chop && !shift && !msg) paint_overview(cv, view.kin, view.kout);
            if (moving) {
                const int x = x_of(view, head) >> 10;
                op1f_paint_box(cv, x, LTOP, 2, LBOT - LTOP, C_HEAD);
                op1f_paint_box(cv, x, RTOP, 2, RBOT - RTOP, C_HEAD);
            }
            st.painted[pic] = st.version;
        } else if (st.painted[pic] != st.version) redraw = 1;
    }
    if (!moving) op1f_page_hold(CARD, redraw);         // a moving play head: every frame drawn whole
}
