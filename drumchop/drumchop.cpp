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
enum { VERSION = 9 };
#define DRUMCHOP_4 1                                     // version marks for the page's host checks, which also run on version 3's source
#define DRUMCHOP_5 1                                     // and on version 4's (archive/drumchop-4-source-2026-11-28)
#define DRUMCHOP_6 1                                     // and on version 5's (archive/drumchop-5-source-2026-11-28)
enum { ASK_ENGINE = 0, ASK_MEMORY = 1, ASK_OPTIONS = 2, SLOTS = 8 };
// Version 6: the ride asked for every drum sound on the drum sampler (above). The option KITS (the card's only option):
// 0 ALL, 1 PICKED. The drum's engine type word and the drum's pick, whose entry is the base's (base 43, D1): the id the
// base registers its drum engine as (entry 32 of `drum_types`, the base's log line says it at every start).
enum { OPT_KITS = 0, KITS_ALL = 0, KITS_PICKED = 1, ENGINE_ID = 32, TYPE_SAMPLER = 9 };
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
static volatile u32 snap_asked;             // shift and the orange click in the KEY view: the key's points to zero crossings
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
    // every other event on the page comes on the key thread: the place to ask the unit to keep what was written
    // (not at a turn: the CHOP view writes at every step, and the unit writes the whole sample at each keep; but the
    // first turn after a drop's tail was cleared may, so the cut and its silence reach the sound's file soon)
    if (e->thread == (u32)OP1F_KEY_THREAD && e->what != (u32)OP1F_UP && (e->what != (u32)OP1F_TURN || keep_soon)) ask_keep();
    const int shift = e->what == (u32)OP1F_DOWN_SHIFT || e->shift != 0;
    if (e->what == (u32)OP1F_TURN) {
        if (e->key == 3u && !view_chop && !shift) mode_turns = mode_turns + 1u;   // TE's orange knob: the key's play mode, by hand
        if ((e->key == 1u || e->key == 2u) && !view_chop && !shift) point_turns = point_turns + 1u;   // TE's in or out point
        if (e->key > 3u || !view_chop) return 0;      // KEY view: the unit's drum sampler edits the key
        knob_turn[e->key] = knob_turn[e->key] + e->turn;
        return 1;
    }
    const u32 i = e->key - 54u;                       // the knobs' clicks: keys 54..57
    if (i < 4u) {
        if (view_chop) {
            if (down) { if (shift) clicks_shift[i] = clicks_shift[i] + 1u; else clicks[i] = clicks[i] + 1u; }
            return 1;
        }
        if (i == 3u && down && !shift) { clicks[3] = clicks[3] + 1u; return 1; }   // orange: the CHOP view
        if (i == 3u && down && shift) { snap_asked = snap_asked + 1u; return 1; }   // shift + orange: snap the key
        if (down && !shift) clicks[i] = clicks[i] + 1u;   // watched: the unit's own page does its part too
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
           MS_TOO_LONG, MS_NOT_RIDING, MS_DROP_FAILED, MS_NOT_NOW, MS_COUNT };
static const char* const MSG_WORDS[MS_COUNT] = { "", "analysing", "no sample", "too short", "nothing lifted", "drop refused",
                                        "dropping", "undone", "copied", "pasted", "nothing copied", "busy, again",
                                        "disk mode", "kept", "snapped", "first 20 s", "first 12 s", "cut too long",
                                        "not drum chop", "drop failed", "not now, again" };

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
    u32 clip[REC_WORDS], has_clip, copy_seen, paste_seen, snap_seen;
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
} st;

static Analysis* an;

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

static void pm_forget() { pm_slot1 = 0; for (u32 k = 0; k < (u32)KEYS; ++k) { pm_state[k] = PM_KIT; pm_mark[k] = 0; } }

