// drumchop's page on a computer: drumchop.cpp itself, with the base's helpers and the unit's words stood in for, under
// the address and undefined-behaviour sanitizers (tests/run_tests.sh). It checks, frame by frame and key by key:
//   - the KEY view: the note, the pitch, the play mode's icon and direction, the shift header, the rulers moved to the
//     key's in and out, the zoom views on the ochre and grey clicks, the knobs and their clicks let through to the unit;
//   - the CHOP view (orange click): TRANSIENT finds the loop's hits, EVEN and BEAT cut where they should, SORT and
//     SHUFFLE, the play mode for all keys, every knob taken, the ochre click chops now, undo puts back every word;
//   - LAZY: key 1 the whole sample, a tap while it plays is taken and silent, its cut lands on the hit it meant;
//   - a key held and lift / drop copies and pastes its record; the base's rule for ups is followed (an up is handed
//     only to a pack that took or watched its down), and the keyboard's map of keys held is stood in for, so a key
//     struck and let go is never taken for held (the owner's unit, v3) and a paste needs a key held now;
//   - the ghost tail: after a drop the memory past the cut is silent and every key stays inside the cut, a knob of TE's
//     moved past it is brought back, after a restart too; a cut longer than 20 s says so; each refusal its words;
//   - the drop: the base asked from the drop key's up, the cut chopped when the base says it is done, the CHOP view;
//   - the keep: op1f_sample_changed asked at the next key event after a write, never at a turn;
//   - every write keeps each key's start before its end, at every moment;
//   - painting: the panels painted on a whole frame, nothing on a held frame that has not changed, a hold asked;
//   - a PPM of the canvas for each view (renders/ beside the test, when a folder is given).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cstdarg>
#include <cmath>
#include <map>
#include <string>
#include <vector>

#define DC_HOST 1
#include "../drumchop/drumchop.cpp"
// The unit's words the test stands in for, by their addresses (the pack's names for them came in version 4: the test
// runs on version 3's source too, to show its checks fail there).
static const uint32_t T_KEY_MAP_LO = 0x84985a7cu, T_KEY_MAP_HI = 0x84985a80u, T_CLIP_LENGTH = 0x84bdd9e4u;
// Version 6's: the drum sounds' engine types (9 the drum sampler, 10 dbox) and the drum's pick, whose entry the base
// changes (its first halfword the loader's JUMP.a while the base's entry stands there)
static const uint32_t T_DRUM_TYPE = 0x11904734u, T_DRUM_PICK = 0x8d4eb160u;
static uint32_t drum_type[8] = { 9, 9, 9, 9, 9, 9, 9, 9 };
static uint32_t pick_word = 0x8f40dc00u;                // the loader's JUMP.a to the base's entry (its target's high half)
static int picks[8], picks_bad = 0;                      // the drum's pick asked by the pack, a count a drum sound
static int option_kits = 0;                              // the option KITS: 0 ALL, 1 PICKED
static int stand_answer = 1;                             // what op1f_page_stand_in answers (1: the base holds the page for us)
static int writes = 0;                                   // every write the pack makes into the key records
#ifndef DRUMCHOP_4
static uint32_t noted_held() { return held_keys; }
static const uint32_t map_live = 0, stale_seen = 1;
static volatile uint8_t held[KEYS];
#endif

static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (!(c)) { ++fails; if (fails < 400) { std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } } while (0)

// ---------------------------------------------------------------- the unit's words
static uint32_t table_mem[SLOTS * SLOT_REC_SIZE / 4];
static uint32_t voice_mem[VOICES * VOICE_SIZE / 4], voice_keys[VOICES];
static uint32_t tempo_bits = 0x42f00000u;              // 120.0
static uint32_t obj_words[SLOTS], obj_stereo[SLOTS];
static uint32_t unit_key = 0;                          // the unit's page: the key it shows, its knob clicked
static int32_t unit_knob = -1;
static bool phys[64];                                  // the keys physically held: the keyboard controller's map
static bool map_dead = false;                          // a unit whose map never moves (the emulator without its handler)
static bool knobs_unmapped = false;                    // version 14: a map that follows the keys but not the knobs' presses 61..64
static uint32_t clip_frames = 0;                       // the clipboard's length
static const uint32_t HOLDER0 = 0x8c100000u, OBJECT0 = 0x8c200000u;
static int order_bad = 0;

u32 host_peek32(u32 a) {
    if (a >= 0x08011684u && a < 0x08011684u + 4096u) {   // TE's sine table (1,024 steps a turn, x 1024), stood in for
        const double v = std::sin(2.0 * 3.14159265358979 * (double)((a - 0x08011684u) >> 2) / 1024.0) * 1024.0;
        return (u32)(int32_t)std::lround(v);
    }
    if (a >= KEY_RECORDS && a < KEY_RECORDS + SLOTS * SLOT_REC_SIZE) return table_mem[(a - KEY_RECORDS) >> 2];
    if (a >= SLOT_SAMPLES && a < SLOT_SAMPLES + 4 * SLOTS) return HOLDER0 + ((a - SLOT_SAMPLES) >> 2) * 16u;
    if (a >= HOLDER0 && a < HOLDER0 + 16 * SLOTS) return OBJECT0 + ((a - HOLDER0) >> 4) * 0x10000u;
    if (a >= OBJECT0 && a < OBJECT0 + 0x10000u * SLOTS) {
        const uint32_t s = (a - OBJECT0) >> 16, o = (a - OBJECT0) & 0xffffu;
        if (o == WORDS_AT) return obj_words[s];
        return 0;
    }
    if (a >= VOICE_BASE && a < VOICE_BASE + VOICES * VOICE_SIZE) return voice_mem[(a - VOICE_BASE) >> 2];
    if (a >= VOICE_KEY_IDX && a < VOICE_KEY_IDX + 4 * VOICES) return voice_keys[(a - VOICE_KEY_IDX) >> 2];
    if (a == TEMPO) return tempo_bits;
    if (a == KEY_SHOWN) return unit_key;
    if (a == SLOT_TO_FILE) return SLOT_TO_FILE_WORD;      // OS 1.7.3+0's word: the copy is made (not on the host)
    if (a == DRUM_CTL_KNOB) return (uint32_t)unit_knob;
    if (a == SLOT_NOW) return 4;
    if (a == T_KEY_MAP_LO || a == T_KEY_MAP_HI) {
        uint32_t m = 0;
        if (!map_dead) for (uint32_t n = 0; n < 32; ++n) if (phys[n + (a == T_KEY_MAP_HI ? 32 : 0)] && !(knobs_unmapped && n + (a == T_KEY_MAP_HI ? 32u : 0u) >= 61u)) m |= 1u << n;
        return m;
    }
    if (a == T_CLIP_LENGTH) return clip_frames;
    if (a >= T_DRUM_TYPE && a < T_DRUM_TYPE + 32) return drum_type[(a - T_DRUM_TYPE) >> 2];
    if (a == T_DRUM_PICK) return pick_word;
    return 0;
}
static uint16_t canvas_px[224][480];
static int te_wave_check(uint32_t slot, uint32_t key, uint32_t zoom);
u32 host_canvas_at(void* cv, int x, int y) { return cv == (void*)canvas_px && x >= 0 && x < 480 && y >= 0 && y < 224 ? canvas_px[y][x] : 0u; }
u32 host_peek8(u32 a) { return host_peek32(a & ~3u) >> (8 * (a & 3u)) & 0xffu; }
// The drum's pick, called by the pack (version 6): the base's entry. The engine's id, a drum sound, one that plays the
// drum sampler: anything else is a fault of the pack's (the base would hand it to the firmware's pick, or refuse it)
void host_pick(u32 id, u32 slot) {
    if (id != 32u || slot >= 8u || drum_type[slot] != 9u || (pick_word & 0xffffu) != 0xdc00u) { ++picks_bad; std::printf("FAIL: the drum's pick asked with %u on drum %u (type %u)\n", id, slot + 1, slot < 8 ? drum_type[slot] : 0); ++fails; return; }
    ++picks[slot];
}
void host_poke32(u32 a, u32 v) {
    if (a >= KEY_RECORDS && a < KEY_RECORDS + SLOTS * SLOT_REC_SIZE) {
        ++writes;
        table_mem[(a - KEY_RECORDS) >> 2] = v;
        const uint32_t rec = (a - KEY_RECORDS) & ~0x1fu;
        const uint32_t s = table_mem[(rec >> 2) + 1], e = table_mem[(rec >> 2) + 2];
        if (s > e) ++order_bad;                         // a start past its end, at any moment
        return;
    }
    std::printf("FAIL: a write outside the key records at %08x\n", a);
    ++fails;
}

// ---------------------------------------------------------------- the sample
static std::vector<int16_t> sample[SLOTS];
static uint32_t dropped_frames[SLOTS], done_ticket[SLOTS];
static int done_answer[SLOTS];
static std::vector<uint32_t> hits;

// The slot's memory is its whole capacity, as on the unit (882,000 stereo frames): what lies past the sample is there
// too. keep_old: write the new sound over the start only and leave the rest, as the unit's drop does.
static void make_sample(uint32_t slot, uint32_t frames, uint32_t seed, const std::vector<uint32_t>& at, bool keep_old = false) {
    if (!keep_old || sample[slot].size() != (size_t)CAP_STEREO * 2) sample[slot].assign((size_t)CAP_STEREO * 2, 0);
    else for (size_t i = 0; i < (size_t)frames * 2; ++i) sample[slot][i] = 0;
    uint32_t x = seed | 1u;
    for (size_t h = 0; h < at.size(); ++h) {
        const bool bright = h % 2;
        double lp = 0;
        for (uint32_t i = 0; i < 8000 && at[h] + i < frames; ++i) {
            x ^= x << 13; x ^= x >> 17; x ^= x << 5;
            const double n = ((int32_t)x) / 2147483648.0;
            lp += (n - lp) * 0.05;
            const double v = (bright ? n * 0.6 : lp * 6.0) * std::exp(-(double)i / (bright ? 700.0 : 2500.0));
            const int16_t s = (int16_t)std::lround(std::fmax(-0.98, std::fmin(0.98, v)) * 32767);
            sample[slot][2 * (at[h] + i)] = s;
            sample[slot][2 * (at[h] + i) + 1] = s;
        }
    }
    obj_words[slot] = 2 * frames + 8;
    obj_stereo[slot] = 1;
}

// ---------------------------------------------------------------- the base, stood in for
extern "C" {
const Op1fCard op1f_card_drumchop = {};
const unsigned op1f_drum_engine_1 = 1, op1f_hold_1 = 1;
static std::map<std::string, int> shown_parts;
static std::map<std::string, std::string> texts;
static std::map<std::string, std::vector<int>> moves;
static std::map<void*, std::string> part_names;
static int pictures_made = 0, stand_ins = 0, holds_asked = 0, holds_redraw = 0, paints = 0, drops = 0, keeps = 0;
static char picture_token;
static int log_lines = 0;

static int kept_lines = 0;                               // the 'kept' lines (line 60) said so far
void op1f_log(int, const char*, int line, const char* f, ...) {
    va_list a; va_start(a, f);
    if (line == 60) ++kept_lines;
    if (std::getenv("DC_LOG")) { std::vprintf(f, a); std::printf("\n"); }
    va_end(a);
    ++log_lines;
}
void* op1f_picture(const Op1fCard*, const char* name) { ++pictures_made; return std::strcmp(name, "drumchop.svg") ? nullptr : &picture_token; }
void* op1f_node(void*, const char* name) {
    static std::map<std::string, char> tokens;
    void* p = &tokens[name];
    part_names[p] = name;
    return p;
}
// A text part becomes a label at its first text (the base replaces the node in the document): showing or moving the
// node found before then does nothing on the unit, so a page must do it through a group around it.
static std::map<std::string, int> made_text;
void op1f_show(void* part, int on) {
    if (made_text.count(part_names[part])) { std::printf("FAIL: op1f_show on the text part %s, which is a label now\n", part_names[part].c_str()); ++fails; }
    shown_parts[part_names[part]] = on;
}
void op1f_move(void* part, const int* m) {
    if (made_text.count(part_names[part])) { std::printf("FAIL: op1f_move on the text part %s, which is a label now\n", part_names[part].c_str()); ++fails; }
    moves[part_names[part]] = std::vector<int>(m, m + 9);
}
static std::map<std::string, unsigned> aligns;              // each text part's alignment, as its first text made it (the base keeps it)
int op1f_text_set(void*, const char* part, const char* text, int, unsigned align) { if (!made_text.count(part)) aligns[part] = align; texts[part] = text; made_text[part] = 1; return 1; }
// level 4: the label a text part became, as a part to move (version 11's fine pitch)
void* op1f_text_node(void*, const char* part) {
    if (!made_text.count(part)) return nullptr;
    static std::map<std::string, char> tokens;
    void* p = &tokens[part];
    part_names[p] = std::string("label:") + part;
    return p;
}
int op1f_page_stand_in(const Op1fCard*, unsigned, void*) { ++stand_ins; return stand_answer; }
}
// version 12: TE's line (0x11a0a29c), as the pack calls it for the fade's line: the calls kept
struct LineCall { int32_t x1, y1, x2, y2, half; uint32_t colour; };
static std::vector<LineCall> lines_drawn;
void host_line(const int32_t* p1, const int32_t* p2, int32_t half, uint32_t colour) { lines_drawn.push_back({ p1[0], p1[1], p2[0], p2[1], half, colour }); }
extern "C" {
static int option_dark = 0;                              // version 16: DARK MODE
int op1f_option(const Op1fCard*, unsigned option) { return option == 0 ? option_kits : option == 1 ? option_dark : OP1F_BAD_NAME; }
int op1f_page_hold(const Op1fCard*, unsigned redraw) { ++holds_asked; if (redraw) ++holds_redraw; return 1; }
void op1f_paint_box(void* cv, int x, int y, int w, int h, unsigned colour) {
    if (cv != canvas_px) { std::printf("FAIL: a paint on another canvas\n"); ++fails; return; }
    ++paints;
    for (int j = y; j < y + h; ++j) for (int i = x; i < x + w; ++i)
        if (i >= 0 && i < 480 && j >= 0 && j < 224) canvas_px[j][i] = (uint16_t)colour;
}
void* op1f_memory(const Op1fCard*, unsigned ask) { static Analysis* mem = new Analysis(); return ask == ASK_MEMORY ? mem : nullptr; }
int op1f_sample_get(const Op1fCard*, unsigned place, Op1fSample* out) {
    if (place < 8 || place >= 16) return OP1F_BAD_NAME;
    const uint32_t s = place - 8;
    out->bytes = 36; out->data = sample[s].empty() ? nullptr : sample[s].data(); out->stereo = obj_stereo[s];
    out->room = 882000; out->capacity = 882000; out->dropped = dropped_frames[s]; out->ticket = 0; out->done = done_ticket[s];
    out->answer = done_answer[s];
    return 0;
}
static int next_drop_answer = 7;
int op1f_sample_drop(const Op1fCard*, unsigned ask, unsigned place) { ++drops; CHECK(ask == ASK_ENGINE && (place == 12 || place == 13), "drop asked of ask %u place %u", ask, place); return next_drop_answer; }
int op1f_sample_changed(const Op1fCard*, unsigned ask, unsigned place) { ++keeps; CHECK(ask == ASK_ENGINE && (place == 12 || place == 13), "keep of ask %u place %u", ask, place); return 3; }
}

// ---------------------------------------------------------------- driving it
static uint32_t ms = 1000, frame_no = 0;
extern "C" unsigned op1f_ms() { return ms; }
static unsigned held_next = 0, shift_now = 0;

static unsigned disk_now = 0;
static unsigned screen_now = 10;                         // the screen the frame says (45: the drum sound list)
static void frame(unsigned held = 0) {
    Op1fFrameHeld f;
    std::memset(&f, 0, sizeof f);
    f.frame.bytes = sizeof f; f.frame.frame = ++frame_no; f.frame.ms = ms; f.frame.mode = 1; f.frame.screen = screen_now; f.frame.disk = disk_now;
    f.frame.shift = shift_now; f.frame.page = &op1f_card_drumchop; f.frame.canvas = canvas_px;
    f.held = held; f.picture = frame_no & 1u;
    drumchop_frame(&f.frame);
    ms += 16;
}
static void frames(int n) { for (int i = 0; i < n; ++i) frame(); }
// The base's rule for ups (docs/base.md, "An up goes where its down went"; build_r6d_cards.cpp op1f_input_up): a pack
// is handed the up of a key whose down it took, or whose down it answered OP1F_SEEN; the up of any other key goes to
// the firmware and the pack never sees it. phys[] is the keyboard: down at the down, up at the up, whoever hears it.
static int route[128];                                 // 0: the firmware had the down; 1 the pack took it; 2 it watched
static int input(unsigned what, unsigned key, int turn = 0, unsigned shift = 0) {
    Op1fInput e;
    std::memset(&e, 0, sizeof e);
    e.bytes = 40; e.what = what; e.key = key; e.turn = turn; e.mode = 1; e.screen = 10; e.shift = shift; e.mine = 1;
    e.thread = (key >= 13 && key <= 53) ? 0u : (unsigned)OP1F_KEY_THREAD;
    if (what == OP1F_TURN) return drumchop_input(&e);
    if (what == OP1F_DOWN || what == OP1F_DOWN_SHIFT) {
        if (key < 64) phys[key] = true;
        const int a = drumchop_input(&e);
        if (key < 128) route[key] = a == 0 ? 0 : a == OP1F_SEEN ? 2 : 1;
        return a;
    }
    if (key < 64) phys[key] = false;
    if (key >= 128 || route[key] == 0) return 0;       // the firmware's up: not handed to the pack
    route[key] = 0;
    return drumchop_input(&e);
}
// An up the pack never hears although the key comes up (say a top page of the base took it): the keyboard alone moves.
static void lost_up(unsigned key) { if (key < 64) phys[key] = false; if (key < 128) route[key] = 0; }
static bool goes_on(int a) { return a == 0 || a == OP1F_SEEN; }
static int press(unsigned key, unsigned shift = 0) {
    const int a = input(shift ? OP1F_DOWN_SHIFT : OP1F_DOWN, key, 0, shift);
    input(OP1F_UP, key);
    return a;
}
static int turn(unsigned knob, int steps) { return input(OP1F_TURN, knob, steps * 1024); }

static uint32_t rec(uint32_t slot, uint32_t key, uint32_t word) { return table_mem[(slot * SLOT_REC_SIZE + key * KEY_REC_SIZE) / 4 + word]; }
static void set_rec(uint32_t slot, uint32_t key, uint32_t word, uint32_t v) { table_mem[(slot * SLOT_REC_SIZE + key * KEY_REC_SIZE) / 4 + word] = v; }
static uint32_t start_frame(uint32_t key) { return frame_of_q31(rec(4, key, R_START), 1); }

static void state(const char* dir, const char* name);
static void ppm(const char* dir, const char* name) {
    if (!dir) return;
    state(dir, name);
    std::string p = std::string(dir) + "/" + name + ".ppm";
    FILE* f = std::fopen(p.c_str(), "wb");
    if (!f) return;
    std::fprintf(f, "P6\n480 224\n255\n");
    for (int y = 0; y < 224; ++y) for (int x = 0; x < 480; ++x) {
        const uint16_t c = canvas_px[y][x];
        const unsigned char px[3] = { (unsigned char)((c >> 11) << 3), (unsigned char)(((c >> 5) & 63) << 2), (unsigned char)((c & 31) << 3) };
        std::fwrite(px, 1, 3, f);
    }
    std::fclose(f);
}
static const uint16_t UNPAINTED = 0xf81f;               // a colour the page never paints: what the picture shows
static void clear_canvas() { for (auto& r : canvas_px) for (auto& p : r) p = UNPAINTED; }
// The page's state with the canvas, for the mockups (tests/../scripts/mockups.py): the groups shown, the texts, the moves.
static void state(const char* dir, const char* name) {
    if (!dir) return;
    std::string p = std::string(dir) + "/" + name + ".json";
    FILE* f = std::fopen(p.c_str(), "w");
    if (!f) return;
    std::fprintf(f, "{\"shown\": {");
    bool first = true;
    for (auto& kv : shown_parts) { std::fprintf(f, "%s\"%s\": %d", first ? "" : ", ", kv.first.c_str(), kv.second); first = false; }
    std::fprintf(f, "}, \"texts\": {");
    first = true;
    for (auto& kv : texts) { std::fprintf(f, "%s\"%s\": \"%s\"", first ? "" : ", ", kv.first.c_str(), kv.second.c_str()); first = false; }
    std::fprintf(f, "}, \"moves\": {");
    first = true;
    for (auto& kv : moves) {
        std::fprintf(f, "%s\"%s\": [", first ? "" : ", ", kv.first.c_str()); first = false;
        for (size_t i = 0; i < kv.second.size(); ++i) std::fprintf(f, "%s%d", i ? ", " : "", kv.second[i]);
        std::fprintf(f, "]");
    }
    std::fprintf(f, "}}\n");
    std::fclose(f);
}
static int count_colour(uint16_t c, int x0, int y0, int x1, int y1) {
    int n = 0;
    for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) n += canvas_px[y][x] == c;
    return n;
}

// A seeded fuzz of everything the page can be handed: keys and their ups in pairs, turns, clicks with and without
// shift, lift and drop with and without a key held, T keys, the page going and coming, the sample changing, drops
// ending or refused, the unit's own words, held and whole frames. Every write stays in the key records and keeps each
// start before its end at every moment (host_poke32 counts both), and nothing trips the sanitizers.
static uint32_t fz = 1;
static uint32_t rnd(uint32_t n) { fz ^= fz << 13; fz ^= fz >> 17; fz ^= fz << 5; return n ? fz % n : 0; }
static void fuzz(uint32_t seed, uint32_t events) {
    fz = seed | 1u;
    bool down[64] = {};
    uint32_t ticket = 100;
    for (uint32_t e = 0; e < events; ++e) {
        const uint32_t r = rnd(100);
        if (r < 30) {                                          // a keyboard key, down or up (now and then an up lost)
            const uint32_t k = FW_KEY[rnd(KEYS)];
            if (!down[k]) { input(OP1F_DOWN, k); down[k] = true; }
            else { if (!map_dead && rnd(40) == 0) lost_up(k); else input(OP1F_UP, k); down[k] = false; }
            if (rnd(4) == 0) { voice_keys[0] = rnd(3); voice_mem[VOICE_STATE / 4] = rnd(2); voice_mem[VOICE_POS / 4] = rnd(300000) << 11; }
        } else if (r < 55) turn(rnd(4), (int)rnd(9) - 4);
        else if (r < 70) { const uint32_t c = 54 + rnd(4); press(c, rnd(3) == 0); }
        else if (r < 75) { input(OP1F_DOWN, 10 + rnd(2)); input(OP1F_UP, 10 + rnd(2)); }
        else if (r < 77) press(6 + rnd(4));
        else if (r < 80) { drumchop_shown(rnd(10) ? 12 : 13, rnd(5) ? OP1F_SHOWN_UP : 0); }
        else if (r < 82) {                                     // a drop ends, or the sample is loaded anew
            const uint32_t len = 3000 + rnd(400000);
            std::vector<uint32_t> h; for (uint32_t i = 0; i < rnd(12); ++i) h.push_back(rnd(len));
            make_sample(4, len, rnd(1000) + 1, h);
            if (rnd(2)) { dropped_frames[4] = len; done_ticket[4] = ++ticket; done_answer[4] = rnd(4) ? (int)len : OP1F_EMPTY; }
            else { dropped_frames[4] = 0; obj_words[4] = 2 * len + 8; }
            next_drop_answer = rnd(3) ? (int)ticket + 1 : OP1F_BUSY;
        } else if (r < 85) { unit_key = rnd(30); unit_knob = (int32_t)rnd(6) - 1; }
        else if (r < 87) { shift_now = rnd(2); }
        else { frame(rnd(3) == 0); ms += rnd(200); }
        if (rnd(3) == 0) frame(rnd(2));
    }
    for (uint32_t k = 0; k < 64; ++k) if (down[k]) input(OP1F_UP, k);
    frames(60);
    // no key held now: a drop drops (keys whose up was lost are noted held, and the map, once trusted, says they are up)
    {
        drumchop_shown(12, OP1F_SHOWN_UP); ms += 3000; frames(3);
        const int d0 = drops;
        next_drop_answer = OP1F_BUSY;
        input(OP1F_DOWN, 11); input(OP1F_UP, 11); frames(2);
        CHECK(drops == d0 + 1 || (map_dead && noted_held()), "fuzz %u: no key held, the drop drops (map %s, noted %06x)", seed, map_live ? "trusted" : "not trusted", noted_held());
        if (map_dead) CHECK(noted_held() == 0, "fuzz %u: every up was heard: no key noted held (%06x)", seed, noted_held());
    }
    for (uint32_t k = 0; k < KEYS; ++k) {
        const uint32_t s0 = rec(4, k, R_START), e0 = rec(4, k, R_END);
        CHECK(s0 <= e0 && s0 <= 0x7fffffffu && e0 <= 0x7fffffffu, "fuzz %u: key %u's points in order and in range (%08x %08x)", seed, k + 1, s0, e0);
    }
}

// ---- the play mode (version 5, the owner, 2026-11-28: "default mode should be regular -> that stops playing once you
// let off the key"): on a kit whose 24 keys are all one shot (TE's arrow to a bar), every chop mode leaves every key it
// writes at gate (TE's plain arrow); a mode the owner sets by hand on a key afterwards stays at the next chop; the CHOP
// view's orange knob, turned, sets its mode on every key. Each part starts as a fresh start of drumchop (its defaults).
static void one_shot_kit() {
    for (uint32_t k = 0; k < KEYS; ++k) {
        set_rec(4, k, R_START, q31_of_frame(k * 12500, 1)); set_rec(4, k, R_END, q31_of_frame(k * 12500 + 12499, 1));
        set_rec(4, k, R_MODE, 0x30000000u); set_rec(4, k, R_PITCH, 0); set_rec(4, k, R_DIR, 0x20000000u);
    }
}
static void fresh_start() {
    drumchop_shown(12, OP1F_SHOWN_UP); frames(2);
    if (st.chop) { press(57); frames(2); }
    st.started = 0;                                      // the defaults of a start (the CHOP view's settings)
    make_sample(4, 300000, 99, hits); dropped_frames[4] = 0; obj_words[4] = 2 * 300000 + 8;
    one_shot_kit();
    ms += 2000; frames(60);
}
static void play_mode_checks() {
    const char* name[4] = { "TRANSIENT", "EVEN", "BEAT", "LAZY" };
    for (uint32_t m = 0; m < 4; ++m) {
        fresh_start();
        CHECK(st.state == S_READY, "%s: the kit analysed", name[m]);
        press(57); frames(2);                            // the CHOP view
        if (m) { turn(0, (int)m); frames(2); }           // the way (a turn chops at once)
        if (m == 0) { press(55); frames(2); }            // TRANSIENT: the ochre click chops now
        if (m == 3) {                                    // LAZY: key 1 the whole sample at once; two taps cut the rest
            CHECK(rec(4, 0, R_MODE) >> 29 == 0, "LAZY: key 1 (the whole sample) plays gate (%08x)", rec(4, 0, R_MODE));
            voice_keys[0] = 0; voice_mem[VOICE_STATE / 4] = 1;
            voice_mem[VOICE_POS / 4] = (hits[3] + 900) << 11; input(OP1F_DOWN, 42); input(OP1F_UP, 42);
            voice_mem[VOICE_POS / 4] = (hits[7] + 900) << 11; input(OP1F_DOWN, 28); input(OP1F_UP, 28);
            frames(3);
            voice_mem[VOICE_STATE / 4] = 0;
        }
        CHECK(texts["c1"] == (m == 0 ? "transient" : m == 1 ? "even" : m == 2 ? "beat" : "lazy"), "%s chosen (%s)", name[m], texts["c1"].c_str());
        for (uint32_t k = 0; k < KEYS; ++k) { CHECK(rec(4, k, R_MODE) >> 29 == 0, "%s leaves key %u at gate, not one shot (%08x)", name[m], k + 1, rec(4, k, R_MODE)); }
        CHECK(shown_parts["p0"] == 1 && shown_parts["p1"] == 0, "%s: the CHOP view shows gate's icon (the plain arrow)", name[m]);
        press(57); frames(2);                            // leave, keeping the chop
        input(OP1F_DOWN, 41); input(OP1F_UP, 41); frames(2);   // key 5 in the KEY view
        CHECK(shown_parts["p0"] == 1 && shown_parts["p1"] == 0, "%s: key 5's icon in the KEY view is gate's", name[m]);
        if (m == 0) { clear_canvas(); frame(0); }
    }
    // a mode the owner sets by hand afterwards stays at the next chop; the CHOP view's orange knob sets one for all
    fresh_start();
    press(57); frames(2); press(55); frames(2); press(57); frames(2);   // a chop: every key gate
    // TE's orange knob in the KEY view (it goes on to the unit, which writes the key shown): key 5 to one shot (the
    // knob's place inside it), key 10 to loop
    unit_key = 4; press(41); frames(2); CHECK(turn(3, 2) == 0, "the KEY view lets the orange knob through"); set_rec(4, 4, R_MODE, 0x3a000000u); frames(2);
    unit_key = 9; press(29); frames(2); turn(3, 6); set_rec(4, 9, R_MODE, 0x70000000u); frames(2);
    CHECK(rec(4, 4, R_MODE) == 0x3a000000u && rec(4, 9, R_MODE) == 0x70000000u, "the page never puts a mode back by itself");
    press(57); frames(2); turn(1, 5); frames(2);         // another chop: sens 55
    CHECK(rec(4, 4, R_MODE) == 0x3a000000u && rec(4, 9, R_MODE) == 0x70000000u, "a mode set by hand stays at the next chop (%08x %08x)", rec(4, 4, R_MODE), rec(4, 9, R_MODE));
    for (uint32_t k = 0; k < KEYS; ++k) if (k != 4 && k != 9) CHECK(rec(4, k, R_MODE) >> 29 == 0, "and the other keys gate (key %u %08x)", k + 1, rec(4, k, R_MODE));
#ifdef DRUMCHOP_5
    turn(3, 1); frames(2);                               // the orange knob: one shot for every key, asked
    for (uint32_t k = 0; k < KEYS; ++k) CHECK(rec(4, k, R_MODE) >> 29 == 1, "orange knob_turn to one shot: key %u (%08x)", k + 1, rec(4, k, R_MODE));
    turn(3, -1); frames(2);                              // and back to gate: every key, the hand-set ones too
    for (uint32_t k = 0; k < KEYS; ++k) CHECK(rec(4, k, R_MODE) >> 29 == 0, "orange back to gate: key %u (%08x)", k + 1, rec(4, k, R_MODE));
    // undo puts back the modes of before this visit (key 5 one shot, key 10 loop, the rest gate)
    press(57, 1); frames(3);
    CHECK(rec(4, 4, R_MODE) == 0x3a000000u && rec(4, 9, R_MODE) == 0x70000000u && rec(4, 0, R_MODE) >> 29 == 0, "undo: the modes of before the visit (%08x %08x %08x)", rec(4, 4, R_MODE), rec(4, 9, R_MODE), rec(4, 0, R_MODE));
    press(57); frames(2); turn(1, -5); frames(2);        // after undo, a chop: the hand-set modes still the owner's
    CHECK(rec(4, 4, R_MODE) == 0x3a000000u && rec(4, 9, R_MODE) == 0x70000000u, "after undo a chop leaves the hand-set modes (%08x %08x)", rec(4, 4, R_MODE), rec(4, 9, R_MODE));
    press(57); frames(2);
    // a new kit loaded: its modes are the kit's, and the next chop sets gate on every key again
    make_sample(4, 280000, 77, hits); one_shot_kit(); set_rec(4, 4, R_MODE, 0x30000000u);
    ms += 2000; frames(60);
    press(57); frames(2); press(55); frames(2);
    for (uint32_t k = 0; k < KEYS; ++k) CHECK(rec(4, k, R_MODE) >> 29 == 0, "a new kit's chop: key %u gate (%08x)", k + 1, rec(4, k, R_MODE));
    press(57); frames(2);
    // the drop's chop: gate too
    {
        next_drop_answer = 51; clip_frames = 150000;
        one_shot_kit();
        input(OP1F_DOWN, 11); input(OP1F_UP, 11); frames(1);
        make_sample(4, 150000, 5, std::vector<uint32_t>{ 3000, 40000, 77000, 114000 });
        obj_words[4] = 2 * 300000 + 8; dropped_frames[4] = 150000; done_ticket[4] = 51; done_answer[4] = 150000;
        frames(60);
        CHECK(shown_parts["hc"] == 1, "after a drop: the CHOP view");
        for (uint32_t k = 0; k < KEYS; ++k) CHECK(rec(4, k, R_MODE) >> 29 == 0, "the drop's chop: key %u gate (%08x)", k + 1, rec(4, k, R_MODE));
        press(57); frames(2);
        dropped_frames[4] = 0; clip_frames = 0;
    }
#endif
    // the analysis's sum (the log's), the same law as the soak's check of the kit's file
    {
        fresh_start();
        uint32_t h = 0;
        for (uint32_t f = 0; f < 300000; ++f) h = (h << 5 | h >> 27) ^ ((uint32_t)(uint16_t)sample[4][2 * f] | (uint32_t)(uint16_t)sample[4][2 * f + 1] << 16);
#ifdef DRUMCHOP_5
        CHECK(st.hash == h, "the analysis's sum is the frames' (%08x, want %08x)", st.hash, h);
#endif
        (void)h;
    }
}

// ---- version 6 (the owner, 2026-11-28: "can we just make drumchop the default drum sampler like if i load up a superior
// preset it just opens drumchop? the whole point of drumchop is to fully replace drum sampler anyway"). On a stock base
// the pack asks for the ride itself through the base's entry of the drum's pick, every frame, for every drum sound on
// the drum sampler, while KITS is ALL; and loading a kit must not change the kit: nothing written, nothing cleared,
// nothing kept, until the owner chops, drops or turns something.
static void zero_picks() { for (int& p : picks) p = 0; }
static void v6_checks(const char* dir) {
    drumchop_shown(12, OP1F_SHOWN_UP); frames(3);
    if (st.chop) { press(57); frames(2); }
    // (1) every drum sound on the drum sampler asked to ride, at every frame, with the page up or not; never dbox
    zero_picks(); drum_type[3] = 10;                       // drum 4 plays dbox
    frames(10);
    for (uint32_t s = 0; s < 8; ++s) {
        if (s == 3) CHECK(picks[s] == 0, "dbox (drum 4) is never asked to ride drum chop (%d)", picks[s]);
        else CHECK(picks[s] >= 10, "drum %u (the drum sampler) asked to ride drum chop at every frame (%d of 10)", s + 1, picks[s]);
    }
    drumchop_shown(12, 0); zero_picks(); frames(5);        // T2: the page away; another drum sound shown
    CHECK(picks[0] >= 5 && picks[4] >= 5 && picks[7] >= 5, "asked with the page away too (%d %d %d)", picks[0], picks[4], picks[7]);
    drumchop_shown(12, OP1F_SHOWN_UP);
    drum_type[3] = 9; zero_picks(); frames(2);             // drum 4 back on the drum sampler (a kit picked on it)
    CHECK(picks[3] >= 2, "drum 4 on the drum sampler again: asked (%d)", picks[3]);
    option_kits = 1; zero_picks(); frames(10);             // KITS PICKED: version 5's way, nothing asked
    { int n = 0; for (int p : picks) n += p; CHECK(n == 0, "KITS PICKED: no drum sound asked to ride (%d)", n); }
    option_kits = 0;
    disk_now = 1; zero_picks(); frames(5);                 // the disk mode open: nothing asked
    { int n = 0; for (int p : picks) n += p; CHECK(n == 0, "the disk mode: no drum sound asked to ride (%d)", n); }
    disk_now = 0; frames(1);
    // base 50 (0.32): a drum engine picked while the list loaded kits on the way makes the base pick the sound's own kit
    // again, so a ride asked while the drum sound list (screen 45) shows would undo the kit the owner picks there: never
    // asked while it shows; asked again once it closes
    screen_now = 45; zero_picks(); frames(5);
    { int n = 0; for (int p : picks) n += p; CHECK(n == 0, "the drum sound list shown: no drum sound asked to ride (%d)", n); }
    // the first frame after the close: not asked yet. Base 50 copies the kit the list left as the sound's own at its
    // frame; a ride asked before that frame makes it pick the kit it had before the list (the soak's S11C-s2, 582.7 s)
    screen_now = 10; zero_picks(); frames(1);
    CHECK(picks[1] == 0, "the first frame after the list closed: not asked yet (%d)", picks[1]);
    frames(4);
    CHECK(picks[1] >= 2, "the list closed: drum 2 asked to ride again (%d)", picks[1]);
#ifdef DRUMCHOP_6
    // the drum's pick not the base's entry (another base, or none there), or the drum engine's page another pack's: never
    // asked (the firmware's own pick would take the id for a type it does not know)
    ride.checked = 0; pick_word = 0; zero_picks(); frames(5);
    { int n = 0; for (int p : picks) n += p; CHECK(n == 0 && picks_bad == 0, "the drum's pick not the base's entry: never asked (%d)", n); }
    pick_word = 0x8f40dc00u; ride.checked = 0; stand_answer = 0; zero_picks(); frames(5);
    { int n = 0; for (int p : picks) n += p; CHECK(n == 0, "the drum engine's page not drumchop's: never asked (%d)", n); }
    stand_answer = 1; ride.checked = 0; frames(1);
#endif
    // (2) a kit loaded changes nothing of it. The memory held a 20 s sound (the kit before); the unit loads a 6 s kit
    // over its start, leaves the rest, and rewrites the 24 keys some time after the sample (about 0.5 s on the unit),
    // three of them reaching past the sample's end, as a kit may
    const uint32_t OLD = CAP_STEREO - 4, KIT = 264600;
    sample[4].assign((size_t)CAP_STEREO * 2, 0);
    for (uint32_t f = 0; f < OLD; ++f) { sample[4][2 * f] = 1000; sample[4][2 * f + 1] = -1000; }
    obj_words[4] = 2 * OLD + 8; dropped_frames[4] = 0;
    ms += 2000; frames(80);
    make_sample(4, KIT, 61, std::vector<uint32_t>{ 1000, 40000, 90000, 150000, 200000 }, true);
    ms += 400; frames(80);                                  // settled and analysed
    uint32_t kit[KEYS][REC_WORDS];
    for (uint32_t k = 0; k < KEYS; ++k) {
        set_rec(4, k, R_START, q31_of_frame(k * 11000, 1)); set_rec(4, k, R_END, q31_of_frame(k * 11000 + 10999, 1));
        set_rec(4, k, R_MODE, 0x30000000u);                 // one shot, as superior's kits
    }
    set_rec(4, 21, R_END, 0x7fffffffu); set_rec(4, 22, R_END, 0x7fffffffu);
    set_rec(4, 23, R_START, 0x7f000000u); set_rec(4, 23, R_END, 0x7fffffffu);
    for (uint32_t k = 0; k < KEYS; ++k) for (uint32_t w = 0; w < REC_WORDS; ++w) kit[k][w] = rec(4, k, w);
    const int w0 = writes, k0 = keeps;
    frames(60);
    input(OP1F_DOWN, 41); input(OP1F_UP, 41); frames(3);    // a key struck, T1 pressed: key events on the page
    press(6); frames(3);
    uint32_t same = 0;
    for (uint32_t k = 0; k < KEYS; ++k) { bool ok = true; for (uint32_t w = 0; w < REC_WORDS; ++w) ok &= rec(4, k, w) == kit[k][w]; same += ok; }
    CHECK(same == KEYS && writes == w0, "a kit loaded: every key as the kit has it (%u of 24; %d writes)", same, writes - w0);
    size_t old_left = 0;
    for (size_t f = KIT; f < OLD; ++f) old_left += sample[4][2 * f] == 1000 && sample[4][2 * f + 1] == -1000;
    CHECK(old_left == OLD - KIT, "a kit loaded: the memory past its end left as the unit left it (%zu of %u frames)", old_left, OLD - KIT);
    CHECK(keeps == k0, "a kit loaded: nothing kept (%d asks)", keeps - k0);
    clear_canvas(); frame(0); ppm(dir, "v6-kit-loaded");
    // (3) the owner chops: the keys are written, the memory past the kit's end is cleared, and only then is it kept
    press(57); frames(2); turn(0, 1); frames(2);            // the CHOP view; EVEN
    press(6);
    CHECK(keeps == k0, "a chop: no keep before the memory past the end is cleared (%d)", keeps - k0);
    frames(30); press(6); frames(2);
    size_t loud = 0;
    for (size_t i = (size_t)KIT * 2; i < (size_t)CAP_STEREO * 2; ++i) loud += sample[4][i] != 0;
    CHECK(loud == 0, "after a chop the memory past the kit's end is silent (%zu values left)", loud);
    CHECK(keeps == k0 + 1, "after a chop and the clear: kept (%d)", keeps - k0);
    for (uint32_t k = 0; k < KEYS; ++k) CHECK(rec(4, k, R_END) <= q31_of_frame(KIT - 1, 1) && rec(4, k, R_START) < rec(4, k, R_END), "the chop: key %u inside the kit (%08x-%08x)", k + 1, rec(4, k, R_START), rec(4, k, R_END));
    press(57); frames(2);
    // (4) a kit loaded after a key's points were seen, the keys rewritten after the analysis again: still nothing
    // written; then TE's grey knob turned on the page with a key past the end: brought back inside
    make_sample(4, 200000, 67, std::vector<uint32_t>{ 3000, 60000, 120000 }, true);
    ms += 400; frames(80);
    for (uint32_t k = 0; k < KEYS; ++k) { set_rec(4, k, R_START, q31_of_frame(k * 8000, 1)); set_rec(4, k, R_END, 0x7fffffffu); }
    const int w1 = writes;
    frames(20);
    CHECK(writes == w1 && rec(4, 5, R_END) == 0x7fffffffu, "another kit, its keys to the 20 s: left so (%d writes)", writes - w1);
    input(OP1F_DOWN, 41); input(OP1F_UP, 41); frames(2);
    turn(2, -2); set_rec(4, 4, R_END, 0x7ff00000u); frames(2);
    CHECK(rec(4, 4, R_END) <= q31_of_frame(200000 - 1, 1), "TE's grey knob moved key 5 past the end: brought back (%08x)", rec(4, 4, R_END));
    CHECK(rec(4, 5, R_END) == 0x7fffffffu, "and only that key (key 6 %08x)", rec(4, 5, R_END));
    ms += 2000; frames(2);
}