// The play mode for key k of the slot, at a chop.
static void set_play(u32 slot, u32 k, u32 play) {
    if (pm_slot1 != slot + 1u) { pm_forget(); pm_slot1 = slot + 1u; }
    const u32 at = rec_at(slot, k) + 4u * (u32)R_MODE;
    const u32 cur = peek32(at), word = (2u * play + 1u) << 28;
    if (pm_state[k] == PM_HAND && !play_chosen) return;                                        // the owner's own: left so
    if ((cur >> 29) != play) poke32(at, word);
    pm_state[k] = PM_OURS;
    pm_mark[k] = peek32(at);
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

// The cuts of the CHOP view's settings, snapped; the slices and the keys' map.
static void plan(const Smp& whole) {
    Smp w = whole;                                 // the sample to its end: nothing past it is cut or played
    const u32 frames = an->frames;
    if (w.frames > frames) w.frames = frames;
    if (st.mode == (u32)M_TRANSIENT) chop_transient(*an, st.sens, frames_of_ms(st.gap_ms), cuts);
    else if (st.mode == (u32)M_EVEN) chop_even(frames, st.parts, cuts);
    else if (st.mode == (u32)M_BEAT) chop_beat(frames, tempo_beat8(), st.note, cuts);
    else {                                           // LAZY: the taps alone (each slice from a tap to the next), each
        cuts.n = 0;                                  // moved onto the hit it meant
        const u32 n = taps_n;
        for (u32 i = 0; i < n && i < (u32)CUTS_MOST; ++i) {
            const u32 c = lazy_cut(w, taps_at[i]);
            if (c < frames) cuts_add(cuts, c, frames_of_ms(20));
        }
    }
    const s16* d = w.d;
    if (st.mode == (u32)M_TRANSIENT)
        for (u32 i = 1; i < cuts.n; ++i) cuts.at[i] = refine_onset(d, w.stereo, frames, cuts.at[i]);
    else if (st.mode != (u32)M_LAZY)
        for (u32 i = 1; i < cuts.n; ++i) cuts.at[i] = snap(w, cuts.at[i]);
    slices_of(an, cuts, frames, slices);
    map_keys(slices, st.mode == (u32)M_LAZY ? (u32)MAP_ORDER : st.map, st.seed, st.mode == (u32)M_LAZY ? 1u : 0u, keymap);
}

// Writes the plan onto the 24 keys of the slot (LAZY: key 0 the whole sample), and the play mode for all unless KEEP.
static void apply(const Smp& w) {
    take_undo(w.slot);
    const u32 stereo = w.stereo;
    // LAZY with no tap yet: only the lowest key (the whole sample) is written; the others keep what they had
    const u32 last = (st.mode == (u32)M_LAZY && slices.n == 0u) ? 1u : (u32)KEYS;
    for (u32 k = 0; k < last; ++k) {
        u32 s = 0, e = an->frames;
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
       G_P0, G_P1, G_P2, G_P3, G_Q0, G_Q1, G_Q2, G_Q3, G_S0, G_S1, G_S2, G_S3, G_IC, G_COUNT };
// tn and ms are text parts: once a text is set the part is a label, so each is shown and hidden through a group of
// its own (tnw, msw); hk, hs and hc hold their texts the same way
static const char* const GROUP[G_COUNT] = { "hk", "hs", "hc", "pmg", "tnw", "msw", "ri", "ru", "cl", "cr", "cm", "ca", "cb",
                                            "pn", "ab", "df", "dr", "p0", "p1", "p2", "p3", "q0", "q1", "q2", "q3",
                                            "s0", "s1", "s2", "s3", "ic" };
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

// The gain word (0x20000000 = 0 dB) in whole dB, rounded: 20 log10 of the ratio, from log2 by a table.
static s32 db_of_gain(u32 g) {
    if (g == 0u) return -99;
    s32 e = 0;                                        // log2(g / 2^29) = e + log2(m), m in [1, 2)
    u32 m = g;
    while (m >= 0x40000000u) { m >>= 1; ++e; }
    while (m < 0x20000000u) { m <<= 1; --e; }
    // log2(1 + x) for x in sixteenths, x 256
    static const u16 L2[17] = { 0, 22, 44, 63, 82, 100, 118, 134, 150, 165, 179, 193, 207, 220, 232, 244, 256 };
    const u32 i = (m - 0x20000000u) >> 25;           // 0..15
    const u32 fr = (m >> 17) & 0xffu;                // the rest, in 256ths of a sixteenth
    const s32 l2 = e * 256 + (s32)L2[i] + (s32)(((u32)(L2[i + 1] - L2[i]) * fr) >> 8);   // log2 x 256
    // TE's page shows 40 log10 of the word against 0 dB, cut toward 0 (aeroplane's 6498 -> -4, 6958 -> -2: stock3):
    // dB x 10 = l2 / 256 x 120.41 = l2 x 602 / 1280, then whole dB toward 0
    const u32 mag = (u32)(l2 < 0 ? -l2 : l2) * 602u / 1280u;
    const s32 db = (s32)div10(mag);
    return l2 < 0 ? -db : db;
}


// sin of 0..90 degrees in 32 steps, x 1024
static const u16 SIN32[33] = { 0, 50, 100, 150, 200, 249, 297, 345, 392, 438, 483, 526, 569, 610, 650, 688, 724, 759,
                               792, 822, 851, 878, 903, 926, 946, 964, 980, 993, 1004, 1013, 1019, 1023, 1024 };
// sin and cos (x 1024) of an angle in 128ths of a right angle, -512..512
static void sincos128(s32 a, s32& sn, s32& cs) {
    const s32 sign = a < 0 ? -1 : 1;
    s32 t = a < 0 ? -a : a;
    if (t > 128 * 4) t = 128 * 4;
    s32 q = t >> 7, r = t & 127;                      // quadrant, and 0..127 in it
    s32 s0, c0;
    {
        const s32 i = r >> 2, f = r & 3;
        const s32 s_a = SIN32[i] + (((s32)SIN32[i + 1] - (s32)SIN32[i]) * f >> 2);
        const s32 c_a = SIN32[32 - i] + (((s32)SIN32[32 - i - (i < 32 ? 1 : 0)] - (s32)SIN32[32 - i]) * f >> 2);
        s0 = s_a; c0 = c_a;
    }
    if (q == 0) { sn = s0; cs = c0; }
    else if (q == 1) { sn = c0; cs = -s0; }
    else if (q == 2) { sn = -s0; cs = -c0; }
    else { sn = -c0; cs = s0; }
    sn *= sign;
}

// A needle of the pan dial turned to the pan word: the middle upright, the ends about 155 degrees either side.
static void turn_needle(void* part, u32 pan) {
    if (!part) return;
    const s32 off = (s32)(pan >> 16) - 0x4000;        // -16384..16383
    const s32 a = (off * 220) >> 14;                  // 155 degrees at the ends (stock2's shots) = 220 128ths
    s32 sn, cs;
    sincos128(a, sn, cs);
    // about the dial's middle (173.558, 18.35): x' = cs x - sn y + e, y' = sn x + cs y + f (in 1024ths)
    const s32 cx = 177723, cy = 18790;                // the middle x 1024
    const s32 e = cx - ((cs * cx - sn * cy) >> 10);
    const s32 f = cy - ((sn * cx + cs * cy) >> 10);
    const int m[9] = { (int)cs, (int)sn, 0, (int)-sn, (int)cs, 0, (int)e, (int)f, 1024 };
    op1f_move(part, m);
}

static void move_x(void* part, s32 x1024) {
    if (!part) return;
    const int m[9] = { 1024, 0, 0, 0, 1024, 0, (int)x1024, 0, 1024 };
    op1f_move(part, m);
}

// ---------------------------------------------------------------- the view's geometry
enum { PX0 = 3, PW = 475, LTOP = 40, LBOT = 125, RTOP = 130, RBOT = 215, HALF = 42, OVX = 159, OVW = 264, OVY = 18,
       OVH = 10, BOX_TOP = 9, BOX_BOT = 29 };
static const u32 C_WAVE = OP1F_COLOUR(0x1e, 0x25, 0x2b),
                 C_LIGHT = OP1F_COLOUR(0xcd, 0xd0, 0xc2), C_SEAM = OP1F_COLOUR(0x00, 0x00, 0x00),
                 C_HEAD = OP1F_COLOUR(0xe5, 0x28, 0x17);
static const u8 CORNER[5] = { 3, 2, 1, 1, 0 };   // the panels' round corners: rows left out at the first five columns

struct View { u32 v0, v1; u32 kin, kout; int xin, xout; u32 zoom; };
static View view;
static u8 col_top[2][PW], col_bot[2][PW];       // each column's bar, rows from the panel's top
static u8 ov_top[OVW], ov_bot[OVW];
static u32 cols_version;

// x (in 1024ths of a pixel) of frame f in the view
static s32 x_of(const View& v, u32 f) {
    if (f <= v.v0) return (s32)(PX0 * 1024 - 512);
    const u32 span = v.v1 - v.v0;
    if (span == 0u) return (s32)(PX0 * 1024 - 512);
    u32 d = f - v.v0;
    if (d > span) d = span;
    // 2.5 + d x 475 / span, in 1024ths: d x 475 fits 32 bits for d under 9 M frames
    const u32 px = udiv(d * (u32)PW, span);
    const u32 frac = udiv((d * (u32)PW - px * span) << 10 >> 0, span);
    return (s32)(2560 + (px << 10) + (frac > 1023u ? 1023u : frac));
}

static void column_range(const View& v, u32 c, u32& f0, u32& f1) {
    const u32 span = v.v1 - v.v0;
    f0 = v.v0 + udiv(c * span, (u32)PW) ;
    f1 = v.v0 + udiv((c + 1u) * span, (u32)PW);
    if (f1 <= f0) f1 = f0 + 1u;
}

// Each column's least and greatest, read from the peaks, or from the sample where a column is short. `upto`: the frames
// analysed so far (version 6 draws the KEY view while the analysis runs): past them a column is read from the sample when
// it is short (256 frames or fewer), else left flat until the analysis reaches it; the strip the same by hops.
enum { EARLY_READ = 256 };
static void build_columns(const Smp& w, u32 upto) {
    const s16* d = w.d;
    for (u32 c = 0; c < (u32)PW; ++c) {
        u32 f0, f1;
        column_range(view, c, f0, f1);
        for (u32 ch = 0; ch < 2u; ++ch) {
            s32 lo = 0, hi = 0;
            if (f0 >= w.frames) { lo = hi = 0; }
            else if (f1 - f0 >= (u32)PEAK && (f1 <= upto || f1 - f0 > (u32)EARLY_READ)) {
                if (f1 <= upto) peaks_range(*an, ch, f0, f1, lo, hi);
                else lo = hi = 0;                        // not analysed yet: flat until it is
            } else {
                lo = 32767; hi = -32768;
                const u32 e = f1 < w.frames ? f1 : w.frames;
                const u32 sh = w.stereo, step = 1u + sh;
                const s16* p = d + (f0 << sh) + (ch & sh);        // this channel (mono: the one) of frame f0
                for (u32 n = e - f0; n != 0u; --n, p += step) {
                    const s32 x = *p;
                    if (x < lo) lo = x;
                    if (x > hi) hi = x;
                }
            }
            s32 top, bot;
            if (view.zoom) {                              // a frame a column: filled from the middle to the sample
                const s32 v = (lo + hi) >> 1;
                const s32 y = 42 - ((v * HALF) >> 15);
                top = v >= 0 ? y : 42; bot = v >= 0 ? 42 : y;
            } else {                                      // the drum sampler's bars: the column's greatest swing, both ways
                const s32 amp = ((hi > -lo ? hi : -lo) * HALF) >> 15;
                top = 42 - amp; bot = 42 + amp;
            }
            top = clampi(top, 0, 84); bot = clampi(bot, 0, 84);
            if (bot < top) bot = top;
            col_top[ch][c] = (u8)top; col_bot[ch][c] = (u8)(bot + 1);
        }
    }
    // the overview: the slot's whole capacity over 264 columns (as TE's strip: a sample shorter than 20 s ends before
    // the strip does), each column's mean level x 10 px (fitted to stock's strips of two kits: within 1.4 px)
    const u32 cap = cap_of(w.stereo);
    for (u32 c = 0; c < (u32)OVW; ++c) {
        const u32 f0 = udiv(c * (cap >> 4), (u32)OVW) << 4, f1 = udiv((c + 1u) * (cap >> 4), (u32)OVW) << 4;
        u32 h0 = f0 / (u32)HOP, h1 = f1 / (u32)HOP;
        if (h1 <= h0) h1 = h0 + 1u;
        if (h1 > an->hops) h1 = an->hops;
        if (h1 > upto / (u32)HOP) h1 = upto / (u32)HOP;   // the hops analysed so far
        s32 amp = 0;
        if (h0 < h1) {
            u32 sum = 0;
            for (u32 h = h0; h < h1; ++h) sum += an->en[h];
            const u32 mean = udiv(sum, (h1 - h0) * 16u);          // the hops keep sum |mix| >> 4 a 64 frames
            amp = (s32)((mean * (u32)OVH) >> 15);
        }
        if (amp > OVH) amp = OVH;
        ov_top[c] = (u8)(OVY - amp); ov_bot[c] = (u8)(OVY + amp + 1);
    }
}

// ---------------------------------------------------------------- painting
static inline int corner_rows(u32 c) {
    if (c < 5u) return CORNER[c];
    if (c >= (u32)PW - 5u) return CORNER[(u32)PW - 1u - c];
    return 0;
}

// The channel letters' boxes (L above, R below): the waves leave them alone, so the unit's own letters show.
enum { LETTER_X0 = 5, LETTER_X1 = 18, LETTER_DY0 = 2, LETTER_DY1 = 17 };
static inline int letter_rows(int x, int top, int& y0, int& y1) {
    if (x < LETTER_X0 || x > LETTER_X1) return 0;
    y0 = top + LETTER_DY0; y1 = top + LETTER_DY1;
    return 1;
}

static void bar(void* cv, int x, int y0, int y1, int top, unsigned colour) {
    int a, b;
    if (letter_rows(x, top, a, b) && y0 < b && y1 > a) {   // the bar, around the letter's box
        if (y0 < a) op1f_paint_box(cv, x, y0, 1, a - y0, colour);
        if (y1 > b) op1f_paint_box(cv, x, b, 1, y1 - b, colour);
        return;
    }
    if (y1 > y0) op1f_paint_box(cv, x, y0, 1, y1 - y0, colour);
}

static void paint_panels(void* cv) {
    const int rin0 = (view.xin >> 10) - 1, rout0 = (view.xout >> 10) - 1;   // the rulers' columns (x - 1 .. x + 1)
    for (u32 c = 0; c < (u32)PW; ++c) {
        const int x = (int)PX0 + (int)c;
        if ((x >= rin0 && x <= rin0 + 2) || (x >= rout0 && x <= rout0 + 2)) continue;
        const int inset = corner_rows(c);
        for (u32 ch = 0; ch < 2u; ++ch) {
            const int top = ch ? RTOP : LTOP, bot = ch ? RBOT : LBOT;
            int y0 = top + col_top[ch][c], y1 = top + col_bot[ch][c];
            if (y0 < top + inset) y0 = top + inset;
            if (y1 > bot - inset) y1 = bot - inset;
            bar(cv, x, y0, y1, top, C_WAVE);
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

static void place_shade() {
    const s32 left = 2560, right = 477 * 1024 + 512;
    shade(G_S0, left, view.xin); shade(G_S2, left, view.xin);
    shade(G_S1, view.xout, right); shade(G_S3, view.xout, right);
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
        bar(cv, x, LTOP, LBOT, LTOP, C_SEAM);
        bar(cv, x, RTOP, RBOT, RTOP, C_SEAM);
    }
}

static void paint_overview(void* cv, u32 kin, u32 kout) {
    const u32 cap = cap_of(an->stereo);
    int bx0 = (int)OVX + (int)udiv((kin >> 4) * (u32)OVW, cap >> 4);
    int bx1 = (int)OVX + (int)udiv((kout >> 4) * (u32)OVW, cap >> 4);
    if (bx1 < bx0 + 2) bx1 = bx0 + 2;
    op1f_paint_box(cv, bx0, BOX_TOP, bx1 - bx0, BOX_BOT - BOX_TOP, C_LIGHT);
    for (u32 c = 0; c < (u32)OVW; ++c) {
        const int x = (int)OVX + (int)c;
        const int inbox = x >= bx0 && x < bx1;
        if (ov_bot[c] > ov_top[c]) op1f_paint_box(cv, x, ov_top[c], 1, ov_bot[c] - ov_top[c], inbox ? C_WAVE : C_LIGHT);
    }
}

// ---------------------------------------------------------------- the page's parts, set from the state
static void set_texts(const u32* r, u32 key, u32 shift) {
    char b[24];
    // the key's note: f2 .. e4
    {
        char* p = put_s(b, NAME[key % 12u]);
        put_u(p, key < 7u ? 2u : key < 19u ? 3u : 4u);
        text("tn", b, OP1F_LEFT);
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
    } else {
        put_u(b, (u32)mulhi(r[R_ATTACK] & 0x7fffffffu, 200u));   // 0..99
        text("tf", b, OP1F_LEFT);
        put_signed(b, db_of_gain(r[R_GAIN]));
        text("tg", b, OP1F_LEFT);
    }
}

static void set_chop_texts() {
    char b[24];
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
    const int pm_on = !msg && ((key_view && !shift) || (chop && st.play < 4u));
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
    // drumchop's mark: TE's level bars beside the strip, so the KEY view is told from the stock drum sampler's page at a
    // glance; it gives way to a message and to the fine pitch (the blue click), which reach its place (the CHOP view's
    // header is drumchop's own: no mark there)
    show(G_IC, key_view && !msg && !(!shift && st.fine));
    show(G_RI, st.state != S_READY || view.zoom != 2u);
    show(G_RU, st.state != S_READY || view.zoom != 1u);
    st.logs |= 0x80000000u;                           // from here on show() skips what is already so
}

// ---------------------------------------------------------------- the frame
static Smp where;

static COLD void first_frame() {
    op1f_log(3, LOG_FILE, 1, "drumchop: version %u runs: the drum sampler's page, and a chop of its sample onto the 24 keys (%s)",
             (u32)VERSION, op1f_drum_engine_1 && op1f_hold_1 ? "base 43" : "?");
    st.mode = M_TRANSIENT; st.sens = 50; st.parts = 8; st.note = 2; st.map = MAP_ORDER; st.play = 0; st.seed = 0x2545f491u;   // play 0: TE's gate (version 5; 4 was KEEP)
    st.gap_ms = 60;
}

static COLD void on_page(u32 slot, u32 ms) {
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

static void chop_knobs(u32 ms) {
    int changed = 0;
    int s = steps(0);
    if (s) {
        const s32 m = clampi((s32)st.mode + s, 0, (s32)MODES - 1);
        if ((u32)m != st.mode) {
            if (st.mode == (u32)M_LAZY || (u32)m == (u32)M_LAZY) taps_n = 0;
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
    (void)ms;
}

static void leave_chop(u32 undo, u32 ms) {
    if (undo) { put_undo(st.slot); say(MS_UNDONE, ms); }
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
    for (u32 i = 0; i < 4u; ++i) { st.rest[i] = 0; st.turned_seen[i] = knob_turn[i]; }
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
static void snap_key(u32 ms) {
    const u32 a = snap_asked;
    if (a == st.snap_seen) return;
    st.snap_seen = a;
    if (st.state != S_READY || where.frames != st.analysed || where.stereo != an->stereo) return;
    const u32 at = rec_at(st.slot, st.key);
    const u32 st_ = an->stereo;
    Smp w = where;                                  // the sample to its end
    w.frames = an->frames;
    const u32 s0 = frame_of_q31(peek32(at + 4u * (u32)R_START), st_), e0 = frame_of_q31(peek32(at + 4u * (u32)R_END), st_);
    const u32 s1 = nearest_zero(w, s0 < w.frames ? s0 : w.frames - 1u), e1 = nearest_zero(w, e0 < w.frames ? e0 : w.frames - 1u);
    take_undo(st.slot);
    write_points(st.slot, st.key, q31_of_frame(s1, st_), q31_of_frame(e1 > s1 ? e1 : s1 + 1u, st_));
    keep_pending = 1;
    say(MS_SNAPPED, ms);
    op1f_log(3, LOG_FILE, 51, "drumchop: key %u of drum %u snapped: %u-%u to %u-%u", st.key + 1u, st.slot + 1u, s0, e0, s1, e1);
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
        if (pm_slot1 == st.slot + 1u) { pm_state[k] = PM_HAND; pm_mark[k] = st.clip[R_MODE]; }   // the pasted mode is the owner's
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
    const int up = drum_page_up() && now->page == CARD;
    if (!up) {
        if (st.was_up) { st.was_up = 0; if (st.chop) leave_chop(0, ms); }
        if (st.drop_job) watch_drop(ms);
        if (st.tail_end && an) { Smp w; const u32 why = locate(w, st.tail_slot); clear_tail(w, why); }
        return;
    }
    if (!doc_tried) {
        doc_tried = 1;
        doc = op1f_picture(CARD, "drumchop.svg");
        if (doc) for (u32 g = 0; g < (u32)G_COUNT; ++g) node[g] = op1f_node(doc, GROUP[g]);
        if (doc) { needle_pan = op1f_node(doc, "pm"); needle_ab = op1f_node(doc, "an"); }
        op1f_log(3, LOG_FILE, 3, "drumchop: the page's picture %s", doc ? "made on the unit from its own drum2.svg" : "not made: the blank page");
    }
    if (doc && !st.stood) st.stood = (u32)op1f_page_stand_in(CARD, ASK_ENGINE, doc);
    const u32 slot = shown_where - (u32)OP1F_PLACE_DRUM;
    if (!st.was_up || slot != st.slot) { st.was_up = 1; on_page(slot, ms); }
    if (!an) return;

    // the sample first (every step below works on this frame's): analysed again when it changes, once it has stayed
    // so for 300 ms (a load rewrites the keys after)
    const u32 why = locate(where, slot);
    if (st.owed && st.owed_slot != slot) forget_owed();
    if (why != W_OK) {
        forget_owed();
        st.autochop = 0;                              // a drop too short to chop (or gone): no chop later on another sample
        if (st.state != S_REFUSED || st.why != why) { st.state = S_REFUSED; st.why = why; ++st.version;
            op1f_log(2, LOG_FILE, 31, "drumchop: drum %u has no sample to show: %u", slot + 1u, why); }
    } else {
        const u32 sig = signature(where);
        // the sample changed under a settled drop of drumchop's with no drop of its own under way: TE's own drop rendered
        // over it (the drop key on T2..T4, or shift and drop). Its end is found anew, never taken from the old drop
        // version 6: only when `sig` is this sound's: another drum sound's page between (its sample's signature in `sig`)
        // is no drop of TE's (the soak's S6B-s1: drumchop's drop on drum 2, drum 1's page, back: the drop's length was lost)
        if (sig != st.sig && st.sig_slot == slot + 1u && (st.state == S_READY || st.state == S_EMPTY) && dropped_of(slot) && !st.drop_job) {
            st.dropped_stale[slot] = st.dropped[slot];
            op1f_log(3, LOG_FILE, 83, "drumchop: drum %u's sample changed with no drop of drumchop's (TE's own drop): its end found anew", slot + 1u);
        }
        if (sig != st.sig || st.state == S_REFUSED || st.state == S_NONE) {
            if (sig != st.sig || st.state != S_SETTLE) { st.sig = sig; st.sig_slot = slot + 1u; st.state = S_SETTLE; st.settle_at = ms + 300u; st.has_undo = 0; pm_forget(); forget_owed(); }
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
    if (why == W_OK) snap_key(ms);
    // the views
    if (clicks[3] != st.clicks_seen[3]) {
        st.clicks_seen[3] = clicks[3];
        if (!st.chop) enter_chop(); else leave_chop(0, ms);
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
    static u32 last_shift = 2u;
    if (shift != last_shift) { last_shift = shift; ++st.version; }
    const u32 ready = st.state == S_READY;
    // version 6: the KEY view is drawn while the sample is analysed, from what is analysed so far (as TE's page shows a
    // kit at once); the header is the key's, with no message. While a new sample settles (0.3 s) the panels stay empty.
    const u32 early = !ready && !st.chop && st.state == S_ANALYSE && where.frames == an->frames ? 1u : 0u;
    const u32 drawn = ready || early;
    if (early) ++st.version;                           // the columns grow as the analysis goes on
    const u32 waiting = st.state == S_SETTLE || st.state == S_ANALYSE || st.state == S_NONE;
    const u32 msg = st.msg ? st.msg : (!ready ? (st.state == S_REFUSED ? (st.why == W_SHORT ? (u32)MS_SHORT : (u32)MS_NO_SAMPLE)
                                                : (waiting && !st.chop) ? 0u : (u32)MS_ANALYSING) : 0u);

    // the document: groups, texts, rulers (each op1f_ call only where something changed: the base redraws for those)
    static u32 dressed = 0xffffffffu;
    if (dressed != st.version) {
        dressed = st.version;
        if (drawn) {
            View v;
            const u32 frames = an->frames;
            u32 kin = frame_of_q31(st.rec[R_START], an->stereo), kout = frame_of_q31(st.rec[R_END], an->stereo);
            if (kin > frames) kin = frames;
            if (kout > frames) kout = frames;
            if (kout < kin) kout = kin;
            v.zoom = 0;
            if (st.chop) { v.v0 = 0; v.v1 = frames; }
            else if (st.zoom) {                          // the unit's zoom on the in or out point: a frame a pixel
                const u32 p = st.zoom == 1u ? kin : kout;
                v.v0 = p > 244u ? p - 244u : 0u;
                v.v1 = v.v0 + (u32)PW;
                v.zoom = st.zoom;
            } else {
                const u32 len = kout - kin, m = len / 10u;
                v.v0 = kin > m ? kin - m : 0u;               // cut at the start only: TE's page shows past the end
                v.v1 = kout + m;
                if (v.v1 <= v.v0 + 32u) v.v1 = v.v0 + 32u;
            }
            v.kin = kin; v.kout = kout;
            v.xin = x_of(v, kin); v.xout = x_of(v, kout);
            const int moved = v.v0 != view.v0 || v.v1 != view.v1 || v.zoom != view.zoom;
            view = v;
            if (moved || cols_version != st.sig || early) { build_columns(where, ready ? st.analysed : st.analyse_from); cols_version = early ? 0u : st.sig; }
            move_x(node[G_RI], (s32)view.xin - 2560);
            move_x(node[G_RU], (s32)view.xout - 2560);
            place_shade();
        }
        dress(shift, st.chop, st.key, st.rec, msg);
        if (msg) text("ms", MSG_WORDS[msg], OP1F_LEFT);
        else if (st.chop) set_chop_texts();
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
            paint_panels(cv);
            if (st.chop) paint_seams(cv);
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