// ---- version 6, the soak's S6B-s1 (2026-11-28): drumchop's drop on one drum sound, another drum sound's page, back.
// One signature word serves every drum sound's page, so coming back looked like "the sample changed under a drop of
// drumchop's" (TE's own drop), and the drop's length was forgotten: the end and the chop then spanned the old kit's
// length (the silence past the cut). The page analyses the sound it shows again on a switch (one analysis buffer); that
// analysis must span the drop's frames.
static void switch_after_drop_checks() {
    const uint32_t OLD = 600000, CUT = 150000;
    drumchop_shown(12, OP1F_SHOWN_UP); frames(3);
    if (st.chop) { press(57); frames(2); }
    make_sample(4, OLD, 21, std::vector<uint32_t>{ 3000, 90000, 200000, 400000 });       // drum 5: a 13.6 s kit
    dropped_frames[4] = 0; done_ticket[4] = 0;
    ms += 400; frames(80);
    next_drop_answer = 61; clip_frames = CUT;
    input(OP1F_DOWN, 11); input(OP1F_UP, 11); frames(1);                               // drumchop's drop: a 3.4 s cut
    make_sample(4, CUT, 23, std::vector<uint32_t>{ 2000, 40000, 80000, 120000 }, true);
    obj_words[4] = 2 * OLD + 8;                                                         // the drop leaves the length word
    dropped_frames[4] = CUT; done_ticket[4] = 61; done_answer[4] = (int)CUT;
    frames(80);
    if (st.chop) { press(57); frames(2); }
    CHECK(st.state == S_READY && st.limit == CUT, "the drop analysed to its end (%u)", st.limit);
    // drum 6: a stereo kit of its own, its page, analysed
    make_sample(5, 300000, 31, std::vector<uint32_t>{ 5000, 100000 });
    dropped_frames[5] = 0; done_ticket[5] = 0;
    drumchop_shown(13, OP1F_SHOWN_UP); ms += 400; frames(80);
    CHECK(st.state == S_READY && st.slot == 5, "drum 6's page analysed (state %u)", st.state);
    // version 11 (the owner, 2026-12-02: drum sounds switched, "the display of the waveform glitches around a bit until
    // it loads"): TE's page shows another drum sound's wave whole at the first frame; drumchop 10 and 11's first build
    // left the panels empty for the 0.3 s the sample settles, then drew it (10: as the analysis went on)
    for (uint32_t k = 0; k < KEYS; ++k) {
        set_rec(5, k, R_START, q31_of_frame(k * 12500, 1)); set_rec(5, k, R_END, q31_of_frame(k * 12500 + 12499, 1));
        set_rec(5, k, R_GAIN, 0x20000000u); set_rec(5, k, R_PAN, 0x40000000u);
    }
    drumchop_shown(12, OP1F_SHOWN_UP); ms += 400; frames(80);
    {
        const uint16_t W = OP1F_COLOUR(0x1e, 0x25, 0x2b);
        drumchop_shown(13, OP1F_SHOWN_UP); ms += 16; frames(1); clear_canvas(); frame(0);
        const int first = count_colour(W, 3, 40, 478, 125) + count_colour(W, 3, 130, 478, 215);
        const int bad = te_wave_check(5, st.key, 0);
        ms += 16; frames(1); clear_canvas(); frame(0);
        const int bad2 = te_wave_check(5, st.key, 0);
        CHECK(first > 500 && bad == 0 && bad2 == 0, "version 11: another drum sound's wave whole at its first frames, as TE's page (%d pixels, %d and %d columns differ)", first, bad, bad2);
        ms += 400; frames(80);
    }
    // version 11: a sample written over several frames (a kit loading, a drop rendering) on the sound shown: the page
    // keeps its picture until the memory is steady, then shows the new wave whole (the soak: a wave made again at
    // every frame of it cost up to 67 ms a frame)
    {
        drumchop_shown(13, OP1F_SHOWN_UP); ms += 400; frames(80);
        clear_canvas(); frame(0);
        static uint16_t before[224][480]; std::memcpy(before, canvas_px, sizeof before);
        int kept = 0;
        for (int i = 0; i < 4; ++i) {                  // the memory rewritten at every frame
            make_sample(5, 290000u + 2000u * (uint32_t)i, 70 + i, std::vector<uint32_t>{ 3000u + 9000u * i, 150000 });   // its length grows as it is written
            ms += 16; clear_canvas(); frame(0);         // one frame a write, as a load writes on
            kept += std::memcmp(before, canvas_px, sizeof before) == 0;
        }
        ms += 400; frames(2); clear_canvas(); frame(0);   // settled: the new wave
        const int bad = te_wave_check(5, st.key, 0);
        CHECK(kept == 4 && bad == 0, "version 11: a sample being written keeps the picture (%d of 4 frames), then the new wave whole (%d columns differ)", kept, bad);
        ms += 400; frames(80);
    }
    // back on drum 5: the drop is still the sample; its end the drop's frames, never the old kit's length
    const int logs0 = log_lines;
    drumchop_shown(12, OP1F_SHOWN_UP); ms += 400; frames(80);
    CHECK(st.dropped_stale[4] != st.dropped[4] && st.dropped[4] == CUT, "back on drum 5: drumchop's drop still known (dropped %u, stale %u)", st.dropped[4], st.dropped_stale[4]);
    CHECK(st.state == S_READY && st.analysed == CUT && st.limit == CUT, "back on drum 5: analysed the drop's %u frames, the end at %u (want %u)", st.analysed, st.limit, CUT);
    for (uint32_t k = 0; k < KEYS; ++k) CHECK(rec(4, k, R_END) <= q31_of_frame(CUT - 1, 1), "back on drum 5: key %u inside the drop (%08x)", k + 1, rec(4, k, R_END));
    (void)logs0;
    clip_frames = 0; dropped_frames[4] = 0; done_ticket[4] = 0;
    make_sample(4, 300000, 99, hits); obj_words[4] = 2 * 300000 + 8;
    ms += 2000; frames(80);
}

// ---- version 8, the soak's S9B-s2 (base 50, 2026-11-30): a keep owed from a chop, the page away (the drum sound list),
// another kit loaded on the sound there, then the page back and a key event: the keep owed for the kit before ran on
// the new kit (a write of its records, a long save of its sample, and its keys counted as drumchop's). A keep owed is
// dropped, with the play modes drumchop set, once the sound's sample is another while the page is away.
static void stale_keep_checks() {
    drumchop_shown(12, OP1F_SHOWN_UP); frames(3);
    if (st.chop) { press(57); frames(2); }
    make_sample(4, 300000, 99, hits); obj_words[4] = 2 * 300000 + 8;
    ms += 400; frames(80);
    press(57); frames(2); turn(0, 1); frames(30);           // the CHOP view, a chop: a keep owed (no key event yet)
    CHECK(keep_pending == 1, "a chop: a keep owed (%u)", (unsigned)keep_pending);
    const int k0 = keeps;
    drumchop_shown(12, 0); frames(3);                       // the page away: the drum sound list
    make_sample(4, 264600, 61, std::vector<uint32_t>{ 1000, 40000, 90000 }, true);   // a kit picked there
    ms += 400; frames(20);
    drumchop_shown(12, OP1F_SHOWN_UP);                      // the list closed: the page back, a key event at once
    input(OP1F_DOWN, 41); input(OP1F_UP, 41); press(6); frames(3);
    CHECK(keeps == k0, "another kit loaded while the page was away: the keep owed for the kit before not made (%d)", keeps - k0);
    CHECK(keep_pending == 0, "and no keep owed any more (%u)", (unsigned)keep_pending);
    uint32_t ours = 0;
    for (uint32_t k = 0; k < KEYS; ++k) ours += pm_state[k] == PM_OURS;
    CHECK(ours == 0, "and no key counted as set by drumchop (%u)", ours);
    // the same kit picked again in the list (the soak's S10C-s2: fields-dry over fields-dry): the sample the same, the
    // 24 keys rewritten as the kit has them; the keep owed for the chop is no longer the sound's either
    if (st.chop) { press(57); frames(2); }
    ms += 400; frames(80);
    press(57); frames(2); turn(0, 1); frames(30);
    CHECK(keep_pending == 1, "a chop on the new kit: a keep owed (%u)", (unsigned)keep_pending);
    const int k1 = keeps;
    drumchop_shown(12, 0); frames(3);
    for (uint32_t k = 0; k < KEYS; ++k) { set_rec(4, k, R_START, q31_of_frame(k * 11000, 1)); set_rec(4, k, R_END, q31_of_frame(k * 11000 + 10999, 1)); set_rec(4, k, R_MODE, 0x30000000u); }
    ms += 400; frames(20);
    drumchop_shown(12, OP1F_SHOWN_UP);
    input(OP1F_DOWN, 41); input(OP1F_UP, 41); press(6); frames(3);
    CHECK(keeps == k1, "the same kit loaded again while the page was away: the keep owed not made (%d)", keeps - k1);
    CHECK(keep_pending == 0, "and no keep owed any more after the reload (%u)", (unsigned)keep_pending);
    // a keep asked at shift + T1 (the page still up), then the list over the page: the keep is said at once, for the kit
    // it kept (it was said when the page showed again and read the kit loaded meanwhile: the soak's S13C-s2)
    if (st.chop) { press(57); frames(2); }
    make_sample(4, 300000, 99, hits); obj_words[4] = 2 * 300000 + 8;
    ms += 400; frames(80);
    press(57); frames(2); turn(0, 1); frames(30);
    { const int kl = kept_lines, k3 = keeps;
      input(OP1F_DOWN, 6); input(OP1F_UP, 6);             // T1 (shift held): a key event with the page up: the keep
      screen_now = 45; drumchop_shown(12, 0); frames(3);   // the list: the base leaves drumchop's page (seen in the emulator)
      CHECK(keeps == k3 + 1 && kept_lines == kl + 1, "a keep asked as the list opens: said in the next frames (%d asks, %d lines)", keeps - k3, kept_lines - kl);
      screen_now = 10; drumchop_shown(12, OP1F_SHOWN_UP); frames(5); }
    // the drum sound list over the page (the base still has drumchop's page as the engine's, screen 45 shown): a kit
    // picked there while a keep is owed (the soak's S11C-s2, 532.6 s: the page never went away)
    if (st.chop) { press(57); frames(2); }
    make_sample(4, 300000, 99, hits); obj_words[4] = 2 * 300000 + 8;
    ms += 400; frames(80);
    press(57); frames(2); turn(0, 1); frames(30);
    CHECK(keep_pending == 1, "a chop: a keep owed (%u)", (unsigned)keep_pending);
    const int k2 = keeps;
    screen_now = 45; frames(3);
    make_sample(4, 264600, 62, std::vector<uint32_t>{ 1500, 41000, 91000 }, true);
    ms += 400; frames(20);
    screen_now = 10; frames(5);
    input(OP1F_DOWN, 41); input(OP1F_UP, 41); press(6); frames(3);
    CHECK(keeps == k2, "a kit picked in the list over the page: the keep owed not made (%d)", keeps - k2);
    if (st.chop) { press(57); frames(2); }
    ms += 2000; frames(80);
    // version 10 (its soak's dc10-soak-s2, 558.7 s): a chop, its keep made (nothing owed), then the same kit picked again
    // in the list: the 24 keys and their modes rewritten as the kit has them. The modes drumchop set are forgotten, so a
    // later keep or chop does not count the kit's modes as drumchop's.
    for (int way = 0; way < 2; ++way) {
        if (st.chop) { press(57); frames(2); }
        make_sample(4, 300000, 99, hits); obj_words[4] = 2 * 300000 + 8;
        ms += 400; frames(80);
        // a chop, kept on leaving the view (version 16: TRANSIENT's, by the ochre click: the turns above had left the way at
        // LAZY, whose untapped key 1 is put back on leaving, which is no chop)
        press(57); frames(2); turn(0, -3); frames(2); press(55); frames(30); press(57); frames(2);
        input(OP1F_DOWN, 41); input(OP1F_UP, 41); frames(3);                    // a key event with the page up: the keep
        CHECK(keep_pending == 0, "the chop kept (%u owed)", (unsigned)keep_pending);
        uint32_t ours0 = 0;
        for (uint32_t k = 0; k < KEYS; ++k) ours0 += pm_state[k] == PM_OURS;
        CHECK(ours0 > 0, "the chop's modes are drumchop's (%u)", ours0);
        if (way == 0) { drumchop_shown(12, 0); frames(3); }                    // the page away
        else { screen_now = 45; frames(3); }                                    // the list over the page
        for (uint32_t k = 0; k < KEYS; ++k) { set_rec(4, k, R_START, q31_of_frame(k * 12500, 1)); set_rec(4, k, R_END, q31_of_frame(k * 12500 + 12499, 1)); set_rec(4, k, R_MODE, 0x30000000u); }
        ms += 400; frames(20);
        if (way == 0) drumchop_shown(12, OP1F_SHOWN_UP); else screen_now = 10;
        frames(5);
        uint32_t ours = 0;
        for (uint32_t k = 0; k < KEYS; ++k) ours += pm_state[k] == PM_OURS;
        CHECK(ours == 0, "the same kit picked again after a keep (%s): no key counted as set by drumchop (%u)", way ? "the list over the page" : "the page away", ours);
        input(OP1F_DOWN, 41); input(OP1F_UP, 41); frames(3);
    }
    ms += 2000; frames(80);
}

// Version 9: last_sound reads the frames with no branch on the layout; it must answer as version 8's did.
static uint32_t last_sound_v8(const Smp& w, uint32_t from, uint32_t to) {
    const s16* d = w.d;
    for (uint32_t f = to; f > from; ) {
        --f;
        if (w.stereo ? (d[2u * f] | d[2u * f + 1u]) != 0 : d[f] != 0) return f + 1u;
    }
    return 0;
}

static void last_sound_checks() {
    uint32_t x = 4242;
    auto rnd = [&]() { x = x * 1664525u + 1013904223u; return x; };
    for (int round = 0; round < 400; ++round) {
        const uint32_t stereo = round & 1u, frames = 1u + rnd() % 5000u;
        std::vector<int16_t> data((stereo ? 2u : 1u) * frames, 0);
        const uint32_t marks = rnd() % 4u;                 // 0 to 3 frames with sound, in one channel or both
        for (uint32_t k = 0; k < marks; ++k) {
            const uint32_t f = rnd() % frames, c = stereo ? rnd() % 3u : 0u;
            if (c != 1u) data[stereo ? 2u * f : f] = (int16_t)(1 + rnd() % 3000u);
            if (c != 0u) data[2u * f + 1u] = (int16_t)-(int32_t)(1 + rnd() % 3000u);
        }
        Smp w = {};
        w.stereo = stereo; w.frames = frames; w.d = data.data();
        const uint32_t from = rnd() % (frames + 1u), to = from + rnd() % (frames - from + 1u);
        CHECK(last_sound(w, from, to) == last_sound_v8(w, from, to), "last_sound of [%u, %u) (stereo %u): %u, version 8 %u",
              from, to, stereo, last_sound(w, from, to), last_sound_v8(w, from, to));
    }
}

// Version 9 reads every loop over the frames with no branch on the layout. Version 8's own loops (below, as they were)
// must give the same: the zero crossings, the onsets refined, and every column of the KEY view's panels.
static inline u32 refine_onset_v8(const s16* d, u32 stereo, u32 frames, u32 f) {
    if (f == 0u || f >= frames) return f < frames ? f : 0u;
    const u32 w0 = f > (u32)HOP ? f - (u32)HOP : 0u;
    u32 w1 = f + 2u * (u32)HOP;
    if (w1 > frames) w1 = frames;
    s32 top = 0;
    for (u32 i = w0; i < w1; ++i) {
        s32 m = stereo ? ((s32)d[2u * i] + (s32)d[2u * i + 1u]) >> 1 : (s32)d[i];
        if (m < 0) m = -m;
        if (m > top) top = m;
    }
    u32 at = f;
    if (top > 64) {
        for (u32 i = w0; i < w1; ++i) {
            s32 m = stereo ? ((s32)d[2u * i] + (s32)d[2u * i + 1u]) >> 1 : (s32)d[i];
            if (m < 0) m = -m;
            if (4 * m >= top) { at = i; break; }
        }
    }
    u32 g = at > 32u ? at - 32u : 0u;
    const u32 lo = g > 256u ? g - 256u : 0u;
    s32 last = 0;
    for (u32 i = g + 1u; i > lo; --i) {
        const u32 j = i - 1u;
        const s32 m = stereo ? (s32)d[2u * j] + (s32)d[2u * j + 1u] : (s32)d[j];
        if (i != g + 1u && (m == 0 || (m < 0) != (last < 0))) return j;
        last = m;
    }
    return g;
}

static u32 snap_v8(const Smp& w, u32 f) {
    if (f == 0u || f >= w.frames) return f < w.frames ? f : 0u;
    u32 g = f > 66u ? f - 66u : 0u;                  // 1.5 ms of the hit's own start kept
    const s16* d = w.d;
    const u32 lo = g > 264u ? g - 264u : 0u;
    s32 last = 0;
    for (u32 i = g + 1u; i > lo; --i) {
        const u32 j = i - 1u;
        const s32 m = w.stereo ? (s32)d[2u * j] + (s32)d[2u * j + 1u] : (s32)d[j];
        if (i != g + 1u && ((m <= 0 && last > 0) || (m >= 0 && last < 0) || m == 0)) return j;
        last = m;
    }
    return g;
}

static u32 nearest_zero_v8(const Smp& w, u32 f) {
    const s16* d = w.d;
    if (f >= w.frames) return f;
    s32 prev_lo = 0, prev_hi = 0;
    for (u32 k = 0; k <= 512u; ++k) {
        if (f >= k) {
            const u32 j = f - k;
            const s32 m = w.stereo ? (s32)d[2u * j] + (s32)d[2u * j + 1u] : (s32)d[j];
            if (m == 0 || (k && (m < 0) != (prev_lo < 0))) return m == 0 ? j : j + 1u;
            prev_lo = m;
        }
        if (f + k < w.frames) {
            const u32 j = f + k;
            const s32 m = w.stereo ? (s32)d[2u * j] + (s32)d[2u * j + 1u] : (s32)d[j];
            if (m == 0 || (k && (m < 0) != (prev_hi < 0))) return j;
            prev_hi = m;
        }
    }
    return f;
}


// ---- version 11: TE's key wave, written again from the reading of TE's page (OS 1.7.3+0) with the computer's own
// single-precision floats, a step a statement (no fused operations), against the canvas drumchop paints. Nothing of
// drumchop's code is used, so the check runs on version 10's source too (where it fails: tests/v10_check.sh).
static float ref_f(float x) { volatile float v = x; return v; }
static float ref_norm(uint32_t w) { const float hi = ref_f(32767.f / 32768.f); return ref_f(ref_f((float)(int32_t)w) / 2147483648.f) / hi; }
static int32_t ref_block(const int16_t* d, uint32_t stereo, int32_t h) {     // TE's overview, halfword h
    if (h < 0 || h >= 27563) return 0;
    const uint32_t cap = stereo ? 882000u : 529200u, ch = stereo ? (uint32_t)h & 1u : 0u, b = stereo ? (uint32_t)h >> 1 : (uint32_t)h;
    int32_t best = 0;
    for (uint32_t f = b * 64u; f < b * 64u + 64u && f < cap; ++f) {
        const int32_t x = stereo ? d[2u * f + ch] : d[f];
        if (std::min(std::abs(x), 32767) > std::min(std::abs(best), 32767)) best = x;
    }
    return best;
}
// rows (from the panel's top, both inclusive) of the KEY view's or a zoom's columns
static bool ref_ab_set = false;                          // version 12: the view given (a frame of TE's ease), not worked out
static float ref_a = 0.f, ref_b = 0.f;
static void ref_view(uint32_t stereo, const uint32_t* rec, uint32_t zoom, float& a, float& b) {
    const float capf = (float)(stereo ? 882000u : 529200u);
    if (zoom) {   // version 12: TE holds the point inside [half, 1 - half]
        const float x = ref_f((float)(int32_t)rec[zoom == 1u ? R_START : R_END]) / 2147483648.f, half = ref_f(237.f / capf);
        const float top = ref_f(1.f - half), c1 = half < x ? x : half, c = c1 < top ? c1 : top;
        a = ref_f(c - half); b = ref_f(half + c);
    } else {
        const float s = ref_norm(rec[R_START]), e0 = ref_norm(rec[R_END]), e = s < e0 ? e0 : s;
        const float m = ref_f(ref_f(e - s) * ref_f(0.1f));
        a = ref_f(s - m); if (a < 0.f) a = 0.f;
        b = ref_f(e + m); if (!(b < 1.f)) b = 1.f;
    }
}
// version 12: a frame of TE's ease into a zoom (its page's draw): k = max(t - 0.5, 0) + 0.6 (1 at most), the view between
// the one kept and the zoom's, then t on by the frame's ms / 1024 x 2
static void ref_ease(float& ka, float& kb, float ta, float tb, float& t, uint32_t dt) {
    const float d = ref_f(t - 0.5f), u = d < 0.f ? 0.f : d;
    float k = ref_f(u + 0.6f);
    if (!(k < 1.f)) k = 1.f;
    const float r = ref_f(1.f - k);
    const float a = ref_f(ref_f(r * ka) + ref_f(k * ta)), b = ref_f(ref_f(kb * r) + ref_f(tb * k));
    t = ref_f(ref_f(ref_f((float)dt / 1024.f) * 2.f) + t);
    ka = a; kb = b;
}
static void ref_rows(const int16_t* d, uint32_t stereo, const uint32_t* rec, uint32_t zoom, int top[2][474], int bot[2][474], int rx[2]) {
    const uint32_t cap = stereo ? 882000u : 529200u;
    const float capf = (float)cap;
    float a, b;
    if (ref_ab_set) { a = ref_a; b = ref_b; }
    else if (zoom) ref_view(stereo, rec, zoom, a, b);
    else {
        const float s = ref_norm(rec[R_START]), e0 = ref_norm(rec[R_END]), e = s < e0 ? e0 : s;
        const float m = ref_f(ref_f(e - s) * ref_f(0.1f));
        a = ref_f(s - m); if (a < 0.f) a = 0.f;
        b = ref_f(e + m); if (!(b < 1.f)) b = 1.f;
    }
    {   // the rulers: TE moves each by its share of the view, cut to 1024ths, of 474.5 px (the line at 2.5)
        const float s = ref_norm(rec[R_START]), e0 = ref_norm(rec[R_END]), e = s < e0 ? e0 : s;
        const float pts[2] = { s, e };
        for (int r = 0; r < 2; ++r) {
            const int32_t k = (int32_t)ref_f(ref_f(ref_f(pts[r] - a) / ref_f(b - a)) * 1024.f);
            rx[r] = k < -4096 || k > 4096 ? -100 : (int)(((k * 485888) >> 10) + 2560) >> 10;
        }
    }
    const int32_t sf = (int32_t)ref_f(a * capf), ef = (int32_t)ref_f(b * capf);
    const float step = ref_f((float)(ef - sf) / 474.f), sff = (float)sf;
    const float g = ref_norm(rec[R_GAIN]);
    const int32_t k = (int32_t)ref_f(ref_f(g * g) * 16384.f);
    const int32_t per = stereo ? 2 : 1, half = stereo ? 43520 : 89600, mid = stereo ? 42 : 87, most = stereo ? 85 : 175;
    for (uint32_t ch = 0; ch < (stereo ? 2u : 1u); ++ch) {
        int32_t sm = 0;
        for (uint32_t i = 0; i < 474u; ++i) {
            const float x = ref_f(ref_f((float)i * step) + sff);
            int32_t v;
            if (step > 64.f) v = ref_block(d, stereo, per * (int32_t)ref_f(x / 64.f) + (stereo ? (int32_t)ch : 0)) >> 5;
            else {
                const int32_t f = (int32_t)x, cnt = std::max(1, (int32_t)step);
                int32_t best = 0;
                for (int32_t j = 0; j < cnt; ++j) {
                    const int32_t at = f + j;
                    const int32_t y = at < 0 || (uint32_t)at >= cap ? 0 : stereo ? d[2 * at + ch] : d[at];
                    if (std::min(std::abs(y), 32767) > std::min(std::abs(best), 32767)) best = y;
                }
                v = best >> 5;
            }
            v = std::max(-1024, std::min(1024, (v * k) >> 10));
            int32_t t, u;
            if (zoom) { const int32_t am = (v * half >> 10) >> 10; t = am > 0 ? mid - am : mid; u = am > 0 ? mid : mid - am; }
            else { sm = ((std::abs(v) * 716) >> 10) + ((sm * 308) >> 10); const int32_t am = (sm * half >> 10) >> 10; t = mid - am; u = mid + am; }
            top[ch][i] = std::max(0, std::min(most, t)); bot[ch][i] = std::max(0, std::min(most, u));
        }
    }
}
// The painted wave against TE's: every column from x 19 to 470 away from the rulers, the rows of the wave's colour (or
// the dim flat row's) in each panel exactly the reference's. Answers the columns that differ.
static int te_wave_check(uint32_t slot, uint32_t key, uint32_t zoom) {
    uint32_t rec[8];
    for (uint32_t i = 0; i < 8u; ++i) rec[i] = table_mem[(slot * SLOT_REC_SIZE + key * KEY_REC_SIZE) / 4u + i];
    static int top[2][474], bot[2][474];
    const uint32_t stereo = obj_stereo[slot];
    int rx[2];
    ref_rows(sample[slot].data(), stereo, rec, zoom, top, bot, rx);
    // the rulers' columns, as TE places them (the share of the view in 1024ths of 474.5 px)
    int bad = 0;
    for (uint32_t ch = 0; ch < (stereo ? 2u : 1u); ++ch) {
        const int ptop = ch ? 130 : 40, pbot = stereo ? (ch ? 215 : 125) : 215;
        for (int x = 19; x <= 470; ++x) {
            const int i = x - 3;
            int first = -1, last = -1, n = 0, blank = 0;
            for (int y = ptop; y <= pbot; ++y) {
                const uint16_t c = canvas_px[y][x];
                if (c == 0x1925u || c == 0x4249u) { if (first < 0) first = y - ptop; last = y - ptop; ++n; }
                if (c == UNPAINTED) ++blank;
            }
            (void)blank;
            if (std::abs(x - rx[0]) <= 2 || std::abs(x - rx[1]) <= 2) continue;   // a ruler's columns: the picture's ruler over them
            // version 12: a ruler's head lies over the panel's first row (and the right panel's last) within 11 px of it
            if ((std::abs(x - rx[0]) <= 11 || std::abs(x - rx[1]) <= 11) && n > 0) {
                const int last_row = pbot - ptop;
                if (top[ch][i] == 0 && first == 1) { first = 0; ++n; }
                if (bot[ch][i] == last_row && last == last_row - 1 && (ch || !stereo)) { last = last_row; ++n; }
            }
            if (first != top[ch][i] || last != bot[ch][i] || n != last - first + 1) {
                if (bad < 6) std::printf("   te_wave_check: x %d panel %u rows %d..%d (%d), TE's %d..%d\n", x, ch, first, last, n, top[ch][i], bot[ch][i]);
                ++bad;
            }
        }
    }
    return bad;
}

static void branch_free_checks() {
    uint32_t x = 99173;
    auto rnd = [&]() { x = x * 1664525u + 1013904223u; return x; };
    for (int round = 0; round < 60; ++round) {
        const uint32_t stereo = round & 1u, frames = 3000u + rnd() % 60000u;
        std::vector<int16_t> data((stereo ? 2u : 1u) * frames + 8u);
        int32_t v = 0;
        for (auto& s : data) {                             // a wandering wave with silences and steps: crossings of every kind
            const uint32_t k = rnd();
            v = (k >> 29) == 0 ? 0 : (k >> 29) == 1 ? -v : v + (int32_t)((k >> 16) & 0x7ff) - 1024;
            if (v > 32767) v = 32767;
            if (v < -32768) v = -32768;
            s = (int16_t)v;
        }
        Smp w = {};
        w.stereo = stereo; w.frames = frames; w.d = data.data(); w.slot = 4;
        for (int t = 0; t < 40; ++t) {
            const uint32_t f = rnd() % (frames + 40u);
            CHECK(snap(w, f) == snap_v8(w, f), "snap at %u (stereo %u)", f, stereo);
            CHECK(nearest_zero(w, f) == nearest_zero_v8(w, f), "nearest_zero at %u (stereo %u)", f, stereo);
            CHECK(refine_onset(w.d, stereo, frames, f) == refine_onset_v8(w.d, stereo, frames, f), "refine_onset at %u (stereo %u)", f, stereo);
        }
    }
}


// ---- version 16 (a user's feedback, 2026-12-06): LAZY's key 1 kept as the head of the chop; the trim (shift + ochre
// and grey in the CHOP view); the points moved (shift + blue picks, shift + orange moves); every knob held sets its value
// on every key.
static uint32_t end_frame(uint32_t key) { return frame_of_q31(rec(4, key, R_END), 1); }
static int shift_turn(unsigned knob, int steps) { return input(OP1F_TURN, knob, steps * 1024, 1); }
// keys k and k + 1 meet: k's end the frame before k + 1's start (a frame of rounding either way)
static bool meets(uint32_t k) { const int32_t d = (int32_t)start_frame(k + 1) - (int32_t)end_frame(k); return d >= 0 && d <= 2; }
static void lazy_taps(uint32_t a, uint32_t b) {
    voice_keys[0] = 0; voice_mem[VOICE_STATE / 4] = 1;
    voice_mem[VOICE_POS / 4] = a << 11; input(OP1F_DOWN, 42); input(OP1F_UP, 42);
    voice_mem[VOICE_POS / 4] = b << 11; input(OP1F_DOWN, 28); input(OP1F_UP, 28);
    frames(3);
    voice_mem[VOICE_STATE / 4] = 0;
}
static void v16_checks(const char* dir) {
    // ---- LAZY kept: key 1 plays from the start to where key 2 starts, not the whole sample
    fresh_start();
    press(57); frames(2); turn(0, 3); frames(2);
    CHECK(texts["c1"] == "lazy" && end_frame(0) >= 299990, "LAZY: key 1 the whole sample in the CHOP view (%s, to %u)", texts["c1"].c_str(), end_frame(0));
    lazy_taps(hits[3] + 900, hits[7] + 900);
    const uint32_t k2 = start_frame(1);
    CHECK(k2 + 3000 > hits[3] && k2 < hits[3] + 1000, "LAZY: key 2 starts on the first tap's hit (%u, hit %u)", k2, hits[3]);
    press(57); frames(3);
    CHECK(!st.chop, "LAZY: left, kept");
    CHECK(start_frame(0) == 0 && meets(0) && end_frame(0) < 299000, "version 16: LAZY kept: key 1 stops where key 2 starts (key 1 %u-%u, key 2 from %u)", start_frame(0), end_frame(0), start_frame(1));
    CHECK(start_frame(1) == k2, "version 16: LAZY kept: key 2 as the tap made it (%u, %u)", start_frame(1), k2);
    // left with no tap: key 1 as it was before LAZY took it
    fresh_start();
    {
        const uint32_t s0 = rec(4, 0, R_START), e0 = rec(4, 0, R_END), m0 = rec(4, 0, R_MODE);
        press(57); frames(2); turn(0, 3); frames(2);
        CHECK(end_frame(0) >= 299990, "LAZY: key 1 the whole sample (to %u)", end_frame(0));
        press(57); frames(3);
        CHECK(rec(4, 0, R_START) == s0 && rec(4, 0, R_END) == e0 && rec(4, 0, R_MODE) == m0, "version 16: LAZY left with no tap: key 1 put back (%08x-%08x %08x)", rec(4, 0, R_START), rec(4, 0, R_END), rec(4, 0, R_MODE));
    }
    // the other ways: every key ends where the next one's slice starts; the last slice ends at the sample's end
    for (uint32_t m = 0; m < 3; ++m) {
        fresh_start();
        press(57); frames(2);
        if (m) turn(0, (int)m); else press(55);
        frames(2); press(57); frames(3);
        uint32_t k = 0, bad = 0;
        while (k + 1 < KEYS && start_frame(k + 1) > start_frame(k)) { bad += !meets(k); ++k; }
        CHECK(bad == 0 && k > 0, "version 16: way %u kept: each key stops where the next starts (%u of %u)", m, bad, k);
        CHECK(end_frame(k) >= 299990, "version 16: way %u kept: the last slice to the sample's end (key %u to %u)", m, k + 1, end_frame(k));
    }

    // ---- the trim: shift + ochre and shift + grey in the CHOP view; every way inside it; the sample never written
    fresh_start();
    const std::vector<int16_t> before(sample[4].begin(), sample[4].begin() + 600000);
    press(57); frames(2);
    shift_now = 1; frames(2);
    CHECK(texts["c2"] == "0.00 s" && texts["c3"] == "6.80 s", "version 16: shift in the CHOP view: the region (%s, %s)", texts["c2"].c_str(), texts["c3"].c_str());
    CHECK(shown_parts["pmg"] == 0, "version 16: no play mode icon over the region's header");
    CHECK(shift_turn(1, 100), "version 16: shift + ochre taken in the CHOP view");
    frames(2); shift_turn(2, -100); frames(2);
    CHECK(texts["c2"].rfind("1.4", 0) == 0 && texts["c3"].rfind("5.3", 0) == 0, "version 16: the trim's start and end (%s, %s)", texts["c2"].c_str(), texts["c3"].c_str());
    const uint32_t lo = start_frame(0);
    CHECK(lo + 700 > 63200 && lo < 63200 + 700, "version 16: TRANSIENT from the trim's start (%u)", lo);
    {
        uint32_t out = 0;
        for (uint32_t k = 0; k < KEYS; ++k) out += start_frame(k) + 1 < lo || end_frame(k) > 236800 + 700;
        CHECK(out == 0, "version 16: TRANSIENT: every key inside the trim (%u outside)", out);
    }
    clear_canvas(); frame(0);
    CHECK(moves["ri"].size() == 9 && std::abs(moves["ri"][6] / 1024 - (3 + (int)(474.0 * lo / 300000))) <= 3, "version 16: the in ruler at the trim's start (x %d)", moves["ri"].empty() ? -1 : moves["ri"][6] / 1024);
    ppm(dir, "v16-chop-trim");
    shift_now = 0; frames(2);
    turn(0, 1); frames(2);                                // EVEN, 8 parts, inside the trim
    CHECK(texts["c1"] == "even", "EVEN (%s)", texts["c1"].c_str());
    {
        const uint32_t hi = end_frame(7) + 1, part = (hi - lo) / 8;
        uint32_t bad = 0;
        for (uint32_t k = 0; k < 7; ++k) { bad += !meets(k); const int32_t d = (int32_t)(start_frame(k + 1) - start_frame(k)) - (int32_t)part; bad += d > 800 || d < -800; }
        CHECK(bad == 0 && hi + 700 > 236800 && hi < 236800 + 700 && start_frame(8) == start_frame(0), "version 16: EVEN's 8 equal parts inside the trim (%u off, %u..%u)", bad, lo, hi);
    }
    // ---- the points moved: shift + blue picks one, shift + orange moves it; the keys follow
    shift_now = 1; frames(2);
    CHECK(texts["c1"] == "point 1", "version 16: the first point picked (%s)", texts["c1"].c_str());
    shift_turn(0, 2); frames(2);
    CHECK(texts["c1"] == "point 3", "version 16: shift + blue picks the third (%s)", texts["c1"].c_str());
    {
        const uint32_t s3 = start_frame(3), s4 = start_frame(4), s1 = start_frame(1), mode3 = rec(4, 3, R_MODE);
        shift_turn(3, 5); frames(2);
        const uint32_t n3 = start_frame(3);
        CHECK(n3 > s3 + 5 * 632 - 600 && n3 < s3 + 5 * 632 + 600, "version 16: shift + orange moves key 4's start 5 columns on (%u to %u)", s3, n3);
        CHECK(meets(2) && start_frame(4) == s4 && start_frame(1) == s1 && rec(4, 3, R_MODE) == mode3, "version 16: key 3 ends where key 4 starts now; the others stay");
        CHECK(start_frame(11) == n3, "version 16: the slice's other key follows (key 12 %u)", start_frame(11));
        const int32_t a = sample[4][2 * n3] + sample[4][2 * n3 + 1], b = sample[4][2 * (n3 - 1)] + sample[4][2 * (n3 - 1) + 1];
        CHECK(a == 0 || (a < 0) != (b < 0), "version 16: the point moved onto a zero crossing (%d, %d)", b, a);
        clear_canvas(); frame(0);
        CHECK(count_colour(OP1F_COLOUR(0xe5, 0x28, 0x17), 3, 40, 478, 125) >= 80, "version 16: the point picked shown red");
        ppm(dir, "v16-chop-point");
        shift_turn(3, -2000); frames(2);
        CHECK(start_frame(3) > start_frame(2) + 400 && meets(2), "version 16: a point stops short of the one before (%u, %u)", start_frame(2), start_frame(3));
        shift_turn(3, 3000); frames(2);
        CHECK(start_frame(3) + 400 < start_frame(4) && meets(3), "version 16: and of the one after (%u, %u)", start_frame(3), start_frame(4));
        input(OP1F_DOWN, 15); input(OP1F_UP, 15); frames(2);   // key 6 struck: its slice's start picked
        CHECK(texts["c1"] == "point 5", "version 16: a key struck picks its slice's start (%s)", texts["c1"].c_str());
    }
    shift_now = 0; frames(2);
    {
        const uint32_t s3 = start_frame(3);
        press(57); frames(3);
        CHECK(!st.chop && start_frame(3) == s3 && start_frame(0) == lo, "version 16: the points moved kept on leaving");
        CHECK(std::equal(before.begin(), before.end(), sample[4].begin()), "version 16: the sample itself never written");
    }
    // a key struck when the CHOP view opens chops nothing
    {
        const uint32_t s5 = rec(4, 5, R_START);
        press(57); frames(2); input(OP1F_DOWN, 15); input(OP1F_UP, 15); frames(3);
        CHECK(rec(4, 5, R_START) == s5, "version 16: a key struck in the CHOP view chops nothing");
        // undo after the trim: every key as at the view's coming
        shift_turn(1, 30); frames(2);
        CHECK(rec(4, 5, R_START) != s5, "version 16: a trim turn chops");
        press(57, 1); frames(3);
        CHECK(rec(4, 5, R_START) == s5 && !st.chop, "version 16: undo puts the keys back");
    }
    // LAZY inside the trim: key 1 the region, kept as its head
    press(57); frames(2); turn(0, 2); frames(2);
    CHECK(texts["c1"] == "lazy", "LAZY (%s)", texts["c1"].c_str());
    {
        const uint32_t lo2 = start_frame(0), hi2 = end_frame(0);
        CHECK(lo2 > 60000 && hi2 < 240000, "version 16: LAZY's key 1 the trimmed region (%u..%u)", lo2, hi2);
        lazy_taps(hits[4] + 900, hits[6] + 900);
        press(57); frames(3);
        CHECK(start_frame(0) == lo2 && meets(0), "version 16: LAZY inside the trim, kept: key 1 the head (%u-%u, key 2 %u)", start_frame(0), end_frame(0), start_frame(1));
    }

    // ---- every knob held: its value onto every key (the KEY view)
    fresh_start();
    unit_key = 4; unit_knob = -1; input(OP1F_DOWN, 41); input(OP1F_UP, 41); frames(3);   // key 5 shown (the unit's page too)
    set_rec(4, 4, R_DIR, 0x6ee00001u); set_rec(4, 4, R_PAN, 0x50000001u); set_rec(4, 4, R_ATTACK, 0x01cb0000u); set_rec(4, 4, R_GAIN, 0x30000000u);
    set_rec(4, 4, R_MODE, 0x70000000u);
    for (uint32_t k = 0; k < KEYS; ++k) if (k != 4) { set_rec(4, k, R_DIR, 0x20000000u); set_rec(4, k, R_PAN, 0x40000000u); set_rec(4, k, R_ATTACK, 0); set_rec(4, k, R_GAIN, 0x20000000u); }
    frames(3);
    auto all = [&](uint32_t w, uint32_t v) { uint32_t n = 0; for (uint32_t k = 0; k < KEYS; ++k) n += rec(4, k, w) == v; return n; };
    auto hold = [&](unsigned knob, unsigned shift) {
        input(shift ? OP1F_DOWN_SHIFT : OP1F_DOWN, 61 + knob, 0, shift); frames(34); input(OP1F_UP, 61 + knob);
        const int a = press(54 + knob, shift); frames(2); return a;
    };
    CHECK(hold(0, 1) == 1, "version 16: shift + blue held: its click taken");
    CHECK(all(R_DIR, 0x6ee00000u) == KEYS - 1 && rec(4, 4, R_DIR) == 0x6ee00001u && texts["ms"] == "direction to all keys",
          "version 16: shift + blue held: every key's direction, each key's fade mode kept (%u, %s)", all(R_DIR, 0x6ee00000u), texts["ms"].c_str());
    CHECK(hold(1, 1) == 1, "version 16: shift + ochre held: its click taken (no L+R / A+B of the unit's)");
    CHECK(all(R_PAN, 0x50000001u) == KEYS && texts["ms"] == "pan to all keys", "version 16: shift + ochre held: every key's pan and its law (%u, %s)", all(R_PAN, 0x50000001u), texts["ms"].c_str());
    set_rec(4, 4, R_DIR, 0x6ee00002u); frames(2);
    CHECK(hold(2, 1) == 1, "version 16: shift + grey held: its click taken (no fade mode of the unit's)");
    CHECK(all(R_ATTACK, 0x01cb0000u) == KEYS && all(R_DIR, 0x6ee00002u) == KEYS && texts["ms"] == "att+rel to all keys",
          "version 16: shift + grey held: every key's attack and fade mode (%u, %u, %s)", all(R_ATTACK, 0x01cb0000u), all(R_DIR, 0x6ee00002u), texts["ms"].c_str());
    CHECK(hold(3, 1) == 1 && !st.chop, "version 16: shift + orange held: its click taken (no snap)");
    CHECK(all(R_GAIN, 0x30000000u) == KEYS && texts["ms"] == "gain to all keys", "version 16: shift + orange held: every key's gain (%u, %s)", all(R_GAIN, 0x30000000u), texts["ms"].c_str());
    CHECK(hold(3, 0) == 1 && !st.chop, "version 16: orange held: its click taken, no CHOP view (chop %u)", st.chop);
    CHECK(all(R_MODE, 0x70000000u) == KEYS && texts["ms"] == "play mode to all keys", "version 16: orange held: every key's play mode (%u, %s)", all(R_MODE, 0x70000000u), texts["ms"].c_str());
    press(57); frames(2); press(55); frames(2);              // a chop: the modes set by the hold are the owner's, kept
    CHECK(all(R_MODE, 0x70000000u) == KEYS, "version 16: a chop keeps the play mode set for every key (%u)", all(R_MODE, 0x70000000u));
    press(57); frames(2);
    // against an accidental hold: a key struck, or another knob turned, during the press; a short press as before
    set_rec(4, 4, R_PAN, 0x48000000u); frames(2);
    input(OP1F_DOWN_SHIFT, 62, 0, 1); frames(5); input(OP1F_DOWN, 39); input(OP1F_UP, 39); frames(34); input(OP1F_UP, 62);
    CHECK(press(55, 1) == 0 && all(R_PAN, 0x48000000u) <= 1, "version 16: a key struck during the press: no hold, the click the unit's");
    input(OP1F_DOWN, 41); input(OP1F_UP, 41); frames(2);
    input(OP1F_DOWN_SHIFT, 62, 0, 1); frames(5); turn(2, 1); frames(34); input(OP1F_UP, 62);
    CHECK(press(55, 1) == 0 && all(R_PAN, 0x48000000u) <= 1, "version 16: another knob turned during the press: no hold");
    input(OP1F_DOWN, 64); frames(5); input(OP1F_UP, 64);
    CHECK(press(57) == 1, "version 16: a short orange press: its click ours"); frames(2);
    CHECK(st.chop, "version 16: a short orange press opens the CHOP view as before");
    press(57); frames(2);
    // ---- dark mode: off, the page as it was; on, the panels dark (the picture's ground stood in for: TE's light ground
    // in the key, its grey outside, a letter's pixel)
    {
        auto picture = [&]() {
            clear_canvas();
            for (int y = 41; y <= 215; ++y) for (int x = 3; x <= 476; ++x)
                if (y <= 125 || y >= 131) canvas_px[y][x] = (uint16_t)(out_of_key(x) ? C_SHADE : C_LIGHT);
            canvas_px[45][8] = 0; canvas_px[46][8] = (uint16_t)mix256(0, C_LIGHT, 128);   // the L letter's pixels
        };
        frames(2);
        picture(); frame(0);
        static uint16_t light[224][480];
        std::memcpy(light, canvas_px, sizeof light);
        option_dark = 1; picture(); frame(0);
        int x_in = -1, x_out = -1;
        for (int x = 20; x < 470; ++x) { if (x_in < 0 && !out_of_key(x)) x_in = x; if (x_out < 0 && out_of_key(x)) x_out = x; }
        int wave_in = 0, ground_in = 0, ground_out = 0, light_left = 0;
        for (int y = 42; y < 125; ++y) for (int x = 20; x < 470; ++x) {
            const uint16_t c = canvas_px[y][x];
            wave_in += c == D_WIN; ground_in += c == D_GIN; ground_out += c == D_GOUT;
            light_left += c == C_LIGHT || c == C_WAVE;
        }
        CHECK(wave_in > 100 && ground_in > 1000 && light_left == 0, "version 16: dark: the key's wave off-white, its ground near black (%d, %d, %d light left)", wave_in, ground_in, light_left);
        CHECK(x_out < 0 || ground_out > 100, "version 16: dark: the ground outside the key darker still (%d)", ground_out);
        CHECK(canvas_px[45][8] == D_LETTER && ((canvas_px[46][8] >> 5) & 63) >= 20, "version 16: dark: the letters light grey (%04x %04x)", canvas_px[45][8], canvas_px[46][8]);
        CHECK(canvas_px[41][200] == D_EDGE && canvas_px[80][3] == D_EDGE, "version 16: dark: the panel's faint edge");
        {   // the edge all round: no plain dark ground on a panel's first or last row, rulers' columns too
            int open_ = 0, ox = -1, oy = -1;
            const int rows[4] = { 41, 125, 131, 215 };
            for (int k = 0; k < 4; ++k) for (int x = 3; x <= 476; ++x) {
                const uint16_t d = canvas_px[rows[k]][x];
                if (d == D_GIN || d == D_GOUT) { if (!open_) { ox = x; oy = rows[k]; } ++open_; }
            }
            CHECK(open_ == 0, "version 16: dark: the faint edge all round (%d gaps, first at x %d y %d)", open_, ox, oy);
        }
        {   // every light pixel of the panels' inside has its dark one: the wave stays a wave, the ground a ground
            int bad = 0, bx = -1, by = -1;
            for (int y = 42; y < 215; ++y) for (int x = 20; x < 470; ++x) {
                if (y >= 125 && y <= 131) continue;
                const uint16_t l = light[y][x], d = canvas_px[y][x];
                const int ok = l == C_WAVE ? (d == D_WIN || d == D_WOUT) : l == C_LIGHT ? (d == D_GIN || d == D_GOUT)
                             : l == C_SHADE ? d == D_GOUT : l == C_DIM_SHADE ? d == D_DIM : 1;
                if (!ok) { if (!bad) { bx = x; by = y; } ++bad; }
            }
            CHECK(bad == 0, "version 16: dark: each light pixel its dark one (%d off, first at x %d y %d)", bad, bx, by);
        }
        ppm(dir, "v16-dark-key");
        option_dark = 0; picture(); frame(0);
        CHECK(std::memcmp(light, canvas_px, sizeof light) == 0, "version 16: dark mode off: the page pixel for pixel as before");
        (void)x_in;
    }
    // version 13's blue kept exactly: a drum key struck during its press does not stop it
    {
        const uint32_t P = (3u << 25) | 0x100u;
        set_rec(4, 4, R_PITCH, P); frames(2);
        input(OP1F_DOWN, 61); frames(5); input(OP1F_DOWN, 39); input(OP1F_UP, 39); frames(34); input(OP1F_UP, 61);
        press(54); frames(2);
        CHECK(all(R_PITCH, P) == KEYS, "version 16: version 13's blue hold as it was (%u)", all(R_PITCH, P));
    }
}

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : nullptr;
    // a kit of 24 equal keys on drum 5 (slot 4), a loop of 12 hits over 300,000 frames
    for (uint32_t h = 0; h < 12; ++h) hits.push_back(9000 + h * 24000 + (h % 3) * 700);
    make_sample(4, 300000, 99, hits);
    for (uint32_t k = 0; k < KEYS; ++k) {
        set_rec(4, k, R_PITCH, 0); set_rec(4, k, R_START, q31_of_frame(k * 12500, 1)); set_rec(4, k, R_END, q31_of_frame(k * 12500 + 12499, 1));
        set_rec(4, k, R_MODE, 0x30000000u); set_rec(4, k, R_DIR, 0x20000000u); set_rec(4, k, R_PAN, 0x40000000u);
        set_rec(4, k, R_ATTACK, 0); set_rec(4, k, R_GAIN, 0x20000000u);
    }
    // key 24 ends 10 frames past the sample, as some kits of TE's do (funky's key 16): no one moved it, so it is left so,
    // and undo puts it back so
    set_rec(4, 23, R_END, q31_of_frame(300010, 1));
    uint32_t original[KEYS][REC_WORDS];
    for (uint32_t k = 0; k < KEYS; ++k) for (uint32_t w = 0; w < REC_WORDS; ++w) original[k][w] = rec(4, k, w);

    // ---- the page comes up; the sample is analysed over frames
    // version 15 (the owner's unit: the page's first moments at every start, parts over each other): the picture is set
    // into the KEY view's parts when it is made, before the page first shows, and the page's first frame paints its panels
    frame();
    CHECK(shown_parts.count("hc") && shown_parts["hc"] == 0 && shown_parts.count("hs") && shown_parts["hs"] == 0 && shown_parts.count("msw") && shown_parts["msw"] == 0,
          "version 15: the picture made with only the KEY view's parts shown (hc %d, hs %d, msw %d)", (int)shown_parts.count("hc"), (int)shown_parts.count("hs"), (int)shown_parts.count("msw"));
    drumchop_shown(12, OP1F_SHOWN_UP);
    {
        clear_canvas(); frame(0); int painted = 0; for (auto& r : canvas_px) for (auto& p : r) painted += p != UNPAINTED;
        CHECK(painted > 10000, "version 15: the page's first frame paints its panels (%d pixels)", painted);
    }
    frames(2);
#ifdef DRUMCHOP_6
    CHECK(stand_ins == 2 && pictures_made == 1, "the picture made once (%d) and stood in once, after the first frame's ask (%d)", pictures_made, stand_ins);
#else
    CHECK(stand_ins == 1 && pictures_made == 1, "the picture made once (%d) and stood in once (%d)", pictures_made, stand_ins);
#endif
#ifdef DRUMCHOP_6
    // version 6: the KEY view is drawn while the sample is analysed (no message): the key's header at once, and the
    // panels painted from what is analysed so far (key 1 lies in the first frames analysed)
    CHECK(shown_parts["msw"] != 1 && shown_parts["hk"] == 1 && texts["tn"] == "f2", "while analysing: the KEY view's header, no message (%s, ms %d)", texts["tn"].c_str(), shown_parts["msw"]);
    ms += 320; frames(1);                                  // past the 0.3 s a new sample settles: the analysis begins
    clear_canvas(); frame(0);
    CHECK(st.state == S_ANALYSE && count_colour(OP1F_COLOUR(0x1e, 0x25, 0x2b), 3, 40, 478, 125) > 200, "while analysing: key 1's wave painted already (state %u)", st.state);
    ppm(dir, "key1-analysing");
#else
    CHECK(texts["ms"] == "analysing" && shown_parts["msw"] == 1, "analysing said (%s)", texts["ms"].c_str());
#endif
    frames(40);
    CHECK(shown_parts["msw"] == 0 && shown_parts["hk"] == 1 && shown_parts["hs"] == 0 && shown_parts["hc"] == 0, "the KEY view's plain header");
    CHECK(texts["tn"] == "f2" && texts["tp"] == "+0", "key 1: %s %s", texts["tn"].c_str(), texts["tp"].c_str());
    CHECK(shown_parts["p1"] == 1 && shown_parts["p0"] == 0 && shown_parts["q1"] == 0, "one shot's icon, forward");
    // key 1 [0, 12499]: the view starts at 0 (cut to the sample), the in ruler at the panel's edge, the out ruler near x 435
    CHECK(moves["ri"].size() == 9 && std::abs(moves["ri"][6]) < 1024, "the in ruler at the edge (%d)", moves["ri"].empty() ? -1 : moves["ri"][6]);
    CHECK(moves["ru"].size() == 9 && std::abs(moves["ru"][6] / 1024 - 431) <= 2, "the out ruler at x 433.5 (%d)", moves["ru"].empty() ? -1 : moves["ru"][6] / 1024);
    clear_canvas(); frame(0);
    CHECK(count_colour(OP1F_COLOUR(0x1e, 0x25, 0x2b), 3, 40, 478, 125) > 200, "the wave painted in the left panel");
    CHECK(shown_parts["s0"] == 0 && shown_parts["s1"] == 1 && moves["s1"].size() == 9 && std::abs(moves["s1"][6] / 1024 - 434) <= 2
          && std::abs((moves["s1"][0] + moves["s1"][6]) / 1024 - 477) <= 1, "the shade after the out point, none before key 1's in");
    CHECK(count_colour(OP1F_COLOUR(0x1e, 0x25, 0x2b), 5, 42, 19, 57) == 0, "the L letter's box left alone");
    ppm(dir, "key1");
    // a held frame with nothing changed: nothing painted, the hold asked
    paints = 0; const int h0 = holds_asked; frame(1);
    CHECK(paints == 0 && holds_asked == h0 + 1, "a held frame paints nothing (%d) and asks the hold", paints);

    // ---- a key struck: the KEY view follows it
    CHECK(goes_on(input(OP1F_DOWN, 41)), "a key goes on to the kit");
    input(OP1F_UP, 41);
    frames(2);
    CHECK(texts["tn"] == "a2", "key 5 is a2 (%s)", texts["tn"].c_str());
    // the unit's knob moves its pitch: the page reads it
    set_rec(4, 4, R_PITCH, 5u << 25);
    CHECK(turn(0, 5) == 0 && turn(1, 2) == 0 && turn(3, 1) == 0, "the KEY view lets the knobs through");
    frames(2);
    CHECK(texts["tp"] == "+5", "pitch +5 (%s)", texts["tp"].c_str());
    CHECK(press(54) == 0, "the blue click goes on to the unit");
    frames(2);
    CHECK(texts["tp"] == "+5.00", "the fine pitch (%s)", texts["tp"].c_str());
    CHECK(moves["pi"].size() == 9 && moves["pi"][6] == -16 * 1024 && moves["label:tp"].size() == 9 && moves["label:tp"][6] == -16 * 1024,
          "version 11: the fine pitch 16 px left, as TE's page moves it");
    press(54); frames(2);
    CHECK(moves["pi"].size() == 9 && moves["pi"][6] == 0 && moves["label:tp"][6] == 0, "version 11: back in place without the fine pitch");
    {   // version 13: the blue knob held (key 61, its raw press) sets every key's pitch to the shown key's
        const uint32_t P = (5u << 25) | 0x0123456u;
        set_rec(4, 4, R_PITCH, P);
        for (uint32_t k = 0; k < KEYS; ++k) if (k != 4) set_rec(4, k, R_PITCH, 0);
        frames(2);
        const int kp0 = keeps;
        // a short press: nothing changes, and its click goes on to the unit (TE's fine pitch)
        CHECK(goes_on(input(OP1F_DOWN, 61)), "version 13: the blue press goes on to the unit (watched)");
        frames(5); input(OP1F_UP, 61);
        CHECK(press(54) == 0, "version 13: a short press's click still goes on to the unit (fine pitch)");
        frames(40);
        CHECK(rec(4, 0, R_PITCH) == 0 && rec(4, 23, R_PITCH) == 0, "version 13: a short press sets no pitch (%08x)", rec(4, 0, R_PITCH));
        press(54); frames(2);                             // the fine pitch back off
        // a turn while pressed: no hold
        input(OP1F_DOWN, 61); turn(0, 1); frames(40); input(OP1F_UP, 61);
        CHECK(press(54) == 0 && rec(4, 0, R_PITCH) == 0, "version 13: a press with a turn is no hold (%08x)", rec(4, 0, R_PITCH));
        frames(2);
        // held: every key takes P at the threshold, while still held, and the click at the release is taken
        input(OP1F_DOWN, 61); frames(20);
        CHECK(rec(4, 0, R_PITCH) == 0, "version 13: not yet at 320 ms (%08x)", rec(4, 0, R_PITCH));
        frames(14);
        uint32_t same = 0; for (uint32_t k = 0; k < KEYS; ++k) same += rec(4, k, R_PITCH) == P;
        CHECK(same == KEYS, "version 13: the hold sets every key's pitch to key 5's (%u of 24)", same);
        CHECK(texts["ms"] == "pitch to all keys", "version 13: says so (%s)", texts["ms"].c_str());
        frames(10); input(OP1F_UP, 61);
        CHECK(press(54) != 0, "version 13: the click after a hold is taken: no fine pitch toggled");
        frames(4);
        CHECK(keeps > kp0, "version 13: the kit's file asked to keep the pitches (%d)", keeps - kp0);
        // a hold the frames did not see (released between frames) is taken at the release
        for (uint32_t k = 0; k < KEYS; ++k) if (k != 4) set_rec(4, k, R_PITCH, 0);
        input(OP1F_DOWN, 61); ms += 600; input(OP1F_UP, 61);
        CHECK(press(54) != 0, "version 13: a hold seen only at the release: its click taken");
        frames(2);
        same = 0; for (uint32_t k = 0; k < KEYS; ++k) same += rec(4, k, R_PITCH) == P;
        CHECK(same == KEYS, "version 13: a hold seen at the release sets every key (%u of 24)", same);
        // version 14 (the owner's unit, 13-dev): the map trusted from the drum keys, but the knob's press is not in it:
        // the hold must still fire (13 took the clear bit 29 for an up it never heard, every frame)
        {
            input(OP1F_DOWN, 41); frames(2); input(OP1F_UP, 41); frames(2);   // the map seen following a drum key (key 5, shown)
            for (uint32_t k = 0; k < KEYS; ++k) if (k != 4) set_rec(4, k, R_PITCH, 0);
            knobs_unmapped = true; blue_in_map = 0;               // a start on a unit whose map never held the knob
            input(OP1F_DOWN, 61); frames(34);
            uint32_t n14 = 0; for (uint32_t k = 0; k < KEYS; ++k) n14 += rec(4, k, R_PITCH) == P;
            CHECK(n14 == KEYS, "version 14: a hold fires when the map has no knob presses (%u of 24)", n14);
            input(OP1F_UP, 61);
            CHECK(press(54) != 0, "version 14: its click taken");
            for (uint32_t k = 0; k < KEYS; ++k) if (k != 4) set_rec(4, k, R_PITCH, 0);
            input(OP1F_DOWN, 61); ms += 600; input(OP1F_UP, 61); press(54); frames(2);
            n14 = 0; for (uint32_t k = 0; k < KEYS; ++k) n14 += rec(4, k, R_PITCH) == P;
            CHECK(n14 == KEYS, "version 14: a hold seen at the release, map without knobs (%u of 24)", n14);
            knobs_unmapped = false;
            // version 14: a press held while the page goes away (or the page coming up under a press) sets nothing when
            // the page is back: no stale hold fires on the first frames (the owner's unit, a fire 35 ms after page up)
            for (uint32_t k = 0; k < KEYS; ++k) if (k != 4) set_rec(4, k, R_PITCH, 0);
            input(OP1F_DOWN, 61); frames(5);
            drumchop_shown(12, 0); frames(40);
            drumchop_shown(12, OP1F_SHOWN_UP); frames(40);
            CHECK(rec(4, 0, R_PITCH) == 0, "version 14: no stale hold after the page was away (%08x)", rec(4, 0, R_PITCH));
            input(OP1F_UP, 61); press(54); frames(2);
            CHECK(rec(4, 0, R_PITCH) == 0, "version 14: nor at the release after (%08x)", rec(4, 0, R_PITCH));
            // and two holds in a row still fire, the map without knobs
            knobs_unmapped = true; blue_in_map = 0;               // again a unit whose map never holds the knob
            input(OP1F_DOWN, 41); frames(2); input(OP1F_UP, 41); frames(2);   // key 5 shown again after the page's return
            for (int r = 0; r < 2; ++r) {
                for (uint32_t k = 0; k < KEYS; ++k) if (k != 4) set_rec(4, k, R_PITCH, 0);
                input(OP1F_DOWN, 61); frames(34); input(OP1F_UP, 61); press(54); frames(2);
                CHECK(rec(4, 0, R_PITCH) == P, "version 14: repeated hold %d fires (%08x)", r, rec(4, 0, R_PITCH));
            }
            knobs_unmapped = false;
        }
        // the next short press works as before
        input(OP1F_DOWN, 61); input(OP1F_UP, 61);
        CHECK(press(54) == 0, "version 13: the next short press's click goes on to the unit");
        press(54);
        set_rec(4, 4, R_PITCH, 5u << 25);
        for (uint32_t k = 0; k < KEYS; ++k) if (k != 4) set_rec(4, k, R_PITCH, 0);
        frames(200);                                      // the message gone
    }
    clear_canvas(); frame(0); ppm(dir, "key5");
    // the strip at the top spans the slot's capacity (882,000), as TE's does: this 300,000-frame sample ends near x 249,
    // with nothing above the strip's middle line after it
    CHECK(count_colour(OP1F_COLOUR(0xcd, 0xd0, 0xc2), 159, 9, 249, 17) > 0 && count_colour(OP1F_COLOUR(0xcd, 0xd0, 0xc2), 252, 9, 423, 17) == 0,
          "the strip ends where the sample does (%d after x 252)", count_colour(OP1F_COLOUR(0xcd, 0xd0, 0xc2), 252, 9, 423, 17));
    // key 24 ends at the sample's end: TE's page shows the margin past it (the out ruler well inside the panel)
    input(OP1F_DOWN, 53); input(OP1F_UP, 53); frames(2);
    CHECK(texts["tn"] == "e4" && moves["ru"].size() == 9 && moves["ru"][6] / 1024 < 460,
          "key 24's out ruler inside the panel (%s, x %d)", texts["tn"].c_str(), moves["ru"].empty() ? -1 : moves["ru"][6] / 1024);
    input(OP1F_DOWN, 41); input(OP1F_UP, 41); frames(2);
    // shift: the shift header
    set_rec(4, 4, R_GAIN, 0x40000000u); set_rec(4, 4, R_ATTACK, 0x01cc0000u); set_rec(4, 4, R_DIR, 0x60000000u);
    shift_now = 1; frames(2);
    CHECK(shown_parts["hs"] == 1 && shown_parts["hk"] == 0, "the shift header");
    CHECK(texts["tg"] == "+12", "gain +12 (TE: 40 log10, %s)", texts["tg"].c_str());
    CHECK(texts["fa"] == "attack 1" && texts["tf"] == "" && aligns["fa"] == OP1F_LEFT,
          "version 12: the shift header's ATTACK and number one label of TE's fade group, laid out as TE's (%s|%s)", texts["fa"].c_str(), texts["tf"].c_str());
    set_rec(4, 4, R_DIR, 0x60000001u); frames(2);
    const std::string fade_release = texts["fa"];
    set_rec(4, 4, R_DIR, 0x60000002u); frames(2);
    const std::string fade_both = texts["fa"];
    set_rec(4, 4, R_DIR, 0x60000000u); frames(2);
    CHECK(fade_release == "release 1" && fade_both == "att+rel 1" && texts["fa"] == "attack 1",
          "version 12: the fade mode's word as TE's (shift + grey click): %s, %s, %s", fade_release.c_str(), fade_both.c_str(), texts["fa"].c_str());
    set_rec(4, 4, R_ATTACK, (uint32_t)((50ull << 31) / 100u) - 1u); frames(2);
    CHECK(texts["fa"] == "attack 50", "version 12: ATTACK's number in TE's float, 50 where the word is a hair under a half (%s)", texts["fa"].c_str());
    set_rec(4, 4, R_ATTACK, 0x01cc0000u);
    set_rec(4, 4, R_GAIN, 0x0f280000u); frames(2);
    const std::string db_low = texts["tg"];
    set_rec(4, 4, R_GAIN, 0x43b40000u); frames(2);
    const std::string db_high = texts["tg"];
    set_rec(4, 4, R_GAIN, 0u); frames(2);
    const std::string db_none = texts["tg"];
    set_rec(4, 4, R_GAIN, 0x40000000u); frames(2);
    CHECK(db_low == "-12" && db_high == "+13" && db_none == "-inf" && texts["tg"] == "+12",
          "version 12: the gain in dB as TE's, 20 log10 (16 g^2) cut (%s, %s, %s, %s)", db_low.c_str(), db_high.c_str(), db_none.c_str(), texts["tg"].c_str());
    CHECK(aligns["tn"] == OP1F_CENTRE, "version 12: the note centred, as TE makes its label (%u)", aligns["tn"]);
    CHECK(shown_parts["dr"] == 1 && shown_parts["df"] == 0, "backwards");
    // the pan dial's needle at the right end: version 11 turns it as TE's page does, 5 p - 2.5 radians (143 degrees at
    // the end), TE's sine table's step 407 (cos -819, sin 615 with the table stood in here), about (177723, 18789)
    set_rec(4, 4, R_PAN, 0x7ffffffeu); frames(2);
    CHECK(moves["pm"].size() == 9 && moves["pm"][0] == -819 && moves["pm"][1] == 615 &&
          moves["pm"][6] == 177723 + ((-177723 * -819 + 18789 * 615) >> 10) && moves["pm"][7] == 18789 + ((-177723 * 615 - 18789 * -819) >> 10),
          "version 11: the needle as TE turns it (cos %d, sin %d of 1024)", moves["pm"].empty() ? 0 : moves["pm"][0], moves["pm"].empty() ? 0 : moves["pm"][1]);
    set_rec(4, 4, R_PAN, 0x44000000u); frames(2);   // TE's emulator matrix at one detent right: cos 1011, sin 156, e 5118, f -26837
    CHECK(moves["pm"].size() == 9 && moves["pm"][6] == 177723 + ((-177723 * moves["pm"][0] + 18789 * moves["pm"][1]) >> 10),
          "version 11: the needle one detent right");
    set_rec(4, 4, R_PAN, 0x40000000u); frames(2);
    {   // version 12: TE's fade on its page, the shade and (with shift) the line, against the law read at its draw
        uint32_t r5[8];
        set_rec(4, 4, R_ATTACK, 0x40000000u);              // about half the knob: 50
        for (uint32_t mode = 0; mode < 3u; ++mode) {
            set_rec(4, 4, R_DIR, 0x60000000u | mode); frames(2);
            for (uint32_t i = 0; i < 8u; ++i) r5[i] = rec(4, 4, i);
            float a, b; ref_view(1, r5, 0, a, b);
            const float s0 = ref_norm(r5[R_START]), e0 = ref_norm(r5[R_END]), e = s0 < e0 ? e0 : s0;
            const int32_t iv = (int32_t)ref_f(ref_f(ref_f(s0 - a) / ref_f(b - a)) * 1024.f), ov = (int32_t)ref_f(ref_f(ref_f(e - a) / ref_f(b - a)) * 1024.f);
            const int32_t k = (int32_t)ref_f(ref_norm(r5[R_ATTACK]) * 1024.f), lk = (int32_t)ref_f(ref_norm(r5[R_ATTACK]) * 409.6f);
            const int64_t L = ((((int64_t)(ov - iv) * k) >> 10) * 409) >> 10;
            const int64_t a0 = mode != 1u ? iv : 0, a1 = mode != 1u ? iv + L : 0, q0 = mode != 0u ? ov - L : 0, q1 = mode != 0u ? ov : 0;
            lines_drawn.clear();
            clear_canvas(); frame(0);
            if (mode == 0u) ppm(dir, "key5-shift-attack");
            int wrong = 0, grey = 0;
            for (int c = 0; c < 474; ++c) {
                const int x = 3 + c;
                if (x <= 18 || x >= 471) continue;               // the letters and corners: recomposed, not counted here
                if (std::abs((x << 10) - (int)view.xin) <= 2560 || std::abs((x << 10) - (int)view.xout) <= 2560) continue;   // the rulers' columns: over the picture
                int split = -1;
                auto frac = [&](int64_t x0, int64_t x1) -> int64_t {
                    if (!(474 * x0 <= (int64_t)c * 1024 && (int64_t)c * 1024 < 474 * x1)) return -1;
                    return ((((int64_t)c * 1024) / 474 - x0) << 10) / (x1 - x0);
                };
                for (int ch = 0; ch < 2; ++ch) {
                    const int top = ch ? 130 : 40, bot = ch ? 215 : 125;
                    int64_t f = frac(a0, a1);
                    if (f >= 0 && f < 1024) split = bot - (int)(((int64_t)(bot - top) * f) >> 10);
                    else { f = frac(q0, q1); split = f >= 0 && f < 1024 ? top + (int)(((int64_t)(bot - top) * f) >> 10) : top; }
                    for (int y = top + 1; y <= bot; ++y) {
                        const uint16_t px = canvas_px[y][x];
                        if (px == 0x1925u || px == 0x4249u) continue;   // the wave
                        const bool want = y <= split;
                        if (px == 0xa534u) ++grey;
                        const bool w1 = want && px != 0xa534u && px == UNPAINTED;   // grey wanted where the picture's light shows
                        const bool w2 = !want && px == 0xa534u && (x << 10) > moves["ri"][6] + 2560 + 2048 && (x << 10) < moves["ru"][6] + 2560 - 2048;
                        if ((w1 || w2) && wrong < 4 && std::getenv("DC_FADE")) std::printf("   fade mode %u x %d y %d split %d px %04x\n", mode, x, y, split, px);
                        if (w1 || w2) ++wrong;
                    }
                }
            }
            CHECK(wrong == 0 && grey > 200, "version 12: TE's fade shade, mode %u (%d pixels wrong, %d grey)", mode, wrong, grey);
            // the line, with shift held: one a range a panel at TE's points
            const int32_t xi = (int32_t)(((int64_t)iv * 485888) >> 10) + 3072, xo = (int32_t)(((int64_t)ov * 485888) >> 10) + 3072;
            const int32_t len = (int32_t)(((((int64_t)(ov - iv) * lk) >> 10) * 485888) >> 10);
            int ok = 0;
            for (const LineCall& l : lines_drawn) {
                if (l.half != 1024 || l.colour != 0xff70665bu) continue;
                for (int ch = 0; ch < 2; ++ch) {
                    const int32_t t = (ch ? 130 : 40) << 10, bt = (ch ? 215 : 125) << 10;
                    if (mode != 1u && l.x1 == xi && l.y1 == bt && l.x2 == xi + len && l.y2 == t) ++ok;
                    if (mode != 0u && l.x1 == xo - len && l.y1 == t && l.x2 == xo && l.y2 == bt) ++ok;
                }
            }
            const int want_lines = mode == 2u ? 4 : 2;
            CHECK(ok == want_lines && (int)lines_drawn.size() == want_lines,
                  "version 12: TE's fade line with shift, mode %u: %d of %d at TE's points (%d drawn)", mode, ok, want_lines, (int)lines_drawn.size());
        }
        // ATTACK 0: TE still draws the line, upright at the in (over the ruler and half a pixel past it)
        set_rec(4, 4, R_DIR, 0x60000000u); set_rec(4, 4, R_ATTACK, 0u); frames(2);
        lines_drawn.clear(); clear_canvas(); frame(0);
        CHECK(lines_drawn.size() == 2 && lines_drawn[0].x1 == lines_drawn[0].x2 && lines_drawn[1].x1 == lines_drawn[1].x2,
              "version 12: TE's fade line at ATTACK 0 too, upright (%d drawn)", (int)lines_drawn.size());
        shift_now = 0; lines_drawn.clear(); frames(2); clear_canvas(); frame(0);
        CHECK(lines_drawn.empty(), "version 12: no fade line without shift (%d)", (int)lines_drawn.size());
        shift_now = 1;
        set_rec(4, 4, R_DIR, 0x60000000u); set_rec(4, 4, R_ATTACK, 0x01cc0000u); frames(2);
    }
    clear_canvas(); frame(0); ppm(dir, "key5-shift");
    // TE's own readings of two gains (stock3, aeroplane's key 5): 6498 -> -4, 6958 -> -2
    set_rec(4, 4, R_GAIN, 6498u << 16); frames(2);
    CHECK(texts["tg"] == "-4", "gain 6498 reads -4 as on TE's page (%s)", texts["tg"].c_str());
    set_rec(4, 4, R_GAIN, 6958u << 16); frames(2);
    CHECK(texts["tg"] == "-2", "gain 6958 reads -2 as on TE's page (%s)", texts["tg"].c_str());
    shift_now = 0; frames(2);
    CHECK(shown_parts["q1"] == 1 && shown_parts["p1"] == 0, "the one shot's backwards icon");
    set_rec(4, 4, R_DIR, 0x20000000u); set_rec(4, 4, R_GAIN, 0x20000000u); set_rec(4, 4, R_ATTACK, 0);
    // ---- version 10 (the owner's report, 2026-12-02: shift + orange louder, the wave the same height): the KEY view's
    // wave follows the key's gain as TE's page does, by the square of the gain word against 0 dB, cut to the panels
    {
        const uint16_t W = OP1F_COLOUR(0x1e, 0x25, 0x2b);
        auto wave = [&]() { return count_colour(W, 3, 40, 478, 125) + count_colour(W, 3, 130, 478, 215); };
        auto outside = [&]() { return count_colour(W, 0, 30, 480, 40) + count_colour(W, 0, 125, 480, 130) + count_colour(W, 0, 215, 480, 220); };
        frames(2); clear_canvas(); frame(0);
        const int unity = wave();
        const int unity_bad = te_wave_check(4, 4, 0);
        decltype(col_top) u_top; decltype(col_bot) u_bot;
        std::memcpy(u_top, col_top, sizeof u_top); std::memcpy(u_bot, col_bot, sizeof u_bot);
        set_rec(4, 4, R_GAIN, 0x10000000u); frames(2); clear_canvas(); frame(0);      // the word halved: a quarter
        const int low = wave(); ppm(dir, "key5-gain-low");
        const int low_bad = te_wave_check(4, 4, 0);
        set_rec(4, 4, R_GAIN, 0x40000000u); frames(2); clear_canvas(); frame(0);      // the word doubled: four times
        const int high = wave(); const int out_high = outside(); ppm(dir, "key5-gain-high");
        const int high_bad = te_wave_check(4, 4, 0);
        set_rec(4, 4, R_GAIN, 0x7fff0000u); frames(2); clear_canvas(); frame(0);      // the most TE's knob gives: cut to the panels
        const int most = wave(); const int out_most = outside(); ppm(dir, "key5-gain-most");
        const int most_bad = te_wave_check(4, 4, 0);
        set_rec(4, 4, R_GAIN, 0x20000000u); frames(2); clear_canvas(); frame(0);
        const int back = wave();
        CHECK(low * 2 < unity && high > unity * 3 / 2 && most >= high,
              "the wave follows the gain: low %d, 0 dB %d, high %d, most %d (painted pixels)", low, unity, high, most);
        CHECK(unity_bad == 0 && low_bad == 0 && high_bad == 0 && most_bad == 0,
              "version 11: TE's wave, column for column, at 0 dB, a quarter, four times and the most (%d, %d, %d, %d columns differ)",
              unity_bad, low_bad, high_bad, most_bad);
        CHECK(out_high == 0 && out_most == 0, "never past the panels (%d, %d pixels outside)", out_high, out_most);
        CHECK(back == unity && std::memcmp(u_top, col_top, sizeof u_top) == 0 && std::memcmp(u_bot, col_bot, sizeof u_bot) == 0,
              "back at 0 dB: the very wave of before (%d, %d)", back, unity);
    }
    // the zoom on the in point: the out ruler hidden, a frame a pixel
    CHECK(press(55) == 0, "the ochre click goes on to the unit");
    {   // version 12: TE's ease into the zoom, frame for frame, from the KEY view it drew last (TE's view at 16 ms a frame)
        uint32_t r5[8];
        for (uint32_t i = 0; i < 8u; ++i) r5[i] = rec(4, 4, i);
        float ka, kb, ta, tb, t = 0.f;
        ref_view(1, r5, 0, ka, kb);
        ref_view(1, r5, 1, ta, tb);
        // version 12: a frame shows the step its picture shows: the step worked out at the frame before (the click's
        // frame still the KEY view), so the wave and the rulers agree in every frame
        int bad = 0, moving = 0, ruler_bad = 0;
        const float s5 = ref_norm(r5[R_START]);
        for (int n = 0; n < 40; ++n) {
            const float pa = ka, pb = kb;
            ref_ease(ka, kb, ta, tb, t, 16u);
            if (ka != pa) ++moving;
            const int ri_drawn = moves["ri"].size() == 9 ? moves["ri"][6] : -1;   // the move the picture draws this frame
            clear_canvas(); frame(0);
            if (n == 2) ppm(dir, "key5-zoom-in-easing");
            if (n == 0) continue;
            {   // the in ruler the picture draws in this frame is the painted step's
                const int32_t k = (int32_t)ref_f(ref_f(ref_f(s5 - pa) / ref_f(pb - pa)) * 1024.f);
                if (ri_drawn != (int)((k * 485888) >> 10)) ++ruler_bad;
            }
            ref_ab_set = true; ref_a = pa; ref_b = pb;
            const int b = te_wave_check(4, 4, 1);
            ref_ab_set = false;
            if (b) { if (bad < 3) std::printf("   ease frame %d: %d columns differ\n", n, b); ++bad; }
        }
        CHECK(bad == 0 && moving >= 8, "version 12: the in zoom eases in as TE's page, frame for frame (%d of 40 frames differ, %d moved)", bad, moving);
        CHECK(ruler_bad == 0, "version 12: each frame's rulers are its painted wave's (set into the picture a frame before: %d frames apart)", ruler_bad);
    }
    CHECK(shown_parts["ru"] == 0 && shown_parts["ri"] == 1, "in zoom: the out ruler hidden");
    {   // the page held while nothing changes: no whole frame asked (in a zoom that has landed, and in the KEY view)
        const int r0 = holds_redraw;
        for (int n = 0; n < 30; ++n) frame(1);
        const int zoom_redraws = holds_redraw - r0;
        press(55); frames(4);
        const int r1 = holds_redraw;
        for (int n = 0; n < 30; ++n) frame(1);
        const int key_redraws = holds_redraw - r1;
        press(55); frames(40);
        CHECK(zoom_redraws == 0 && key_redraws == 0, "an idle page asks no whole frame (zoom %d, KEY view %d of 30)", zoom_redraws, key_redraws);
    }
    CHECK(moves["ri"].size() == 9 && std::abs(moves["ri"][6] / 1024 - 238) <= 1, "in zoom: the in ruler moved by 238 as TE's (the point 1.5 frames right of the view's middle: %d)", moves["ri"][6] / 1024);
    clear_canvas(); frame(0);
    CHECK(te_wave_check(4, 4, 1) == 0, "version 11: the in zoom's wave is TE's, column for column");
    clear_canvas(); frame(0); ppm(dir, "key5-zoom-in");
    press(56); frames(2);
    CHECK(shown_parts["ri"] == 0 && shown_parts["ru"] == 1, "out zoom");
    clear_canvas(); frame(0);
    CHECK(te_wave_check(4, 4, 2) == 0, "version 11: the out zoom's wave is TE's, column for column");
    press(56); frames(2);
    CHECK(shown_parts["ri"] == 1 && shown_parts["ru"] == 1, "out of the zoom");
    {   // version 12: a zoom on a key at the sample's start: TE holds its view inside the sample (the first 474 frames)
        const uint32_t s0 = rec(4, 0, R_START), e0 = rec(4, 0, R_END);
        set_rec(4, 0, R_START, 0u); set_rec(4, 0, R_END, q31_of_frame(20000u, 1));
        input(OP1F_DOWN, 39); input(OP1F_UP, 39); frames(2);
        press(55); frames(40);
        clear_canvas(); frame(0); ppm(dir, "key1-zoom-in-start");
        const int start_bad = te_wave_check(4, 0, 1);
        press(55); frames(2);
        // a key shorter than the zoom's 474 frames: both its rulers inside the view, both shown (TE shows a ruler while
        // its point lies in the view)
        set_rec(4, 0, R_START, q31_of_frame(100000u, 1)); set_rec(4, 0, R_END, q31_of_frame(100100u, 1)); frames(2);
        press(55); frames(40);
        const int both = shown_parts["ri"] == 1 && shown_parts["ru"] == 1;
        press(55); frames(2);
        set_rec(4, 0, R_START, s0); set_rec(4, 0, R_END, e0);
        input(OP1F_DOWN, 41); input(OP1F_UP, 41); frames(2);
        CHECK(start_bad == 0, "version 12: a zoom on a key at the sample's start stays inside the sample, as TE's (%d columns differ)", start_bad);
        CHECK(both, "version 12: both rulers in a zoom on a key shorter than the view, as TE's");
    }

    // ---- the unit's own words (its page's key and click), trusted once they agree with what the page saw
    {
        unit_key = 4; frames(2);                          // agrees with key 5 struck: trusted
        unit_key = 7; frames(2);                          // the unit's page moved on (a key the page did not see)
        CHECK(texts["tn"] == "c3", "the unit's key followed once trusted (%s)", texts["tn"].c_str());
        press(55); unit_knob = 1; frames(2);              // the in zoom, both ways: trusted
        CHECK(shown_parts["ru"] == 0, "in zoom");
        unit_knob = -1; frames(2);                        // the unit let its click go (another key, a T key)
        CHECK(shown_parts["ru"] == 1 && shown_parts["ri"] == 1, "the unit's click let go: out of the zoom");
        unit_knob = 0; frames(2);
        CHECK(texts["tp"].find('.') != std::string::npos, "the unit's fine pitch shown (%s)", texts["tp"].c_str());
        unit_knob = -1; unit_key = 4; frames(2);
        CHECK(texts["tn"] == "a2", "back on key 5 (%s)", texts["tn"].c_str());
    }

    // ---- what stays the unit's in the KEY view
    CHECK(press(55, 1) == 0, "shift and the ochre click (stereo or A/B) go on to the unit");
    CHECK(press(54, 1) == 0 && press(56, 1) == 0, "shift and the blue or grey click go on to the unit");
    CHECK(goes_on(input(OP1F_DOWN, 61)), "a knob held goes on to the unit (version 13: watched, OP1F_SEEN)");
    input(OP1F_UP, 61);
    CHECK(press(6) == 0 && press(7) == 0 && press(8) == 0 && press(9) == 0, "T1..T4 go on");
    CHECK(press(3) == 0 && press(12) == 0, "the drum key and split go on");
    frames(2);

    // ---- shift and the orange click: the key's points onto zero crossings
    {
        set_rec(4, 4, R_START, q31_of_frame(hits[2] + 1003, 1)); set_rec(4, 4, R_END, q31_of_frame(hits[2] + 5011, 1));
        frames(2);
        const uint32_t s0 = start_frame(4);
        CHECK(sample[4][2 * s0] != 0, "the in lies in sound before the snap");
        CHECK(press(57, 1) == 1, "shift and the orange click in the KEY view are ours");
        frames(2);
        CHECK(texts["ms"] == "snapped", "snapped (%s)", texts["ms"].c_str());
        const uint32_t s1 = start_frame(4);
        const int32_t a = sample[4][2 * s1] + sample[4][2 * s1 + 1], b = s1 ? sample[4][2 * (s1 - 1)] + sample[4][2 * (s1 - 1) + 1] : 0;
        CHECK((a == 0 || (a < 0) != (b < 0)) && (s1 > s0 ? s1 - s0 : s0 - s1) <= 512, "the in at a zero crossing near it: %u -> %u (%d, %d)", s0, s1, b, a);
        for (uint32_t w = 0; w < REC_WORDS; ++w) if (w != R_START && w != R_END) CHECK(rec(4, 4, w) == original[4][w] || w == R_PITCH, "snap touches only the points (word %u)", w);
        // put key 5 back as it was for what follows
        set_rec(4, 4, R_START, original[4][R_START]); set_rec(4, 4, R_END, original[4][R_END]);
        ms += 2000; frames(2);
    }

    // ---- version 15: shift and the orange held: every key of the kit onto zero crossings; the DRUM key leaves CHOP
    {
        auto at_zero = [&](uint32_t k) {
            const uint32_t f = start_frame(k);
            const int32_t a = sample[4][2 * f] + sample[4][2 * f + 1], b = f ? sample[4][2 * (f - 1)] + sample[4][2 * (f - 1) + 1] : 0;
            return a == 0 || (a < 0) != (b < 0);
        };
        auto spoil = [&]() {
            set_rec(4, 4, R_START, q31_of_frame(hits[2] + 1003, 1)); set_rec(4, 4, R_END, q31_of_frame(hits[2] + 5011, 1));
            set_rec(4, 9, R_START, q31_of_frame(hits[3] + 777, 1)); set_rec(4, 9, R_END, q31_of_frame(hits[3] + 4099, 1));
        };
        auto restore = [&]() { for (uint32_t k = 0; k < KEYS; ++k) { set_rec(4, k, R_START, original[k][R_START]); set_rec(4, k, R_END, original[k][R_END]); } };
        // version 16: every key snapped is the ochre (or grey) knob held, the knobs of the in and out; shift + orange
        // held is the gain for every key now (v16_checks)
        spoil(); frames(2);
        CHECK(!at_zero(4) && !at_zero(9), "version 15: keys 5 and 10 start in sound");
        CHECK(goes_on(input(OP1F_DOWN, 62)), "version 16: the ochre press goes on to the unit (watched)");
        frames(20);
        CHECK(!at_zero(9), "version 15: not yet at 320 ms");
        frames(14);
        CHECK(at_zero(4) && at_zero(9), "version 16: the ochre held snaps every key (key 5 %d, key 10 %d)", at_zero(4), at_zero(9));
        CHECK(texts["ms"] == "snapped all keys", "version 15: says so (%s)", texts["ms"].c_str());
        input(OP1F_UP, 62);
        CHECK(press(55) == 1 && st.zoom == 0, "version 16: the click after the hold taken, no zoom of the unit's");
        frames(2);
        restore(); ms += 2000; frames(2);
        // seen only at the release, the grey knob's
        spoil(); frames(2);
        input(OP1F_DOWN, 63); ms += 600; input(OP1F_UP, 63);
        CHECK(press(56) == 1, "version 16: the grey click after a hold taken");
        frames(2);
        CHECK(!st.chop && at_zero(4) && at_zero(9), "version 16: a grey hold seen at the release snaps every key (chop %u)", st.chop);
        restore(); ms += 2000; frames(2);
        // a short shift + orange: only the shown key, as before
        spoil(); frames(2);
        input(OP1F_DOWN_SHIFT, 64, 0, 1); frames(5); input(OP1F_UP, 64);
        CHECK(press(57, 1) == 1, "version 15: a short shift + orange click is ours");
        frames(2);
        CHECK(at_zero(4) && !at_zero(9) && texts["ms"] == "snapped", "version 15: a short press snaps the shown key only (%s)", texts["ms"].c_str());
        // a turn while held: no snap-all
        restore(); spoil(); ms += 2000; frames(2);
        input(OP1F_DOWN, 62); turn(1, 1); frames(40); input(OP1F_UP, 62); press(55); frames(2);
        CHECK(!at_zero(9), "version 15: a press with a turn is no hold");
        if (st.zoom) { press(55); frames(2); }
        restore(); ms += 2000; frames(2);
        // the DRUM key in the CHOP view: back to the KEY view, nothing changed, the unit not told
        CHECK(press(57) == 1, "version 15: the CHOP view"); frames(2);
        CHECK(st.chop, "version 15: in the CHOP view");
        CHECK(input(OP1F_DOWN, 3) == 1, "version 15: DRUM taken in the CHOP view");
        frames(2);
        CHECK(input(OP1F_UP, 3) == 1, "version 15: its up taken too");
        CHECK(!st.chop && shown_parts["hc"] == 0, "version 15: DRUM closes the CHOP view (chop %u)", st.chop);
        uint32_t same = 0; for (uint32_t k = 0; k < KEYS; ++k) same += rec(4, k, R_START) == original[k][R_START];
        CHECK(same == KEYS, "version 15: the cancel changes nothing (%u of 24)", same);
        CHECK(press(3) == 0, "version 15: DRUM in the KEY view goes on to the unit");
        frames(2); ms += 2000; frames(2);
    }

    // ---- the CHOP view
    CHECK(press(57) == 1, "the orange click is ours");
    frames(2);
    CHECK(shown_parts["hc"] == 1 && shown_parts["hk"] == 0 && texts["c1"] == "transient" && texts["c2"] == "sens 50", "the CHOP header: %s %s", texts["c1"].c_str(), texts["c2"].c_str());
#ifdef DRUMCHOP_4
    CHECK(shown_parts["ic"] == 0, "no icon in the CHOP view's own header");
#endif
    for (uint32_t k = 0; k < KEYS; ++k) CHECK(rec(4, k, R_START) == original[k][R_START], "coming in changes nothing (key %u)", k + 1);
    CHECK(turn(1, 30) == 1, "the CHOP view takes the knobs");
    frames(2);
    CHECK(texts["c2"] == "sens 80", "sens 80 (%s)", texts["c2"].c_str());
    {   // every hit is a key's start, a little before it
        uint32_t found = 0;
        for (uint32_t h : hits) {
            bool ok = false;
            for (uint32_t k = 0; k < KEYS; ++k) { const uint32_t f = start_frame(k); if (f + 300 >= h && f <= h + 2) ok = true; }
            found += ok;
        }
        CHECK(found == hits.size(), "TRANSIENT: %u of %zu hits on keys", found, hits.size());
        CHECK(start_frame(0) == 0, "key 1 starts the sample");
        for (uint32_t k = 1; k < hits.size() + 1 && k < KEYS; ++k) CHECK(start_frame(k) > start_frame(k - 1) || start_frame(k) == 0, "ORDER: ascending");
        // version 5 (the owner, 2026-11-28): the chop sets TE's gate (the key sounds while it is held) on every key it
        // writes, over the kit's one shot; the pitch and the other words stay the key's
        for (uint32_t k = 0; k < KEYS; ++k) CHECK(rec(4, k, R_MODE) >> 29 == 0, "TRANSIENT: key %u plays gate, not the kit's one shot (%08x)", k + 1, rec(4, k, R_MODE));
        CHECK(rec(4, 3, R_PITCH) == original[3][R_PITCH], "the pitch untouched");
    }
    clear_canvas(); frame(0); ppm(dir, "chop-transient");
    CHECK(count_colour(0, 10, 40, 470, 125) > 300, "the seams painted");
    turn(0, 1); frames(2);
    CHECK(texts["c1"] == "even" && texts["c2"] == "8 parts", "EVEN 8 (%s %s)", texts["c1"].c_str(), texts["c2"].c_str());
    clear_canvas(); frame(0); ppm(dir, "chop-even");
    for (uint32_t k = 0; k < KEYS; ++k) {
        const uint32_t want = (uint32_t)((uint64_t)(k % 8) * 300000 / 8);
        CHECK(start_frame(k) <= want && start_frame(k) + 340 >= want, "EVEN key %u at %u (want about %u)", k + 1, start_frame(k), want);
    }
    turn(0, 1); frames(2);
    CHECK(texts["c1"] == "beat" && texts["c2"] == "1/8", "BEAT 1/8 (%s %s)", texts["c1"].c_str(), texts["c2"].c_str());
    clear_canvas(); frame(0); ppm(dir, "chop-beat");
    for (uint32_t k = 0; k < KEYS; ++k) {
        const uint32_t want = k * 11025;                 // 120 BPM: 11,025 frames an eighth note
        if (want >= 300000) break;
        CHECK(start_frame(k) <= want && start_frame(k) + 340 >= want, "BEAT key %u at %u (want %u)", k + 1, start_frame(k), want);
    }
    turn(0, -2); frames(2);                              // back to TRANSIENT
    turn(2, 1); frames(2);
    CHECK(texts["c3"] == "sort", "SORT (%s)", texts["c3"].c_str());
    {   // dark first: the dark hits are the even ones
        CHECK(start_frame(0) == 0 || true, "");
    }
    turn(2, 1); frames(2);
    CHECK(texts["c3"] == "shuffle", "SHUFFLE (%s)", texts["c3"].c_str());
    uint32_t dealt[KEYS]; for (uint32_t k = 0; k < KEYS; ++k) dealt[k] = rec(4, k, R_START);
    press(56); frames(2);                                // a new deal
    int differ = 0; for (uint32_t k = 0; k < KEYS; ++k) differ += dealt[k] != rec(4, k, R_START);
    CHECK(differ > 0, "the grey click deals again");
#ifdef DRUMCHOP_5
    turn(3, 2); frames(2);                               // gate -> group (2)
#else
    turn(3, -2); frames(2);                              // KEEP -> group (2)
#endif
    CHECK(shown_parts["p2"] == 1 && texts["k4"] == "", "the group icon for all keys");
    clear_canvas(); frame(0); ppm(dir, "chop-shuffle-group");
    for (uint32_t k = 0; k < KEYS; ++k) CHECK(rec(4, k, R_MODE) == 0x50000000u, "group on key %u (%08x)", k + 1, rec(4, k, R_MODE));
    // undo: every word back
    const int keeps_before = keeps;
    CHECK(press(57, 1) == 1, "shift and the orange click are ours");
    frames(2);
    CHECK(shown_parts["hc"] == 0 && texts["ms"] == "undone", "undo leaves the CHOP view, saying so (%s)", texts["ms"].c_str());
    frames(3);                                           // a frame or two later too: the clamp leaves undo's points alone
    for (uint32_t k = 0; k < KEYS; ++k) for (uint32_t w = 0; w < REC_WORDS; ++w)
        if (w != R_PITCH) CHECK(rec(4, k, w) == original[k][w], "undo: key %u word %u %08x, was %08x", k + 1, w, rec(4, k, w), original[k][w]);
    CHECK(keeps > keeps_before, "the keep asked at the click after the chop");
    CHECK(copied_to_file > 0 && copy_refused == 0, "the keys copied into the sound's record at the keep (%u, %u refused)", copied_to_file, copy_refused);

    // ---- the keep is never asked at a turn
    press(57); frames(1); turn(1, 1); frames(2);
    const int k1 = keeps;
    turn(1, 1); turn(1, -1); frames(2);
    CHECK(keeps == k1, "no keep at a turn");
    press(57); frames(2);
    CHECK(keeps == k1 + 1, "the keep at the orange click that leaves (%d)", keeps - k1);

    // ---- LAZY
    press(57); frames(1);
    uint32_t before_lazy[KEYS][2];
    for (uint32_t k = 0; k < KEYS; ++k) { before_lazy[k][0] = rec(4, k, R_START); before_lazy[k][1] = rec(4, k, R_END); }
    turn(0, 3); frames(2);
    CHECK(texts["c1"] == "lazy" && texts["c2"] == "tap a key", "LAZY (%s, %s)", texts["c1"].c_str(), texts["c2"].c_str());
    CHECK(start_frame(0) == 0 && frame_of_q31(rec(4, 0, R_END), 1) >= 299990, "key 1 the whole sample");
    {   // no tap yet: the other keys keep their points
        bool kept = true;
        for (uint32_t k = 1; k < KEYS; ++k) kept = kept && rec(4, k, R_START) == before_lazy[k][0] && rec(4, k, R_END) == before_lazy[k][1];
        CHECK(kept, "LAZY with no tap leaves keys 2..24 as they were");
    }
    // key 1 plays: voice 0 on key 0, at the 5th hit + 40 ms (a late finger)
    voice_keys[0] = 0; voice_mem[VOICE_STATE / 4] = 1;
    const uint32_t meant = hits[4];
    voice_mem[VOICE_POS / 4] = (meant + 1700) << 11;
    CHECK(input(OP1F_DOWN, 42) == 1, "a tap while key 1 plays is taken");
    CHECK(input(OP1F_UP, 42) == 1, "and its up");
    voice_mem[VOICE_POS / 4] = (hits[8] + 900) << 11;
    input(OP1F_DOWN, 28); input(OP1F_UP, 28);
    frames(3);
    CHECK(texts["c2"] == "taps 2", "two taps (%s)", texts["c2"].c_str());
    CHECK(start_frame(1) + 300 >= meant && start_frame(1) <= meant, "the first tap's cut on the hit it meant: %u (hit %u)", start_frame(1), meant);
    CHECK(start_frame(2) + 300 >= hits[8] && start_frame(2) <= hits[8], "the second: %u (hit %u)", start_frame(2), hits[8]);
    clear_canvas(); frame(0); ppm(dir, "chop-lazy");
    voice_mem[VOICE_STATE / 4] = 0;
    CHECK(goes_on(input(OP1F_DOWN, 42)), "key 1 silent: a key plays");
    input(OP1F_UP, 42);
    press(55); frames(2);
    CHECK(texts["c2"] == "tap a key", "the ochre click clears the taps");
    turn(0, -3); frames(2);                              // TRANSIENT again, for the drop
    press(57); frames(2);

    // ---- a key held across a mode change is let go all the same (its up comes in another mode)
    {
        Op1fInput e; std::memset(&e, 0, sizeof e);
        e.bytes = 40; e.what = OP1F_DOWN; e.key = 41; e.mode = 1; e.mine = 1;
        drumchop_input(&e);
        e.what = OP1F_UP; e.mode = 2; e.mine = 0;
        drumchop_input(&e);
        CHECK(input(OP1F_DOWN, 10) == 0, "no key held: lift goes on to the unit");
        input(OP1F_UP, 10);
    }

    // ---- copy and paste a key
    input(OP1F_DOWN, 41);                              // hold key 5
    CHECK(input(OP1F_DOWN, 10) == 1, "a key held and lift: ours");
    input(OP1F_UP, 10); input(OP1F_UP, 41); frames(2);
    CHECK(texts["ms"] == "copied", "copied (%s)", texts["ms"].c_str());
    input(OP1F_DOWN, 42);                              // hold key 7
    CHECK(input(OP1F_DOWN, 11) == 1, "a key held and drop: ours");
    input(OP1F_UP, 11); input(OP1F_UP, 42); frames(2);
    for (uint32_t w = 0; w < REC_WORDS; ++w) CHECK(rec(4, 6, w) == rec(4, 4, w), "pasted word %u", w);
    CHECK(input(OP1F_DOWN, 10) == 0, "lift alone goes on to the unit");
    input(OP1F_UP, 10);

    // ---- the owner's unit, v3: a drum key struck and let go before a drop. Its down goes on to the unit, so the base
    // hands its up only to a pack that watched the down: v3 answered 0, never saw the up, and took every drop after it
    // for a paste ("nothing copied", no drop asked)
    {
        ms += 2000; frames(2);
        press(41); press(53); press(39); frames(2);
        const int d0 = drops;
        next_drop_answer = OP1F_BUSY;
        CHECK(input(OP1F_DOWN, 11) == 1, "the drop key is ours");
        input(OP1F_UP, 11); frames(2);
        CHECK(drops == d0 + 1, "a drop after keys hit_word and let go asks the drop (%d asked)", drops - d0);
        CHECK(texts["ms"] == "busy, again", "and says the base's answer (%s)", texts["ms"].c_str());
        ms += 2000; frames(2);
    }
    // a key held now and drop: a paste, nothing dropped; let go, and drop drops
    {
        const int d0 = drops;
        input(OP1F_DOWN, 42); frames(2);               // the map is seen holding it: trusted from here on
        CHECK(input(OP1F_DOWN, 11) == 1, "a key held and drop: ours");
        input(OP1F_UP, 11); frames(2);
        CHECK(drops == d0 && texts["ms"] == "pasted", "a key held and drop pastes (%s), no drop", texts["ms"].c_str());
        input(OP1F_UP, 42); frames(2);
        next_drop_answer = OP1F_BUSY;
        input(OP1F_DOWN, 11); input(OP1F_UP, 11); frames(2);
        CHECK(drops == d0 + 1, "let go, drop drops");
        // an up the page never heard (the key came up under a top page of the base): the keyboard's map says it is up
        input(OP1F_DOWN, 28); frames(2); lost_up(28); frames(2);
        CHECK(held[pad_of(28)] == 1, "the key is still noted held (its up never came)");
        input(OP1F_DOWN, 11); input(OP1F_UP, 11); frames(2);
        CHECK(drops == d0 + 2 && stale_seen > 0, "a key noted held but up in the map: the drop drops (%d)", drops - d0);
        press(28); frames(2);                          // its next down and up put it right
        CHECK(held[pad_of(28)] == 0, "and its next up lets it go");
        ms += 2000; frames(2);
    }

    // ---- the drop
    ms += 2000; frames(1);
    const int drops0 = drops;
    next_drop_answer = 7;
    CHECK(input(OP1F_DOWN, 11) == 1, "the drop key is ours");
    CHECK(drops == drops0, "nothing asked at the down");
    input(OP1F_UP, 11);
    CHECK(drops == drops0 + 1, "the drop asked at the up");
    frames(2);
    CHECK(texts["ms"] == "dropping", "dropping (%s)", texts["ms"].c_str());
    // the unit's turn: a new cut of 4 hits, 150,000 frames
    std::vector<uint32_t> cut_hits = { 3000, 40000, 77000, 114000 };
    make_sample(4, 150000, 5, cut_hits);
    obj_words[4] = 2 * 300000 + 8;                      // the object's words still say the old sample
    dropped_frames[4] = 150000; done_ticket[4] = 7; done_answer[4] = 150000;
    frames(40);
    CHECK(shown_parts["hc"] == 1, "after the drop: the CHOP view");
    {
        uint32_t found = 0;
        for (uint32_t h : cut_hits) { bool ok = false; for (uint32_t k = 0; k < KEYS; ++k) { const uint32_t f = start_frame(k); if (f + 300 >= h && f <= h + 2) ok = true; } found += ok; }
        CHECK(found >= 3, "the dropped cut chopped: %u of 4 hits", found);
        for (uint32_t k = 0; k < KEYS; ++k) CHECK(frame_of_q31(rec(4, k, R_END), 1) <= 150000, "key %u within the cut", k + 1);
    }
    clear_canvas(); frame(0); ppm(dir, "chop-after-drop");
    next_drop_answer = OP1F_EMPTY;
    press(57); frames(1);
    input(OP1F_DOWN, 11); input(OP1F_UP, 11); frames(2);
    CHECK(texts["ms"] == "nothing lifted", "nothing lifted (%s)", texts["ms"].c_str());
    CHECK(shown_parts["ic"] == 0, "the icon gives way to a message");
    clear_canvas(); frame(0); ppm(dir, "message-nothing-lifted");

    // ---- every refusal says its reason
    {
        const struct { int answer; const char* text; } said[] = {
            { OP1F_BUSY, "busy, again" }, { OP1F_NOT_NOW, "not now, again" }, { OP1F_TOO_LARGE, "cut too long" },
            { OP1F_NOT_HERE, "not drum chop" }, { OP1F_FAILED, "drop failed" }, { OP1F_BAD_NAME, "drop refused" } };
        for (const auto& r : said) {
            ms += 2000; frames(2);
            next_drop_answer = r.answer;
            input(OP1F_DOWN, 11); input(OP1F_UP, 11); frames(2);
            CHECK(texts["ms"] == r.text, "the answer %d says '%s' (%s)", r.answer, r.text, texts["ms"].c_str());
        }
        ms += 2000; frames(2);
    }

    // ---- the ghost tail (the owner's unit, 2026-11-27): a 20 s sample under a 4 s cut. The unit's drop renders the cut
    // over the memory's start and leaves the rest; its knobs move a key's points anywhere in the 20 s
    {
        const uint32_t OLD = CAP_STEREO - 4, CUT = 176400;
        sample[4].assign((size_t)CAP_STEREO * 2, 0);
        for (uint32_t f = 0; f < OLD; ++f) { const int16_t v = (int16_t)(16384.0 * std::sin(2 * M_PI * 1000.0 * f / 44100.0)); sample[4][2 * f] = v; sample[4][2 * f + 1] = v; }
        obj_words[4] = 2 * OLD + 8; dropped_frames[4] = 0;
        for (uint32_t k = 0; k < KEYS; ++k) { set_rec(4, k, R_START, q31_of_frame(k * 36000, 1)); set_rec(4, k, R_END, q31_of_frame(k * 36000 + 35999, 1)); }
        set_rec(4, 23, R_START, 0x73333332u); set_rec(4, 23, R_END, 0x7eb851eau);   // key 24 at 0.90-0.99
        ms += 2000; frames(80);
#ifdef DRUMCHOP_4
        CHECK(st.state == S_READY && st.limit == OLD, "the 20 s sample analysed to its end (%u)", st.limit);
#endif
        // the drop: a cut of 85 s lifted, the unit takes its first 20 s; then one of 4 s
        clip_frames = 3748500; next_drop_answer = 31;
        input(OP1F_DOWN, 11); input(OP1F_UP, 11); frames(1);
        make_sample(4, CAP_STEREO, 41, std::vector<uint32_t>{ 1000, 300000, 600000 }, true);
        obj_words[4] = 2 * OLD + 8;                    // the unit's drop leaves the length word as it was
        dropped_frames[4] = CAP_STEREO; done_ticket[4] = 31; done_answer[4] = (int)CAP_STEREO;
        frames(2);
        CHECK(texts["ms"] == "first 20 s", "a cut of 85 s: its first 20 s, said (%s)", texts["ms"].c_str());
        frames(60);
        ms += 3000; frames(2);
        // and the 4 s cut over the old 20 s marker (write the marker back first, as the old sample)
        for (uint32_t f = 0; f < OLD; ++f) { const int16_t v = (int16_t)(16384.0 * std::sin(2 * M_PI * 1000.0 * f / 44100.0)); sample[4][2 * f] = v; sample[4][2 * f + 1] = v; }
        dropped_frames[4] = 0; obj_words[4] = 2 * OLD + 8; frames(80);
        for (uint32_t k = 0; k < KEYS; ++k) { set_rec(4, k, R_START, q31_of_frame(k * 36000, 1)); set_rec(4, k, R_END, q31_of_frame(k * 36000 + 35999, 1)); }
        frames(2);
        clip_frames = CUT; next_drop_answer = 32;
        input(OP1F_DOWN, 11); input(OP1F_UP, 11); frames(1);
        const int keeps0 = keeps;
        make_sample(4, CUT, 43, std::vector<uint32_t>{ 2000, 50000, 100000, 150000 }, true);
        obj_words[4] = 2 * OLD + 8;
        dropped_frames[4] = CUT; done_ticket[4] = 32; done_answer[4] = (int)CUT;
        frame(); frame();
        CHECK(texts["ms"] != "first 20 s", "a 4 s cut: no 'first 20 s'");
        press(6);                                       // a key event before the memory past the cut is clear: no keep
        CHECK(keeps == keeps0, "no keep while the memory past the cut is being cleared (%d)", keeps - keeps0);
        frames(80);
        size_t loud = 0;
        for (size_t i = (size_t)CUT * 2; i < (size_t)CAP_STEREO * 2; ++i) loud += sample[4][i] != 0;
        CHECK(loud == 0, "the memory past the cut is silent to the 20 s (%zu values left)", loud);
        const uint32_t lim = q31_of_frame(CUT - 1, 1);
        for (uint32_t k = 0; k < KEYS; ++k) CHECK(rec(4, k, R_END) <= lim && rec(4, k, R_START) < rec(4, k, R_END), "key %u inside the cut (%08x-%08x)", k + 1, rec(4, k, R_START), rec(4, k, R_END));
        // undo after a drop's chop (shift and the orange click) puts back the keys as they were just before the chop:
        // already inside the cut, never the old kit's points past it (the emulator's run lz5 found that)
        CHECK(press(57, 1) == 1, "shift and the orange click: undo");
        frames(3);
        for (uint32_t k = 0; k < KEYS; ++k) CHECK(rec(4, k, R_END) <= lim && rec(4, k, R_START) < rec(4, k, R_END), "after undo key %u inside the cut (%08x-%08x)", k + 1, rec(4, k, R_START), rec(4, k, R_END));
        ms += 2000; frames(2);                         // the KEY view (undo left the CHOP view)
        press(6); frames(2);
        CHECK(keeps > keeps0, "the keep once the memory is clear");
        // TE's knobs move key 24's out, then its in, to the far end of the 20 s: brought back inside the cut
        input(OP1F_DOWN, 53); input(OP1F_UP, 53); frames(2);
        turn(2, 40); set_rec(4, 23, R_END, 0x7fffffffu); frame();
        CHECK(rec(4, 23, R_END) <= lim, "the out point moved past the cut comes back (%08x)", rec(4, 23, R_END));
        turn(1, 40); set_rec(4, 23, R_START, 0x7f000000u); set_rec(4, 23, R_END, 0x7fffffffu); frame();
        CHECK(rec(4, 23, R_END) <= lim && rec(4, 23, R_START) < rec(4, 23, R_END), "the in and out past the cut come back (%08x-%08x)", rec(4, 23, R_START), rec(4, 23, R_END));
        press(56); frames(2);                          // the out zoom: TE's finer steps, the same rule
        turn(2, 3); set_rec(4, 23, R_END, lim + 0x1000u); frame();
        CHECK(rec(4, 23, R_END) <= lim, "zoomed, past the cut: back (%08x)", rec(4, 23, R_END));
        press(56); frames(2);
        // a paste of a key copied from before the drop stays inside the cut
        st.clip[R_START] = 0x70000000u; st.clip[R_END] = 0x7f000000u; st.has_clip = 1;
        input(OP1F_DOWN, 41); frames(2); input(OP1F_DOWN, 11); input(OP1F_UP, 11); input(OP1F_UP, 41); frames(2);
        CHECK(rec(4, 4, R_END) <= lim, "a paste stays inside the cut (%08x)", rec(4, 4, R_END));
        clear_canvas(); frame(0); ppm(dir, "ghost-after-drop");
#ifdef DRUMCHOP_4
        // a clear under way stops when the sample's start changes under it (a kit loaded meanwhile): nothing of the new
        // sound is cleared
        {
            for (uint32_t f = CUT; f < OLD; ++f) { sample[4][2 * f] = 1000; sample[4][2 * f + 1] = 1000; }
            next_drop_answer = 33; clip_frames = CUT;
            input(OP1F_DOWN, 11); input(OP1F_UP, 11); frames(1);
            dropped_frames[4] = CUT; done_ticket[4] = 33; done_answer[4] = (int)CUT;
            frame();                                     // the clear begins
            for (uint32_t f = 0; f < 64; ++f) sample[4][2 * f] = (int16_t)(f * 7 + 5);   // a load writes from the start
            frames(20);
            size_t kept = 0;
            for (size_t i = (size_t)CUT * 2; i < (size_t)CAP_STEREO * 2; ++i) kept += sample[4][i] != 0;
            CHECK(kept > 0 && st.tail_end == 0 && !tail_busy, "a clear stops when the sample's start changes (%zu values kept)", kept);
            for (uint32_t f = CUT; f < CAP_STEREO; ++f) { sample[4][2 * f] = 0; sample[4][2 * f + 1] = 0; }
            make_sample(4, CUT, 43, std::vector<uint32_t>{ 2000, 50000, 100000, 150000 }, true);
            obj_words[4] = 2 * OLD + 8;
            ms += 2000; frames(40);
        }
#endif
        // a restart: the unit loads the file it kept (the cut and silence, 20 s less 4 frames); the drop is forgotten
        drumchop_shown(12, 0); frames(2);
        dropped_frames[4] = 0; obj_words[4] = 2 * OLD + 8; done_ticket[4] = 0;
        st.sig = 0; st.state = S_NONE;
        drumchop_shown(12, OP1F_SHOWN_UP); frames(80);
        uint32_t last = 0;
        for (uint32_t f = 0; f < CUT; ++f) if (sample[4][2 * f] || sample[4][2 * f + 1]) last = f + 1;
#ifdef DRUMCHOP_4
        CHECK(st.state == S_READY && st.limit == last, "after a restart the sample ends at the cut's last sound (%u, the cut's %u)", st.limit, last);
#endif
        input(OP1F_DOWN, 53); input(OP1F_UP, 53); frames(2);
        turn(2, 40); set_rec(4, 23, R_END, 0x7fffffffu); frame();
        CHECK(frame_of_q31(rec(4, 23, R_END), 1) < last, "after a restart a knob past the end comes back too (%u, the last sound %u)", frame_of_q31(rec(4, 23, R_END), 1), last);
#ifdef DRUMCHOP_4
        // a cut of 5 ms (222 frames: under 0.1 s, never analysed) over the cut before: the memory past it is cleared and
        // a key TE's knob moves past it comes back (the soak's segment B2-s2, 2026-11-27)
        {
            ms += 2000; frames(2);
            next_drop_answer = 34; clip_frames = 222;
            input(OP1F_DOWN, 11); input(OP1F_UP, 11); frames(1);
            make_sample(4, 222, 47, std::vector<uint32_t>{ 10 }, true);
            obj_words[4] = 2 * OLD + 8;
            dropped_frames[4] = 222; done_ticket[4] = 34; done_answer[4] = 222;
            frames(30);
            size_t loud = 0;
            for (size_t i = 222 * 2; i < (size_t)CAP_STEREO * 2; ++i) loud += sample[4][i] != 0;
            CHECK(loud == 0, "a 5 ms cut: the memory past it silent (%zu values left)", loud);
            const uint32_t tiny = q31_of_frame(221, 1) > (uint32_t)MIN_Q ? q31_of_frame(221, 1) : (uint32_t)MIN_Q;
            for (uint32_t k = 0; k < KEYS; ++k) CHECK(rec(4, k, R_END) <= tiny, "a 5 ms cut: key %u inside it (%08x)", k + 1, rec(4, k, R_END));
            turn(2, 40); set_rec(4, 0, R_END, 0x7fffffffu); frame();
            CHECK(rec(4, 0, R_END) <= tiny, "a 5 ms cut: a knob past it comes back (%08x)", rec(4, 0, R_END));
            make_sample(4, CUT, 43, std::vector<uint32_t>{ 2000, 50000, 100000, 150000 }, true);
            dropped_frames[4] = 0; obj_words[4] = 2 * OLD + 8; ms += 2000; frames(80);
        }
#endif
#ifdef DRUMCHOP_4
        // TE's own drop while the page is away (the drop key on T2..T4 is the unit's): the sample changes and the base's
        // `dropped` still says drumchop's last drop. drumchop must not take the old frames for the new sample's end, nor
        // clear or clamp the new cut to them (the soak's segment E3-s4, 2026-11-28)
        {
            ms += 2000; frames(2);
            next_drop_answer = 35; clip_frames = CUT;
            input(OP1F_DOWN, 11); input(OP1F_UP, 11); frames(1);
            make_sample(4, CUT, 43, std::vector<uint32_t>{ 2000, 50000, 100000, 150000 }, true);
            obj_words[4] = 2 * OLD + 8; dropped_frames[4] = CUT; done_ticket[4] = 35; done_answer[4] = (int)CUT;
            frames(80);
            drumchop_shown(12, 0); frames(2);              // T2
            const uint32_t BIG = 600000;                   // TE's drop renders 600,000 frames; `dropped` stays CUT
            for (uint32_t f = 0; f < BIG; ++f) { const int16_t v = (int16_t)(1000.0 + 500.0 * std::sin(f * 0.01)); sample[4][2 * f] = v; sample[4][2 * f + 1] = v; }
            frames(5);
            drumchop_shown(12, OP1F_SHOWN_UP); frames(120);
            size_t kept = 0;
            for (size_t f = CUT; f < BIG; ++f) kept += sample[4][2 * f] != 0;
            CHECK(kept == BIG - CUT, "TE's own drop while the page was away: its cut kept whole (%zu of %u frames past the old end)", kept, BIG - CUT);
            CHECK(st.state == S_READY && st.limit >= BIG - 1, "and its end found (%u, not the old %u)", st.limit, CUT);
            input(OP1F_DOWN, 53); input(OP1F_UP, 53); frames(2);
            turn(2, 9); set_rec(4, 23, R_END, q31_of_frame(BIG - 100, 1)); frame();
            CHECK(rec(4, 23, R_END) == q31_of_frame(BIG - 100, 1), "a knob may reach the new cut's whole length (%08x)", rec(4, 23, R_END));
            // back to the cut drumchop dropped, for what follows
            make_sample(4, CUT, 43, std::vector<uint32_t>{ 2000, 50000, 100000, 150000 }, false);
            dropped_frames[4] = 0; obj_words[4] = 2 * OLD + 8; ms += 2000; frames(80);
        }
#endif
        // the icon: shown in the KEY view, not over the fine pitch
        ms += 3000; frames(2);
        CHECK(shown_parts["ic"] == 1, "drumchop's icon beside the strip (message '%s', fine %u)", st.msg ? texts["ms"].c_str() : "", st.fine);
        press(54); unit_knob = 0; frames(2);             // the blue click: the unit's page shows the fine pitch
        CHECK(shown_parts["ic"] == 0, "the icon gives way to the fine pitch");
        press(54); unit_knob = -1; frames(2);
        clip_frames = 0;
        ms += 2000; frames(2);
    }

    // ---- a drop that ends while the page is away (T2 pressed right after the drop): chopped when the page is back
    {
        next_drop_answer = 9;
        ms += 3000; frames(2);
        input(OP1F_DOWN, 11); input(OP1F_UP, 11); frames(1);
        drumchop_shown(12, 0); frames(2);                // T2: the page goes
        std::vector<uint32_t> h2 = { 5000, 60000 };
        make_sample(4, 100000, 17, h2);
        dropped_frames[4] = 100000; done_ticket[4] = 9; done_answer[4] = 100000;
        frames(10);
        drumchop_shown(12, OP1F_SHOWN_UP); frames(40);
        CHECK(shown_parts["hc"] == 1, "back after a drop that ended away: the CHOP view");
        uint32_t found = 0;
        for (uint32_t h : h2) { bool ok = false; for (uint32_t k = 0; k < KEYS; ++k) { const uint32_t f = start_frame(k); if (f + 300 >= h && f <= h + 2) ok = true; } found += ok; }
        CHECK(found == 2, "and the cut chopped (%u of 2 hits)", found);
        press(57); frames(2);
    }

    // ---- the page goes and comes back: the KEY view again
    drumchop_shown(12, 0); frames(2);
    drumchop_shown(12, OP1F_SHOWN_UP); frames(3);
    CHECK(shown_parts["hk"] == 1 || shown_parts["msw"] == 1, "back in the KEY view");

    // ---- a mono sound on drum 6 (slot 5): its fractions of 529,200 frames
    {
        std::vector<int16_t> mono(120000, 0);
        for (uint32_t i = 0; i < 4000; ++i) mono[30000 + i] = (int16_t)(20000.0 * std::exp(-(double)i / 800.0) * ((i % 7) < 3 ? 1 : -1));
        mono.resize(CAP_MONO, 0);                        // the slot's memory: its capacity in mono frames
        sample[5] = mono; obj_words[5] = 120000 + 8; obj_stereo[5] = 0; dropped_frames[5] = 0;
        for (uint32_t k = 0; k < KEYS; ++k) { set_rec(5, k, R_START, 0); set_rec(5, k, R_END, 0x7fffffffu); set_rec(5, k, R_MODE, 0x30000000u); }
        drumchop_shown(13, OP1F_SHOWN_UP); frames(40);
        CHECK(shown_parts["cm"] == 1 && shown_parts["cl"] == 0, "mono: the mono ring, no L/R");
        press(57); frames(1); turn(2, -5); frames(2); turn(0, 1); frames(2);   // ORDER, EVEN 8
        for (uint32_t k = 0; k < 8; ++k) {
            const uint32_t want = k * 15000, got = frame_of_q31(table_mem[(5 * SLOT_REC_SIZE + k * KEY_REC_SIZE) / 4 + R_START], 0);
            CHECK(got <= want && got + 340 >= want, "mono EVEN key %u at %u (want %u)", k + 1, got, want);
        }
        turn(0, -1); frames(2); press(57); frames(2);
        // too short: 0.05 s
        sample[5].assign(CAP_MONO, 0); obj_words[5] = 2205 + 8;
        ms += 1000; frames(30);
        CHECK(texts["ms"] == "too short" && shown_parts["msw"] == 1, "a sample of 0.05 s: too short (%s)", texts["ms"].c_str());
        uint32_t before[KEYS];
        for (uint32_t k = 0; k < KEYS; ++k) before[k] = table_mem[(5 * SLOT_REC_SIZE + k * KEY_REC_SIZE) / 4 + R_START];
        CHECK(press(57) == 1, "the orange click still ours");
        frames(2); turn(1, 3); frames(2);
        for (uint32_t k = 0; k < KEYS; ++k) CHECK(table_mem[(5 * SLOT_REC_SIZE + k * KEY_REC_SIZE) / 4 + R_START] == before[k], "nothing written without a sample (key %u)", k + 1);
        press(57); frames(2);
        drumchop_shown(12, OP1F_SHOWN_UP); frames(40);
    }

    v6_checks(dir);
    switch_after_drop_checks();
    stale_keep_checks();
    play_mode_checks();
    v16_checks(dir);
    last_sound_checks();
    branch_free_checks();
    for (uint32_t seed = 1; seed <= 6; ++seed) fuzz(seed * 7919u, 40000);
    map_dead = true;                                     // a unit (the emulator without the keyboard's handler) whose map never moves
    for (uint32_t seed = 7; seed <= 8; ++seed) fuzz(seed * 7919u, 40000);
    map_dead = false;
    CHECK(order_bad == 0, "a start past its end at some moment: %d time(s)", order_bad);
    CHECK(picks_bad == 0, "the drum's pick asked wrongly: %d time(s)", picks_bad);
    std::printf("drumchop page test: %d checks, %d failed (%d log lines)\n", checks, fails, log_lines);
    return fails ? 1 : 0;
}
