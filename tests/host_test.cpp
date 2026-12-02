// drumchop's plain code on a computer (dc_core.h), under the address and undefined-behaviour sanitizers:
//   OPEN_FIELD=<checkout> sh tests/run_tests.sh
// Checks: the arithmetic helpers against 64-bit sums, the key records' fractions for every frame both ways, the chop
// of synthetic loops with known hits (TRANSIENT finds each hit, within a hop, sensitivity orders them), EVEN and
// BEAT's cuts, the tempo's float, the maps (every key a slice, SHUFFLE a permutation, SORT dark to bright), and the
// peaks' columns.
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cmath>
#include <vector>
#include <cstring>
#include "../drumchop/dc_core.h"

using namespace dc;
static int failures = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (!(c)) { ++failures; if (failures < 40) { std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } } while (0)

static void test_arith() {
    uint32_t x = 12345;
    for (int i = 0; i < 200000; ++i) {
        x = x * 1664525u + 1013904223u;
        uint32_t y = x * 2654435761u + (uint32_t)i;
        CHECK(mulhi(x, y) == (uint32_t)(((uint64_t)x * y) >> 32), "mulhi %u %u", x, y);
        uint32_t d = (y >> (i & 31)) | 1u;
        CHECK(udiv(x, d) == x / d, "udiv %u %u", x, d);
        CHECK(umod(x, d) == x % d, "umod %u %u", x, d);
    }
    CHECK(udiv(5, 0) == 0, "udiv by 0");
}

static void test_q31() {
    for (uint32_t st = 0; st < 2; ++st) {
        const uint32_t cap = st ? 882000u : 529200u;
        int worst = 0;
        for (uint32_t f = 0; f <= cap; ++f) {
            const uint64_t exact = ((uint64_t)f << 31) / cap;
            const uint32_t q = q31_of_frame(f, st);
            const int64_t err = (int64_t)q - (int64_t)(exact > 0x7fffffffu ? 0x7fffffffu : exact);
            if (err > worst) worst = (int)err;
            if (-err > worst) worst = (int)-err;
            // and back: the frame of the fraction is the frame (the render's own scale)
            const uint32_t back = frame_of_q31(q, st);
            if (f < cap) CHECK(back == f, "frame %u -> q %u -> %u (stereo %u)", f, q, back, st);
        }
        CHECK(worst <= 2, "q31 of a frame off by %d (stereo %u)", worst, st);
    }
    // the constants
    CHECK(q31_of_frame(882000, 1) >= 0x7ffffffeu, "882000 stereo is the whole");
    CHECK(q31_of_frame(529200, 0) >= 0x7ffffffeu, "529200 mono is the whole");
}

static float bits_float(uint32_t b) { float f; std::memcpy(&f, &b, 4); return f; }
static uint32_t float_bits(float f) { uint32_t b; std::memcpy(&b, &f, 4); return b; }

static void test_tempo() {
    const float bpms[] = { 20.f, 60.f, 82.f, 97.5f, 120.f, 173.70183f, 220.f, 399.f };
    for (float b : bpms) {
        const uint32_t v = bpm16_of_bits(float_bits(b));
        CHECK(std::fabs(v / 16.0 - b) < 1.0 / 16, "bpm %f -> %u/16", b, v);
        const uint32_t b8 = beat8_of_bpm16(v);
        CHECK(std::fabs(b8 / 8.0 - 2646000.0 / b) < 2646000.0 / b * 0.01, "beat at %f: %u/8", b, b8);
    }
    CHECK(bpm16_of_bits(float_bits(-120.f)) == 0, "negative tempo");
    CHECK(bpm16_of_bits(float_bits(5.f)) == 0, "5 BPM is no tempo");
    CHECK(beat8_of_bpm16(0) == beat8_of_bpm16(120 * 16), "no tempo: 120");
    (void)bits_float;
}

// A synthetic loop: decaying noise bursts (hits) at known frames, some bright (hats), some dark (kicks).
struct Loop { std::vector<int16_t> data; std::vector<uint32_t> hits; uint32_t frames; };
static Loop make_loop(uint32_t frames, uint32_t stereo, const std::vector<uint32_t>& hits, uint32_t seed, double floor_noise) {
    Loop l; l.frames = frames; l.hits = hits;
    l.data.assign((size_t)frames * (stereo ? 2 : 1), 0);
    uint32_t x = seed | 1u;
    std::vector<double> mix(frames, 0.0);
    for (size_t h = 0; h < hits.size(); ++h) {
        const bool bright = h % 3 == 1;
        double lp = 0;
        for (uint32_t i = 0; i < 9000 && hits[h] + i < frames; ++i) {
            x ^= x << 13; x ^= x >> 17; x ^= x << 5;
            const double n = ((int32_t)x) / 2147483648.0;
            lp += (n - lp) * 0.05;                         // a dark one: low-passed
            const double env = std::exp(-(double)i / (bright ? 900.0 : 3000.0));
            mix[hits[h] + i] += (bright ? n * 0.5 : lp * 6.0) * env;
        }
    }
    for (uint32_t f = 0; f < frames; ++f) {
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        double v = mix[f] + floor_noise * ((int32_t)x) / 2147483648.0;
        if (v > 0.99) v = 0.99;
        if (v < -0.99) v = -0.99;
        const int16_t s = (int16_t)std::lround(v * 32767);
        if (stereo) { l.data[2 * f] = s; l.data[2 * f + 1] = (int16_t)(s / 2); }
        else l.data[f] = s;
    }
    return l;
}

static Analysis* analyse(const Loop& l, uint32_t stereo) {
    Analysis* a = new Analysis();
    a->frames = l.frames; a->stereo = stereo;
    a->peaks = (l.frames + PEAK - 1) / PEAK; a->hops = (l.frames + HOP - 1) / HOP;
    int32_t prev = 0;
    // in steps as the unit does: a budget at a time
    for (uint32_t f = 0; f < l.frames; f += 32768) {
        uint32_t to = f + 32768; if (to > l.frames) to = l.frames;
        analyse_step(*a, l.data.data(), f, to, prev);
    }
    find_onsets(*a);
    return a;
}

static void test_transient() {
    for (uint32_t stereo = 0; stereo < 2; ++stereo) {
        std::vector<uint32_t> hits;
        for (uint32_t i = 0; i < 16; ++i) hits.push_back(10000 + i * 20000 + (i * 37 % 7) * 100);
        Loop l = make_loop(340000, stereo, hits, 77 + stereo, 0.002);
        Analysis* a = analyse(l, stereo);
        Cuts c;
        chop_transient(*a, 90, 2646, c);
        for (uint32_t i = 1; i < c.n; ++i) c.at[i] = refine_onset(l.data.data(), stereo, l.frames, c.at[i]);
        // every hit is a cut, within a hop before it or two after
        uint32_t found = 0;
        for (uint32_t h : hits) {
            bool ok = false;
            for (uint32_t i = 0; i < c.n; ++i) if (c.at[i] + 300 >= h && c.at[i] <= h + 4) ok = true;
            found += ok;
        }
        if (found != hits.size()) { for (uint32_t h : hits) std::printf(" hit %u", h); std::printf("\n"); for (uint32_t i = 0; i < c.n; ++i) std::printf(" cut %u", c.at[i]); std::printf("\n"); for (uint32_t i = 0; i < a->ncands; ++i) std::printf(" cand %u/%u", a->cands[i].frame, a->cands[i].strength); std::printf("\n"); }
        CHECK(found == hits.size(), "TRANSIENT found (refined, within 300 frames before) %u of %zu hits (stereo %u, %u cuts, %u candidates)", found, hits.size(), stereo, c.n, a->ncands);
        CHECK(c.n <= hits.size() + 2, "TRANSIENT: %u cuts for %zu hits (stereo %u)", c.n, hits.size(), stereo);
        CHECK(c.at[0] == 0, "the first cut is the start");
        for (uint32_t i = 1; i < c.n; ++i) CHECK(c.at[i] > c.at[i - 1] && c.at[i] - c.at[i - 1] >= 2646, "cuts ascending and apart");
        // fewer at a lower sensitivity, never more
        uint32_t last = 99;
        for (int s = 99; s >= 0; s -= 11) {
            Cuts d; chop_transient(*a, (uint32_t)s, 2646, d);
            CHECK(d.n <= last + 0, "sens %d gives %u cuts, more than at a higher sens (%u)", s, d.n, last);
            last = d.n;
        }
        Cuts z; chop_transient(*a, 0, 2646, z);
        CHECK(z.n >= 1 && z.n <= 3, "sens 0: the strongest only (%u)", z.n);
        delete a;
    }
    // silence: no onsets, one slice
    Loop s = make_loop(100000, 1, {}, 5, 0.0);
    Analysis* a = analyse(s, 1);
    Cuts c; chop_transient(*a, 99, 2646, c);
    CHECK(c.n == 1 && c.at[0] == 0, "silence: one slice (%u)", c.n);
    delete a;
}

// A dense loop of 400 hits: the candidates hold the strongest 160, and the loudest hit, late in the sample, is a cut.
static void test_dense() {
    std::vector<uint32_t> hits;
    for (uint32_t i = 0; i < 400; ++i) hits.push_back(2000 + i * 2100);
    Loop l = make_loop(850000, 1, hits, 3, 0.001);
    // the loudest: a burst at the end, twice as loud as any (made by hand over the loop)
    for (uint32_t i = 0; i < 4000; ++i) {
        const int16_t v = (int16_t)((i & 1) ? 30000 : -30000) ;
        l.data[2 * (840000 + i)] = v; l.data[2 * (840000 + i) + 1] = v;
    }
    Analysis* a = analyse(l, 1);
    CHECK(a->ncands == CANDS_MOST, "the candidates full (%u)", a->ncands);
    Cuts c; chop_transient(*a, 0, 2646, c);
    bool late = false;
    for (uint32_t i = 0; i < c.n; ++i) if (c.at[i] + 512 >= 840000 && c.at[i] <= 840000 + 256) late = true;
    CHECK(late, "the loudest hit, 840000, is the first cut after the start (%u cuts: %u %u)", c.n, c.n > 1 ? c.at[1] : 0, c.n > 2 ? c.at[2] : 0);
    delete a;
}

static void test_even_beat() {
    for (uint32_t parts = 1; parts <= 24; ++parts) {
        Cuts c; chop_even(882000, parts, c);
        CHECK(c.n == parts, "EVEN %u: %u cuts", parts, c.n);
        for (uint32_t i = 0; i < c.n; ++i) CHECK(c.at[i] == (uint32_t)((uint64_t)i * 882000 / parts), "EVEN cut %u of %u", i, parts);
    }
    Cuts c; chop_even(1000, 0, c); CHECK(c.n == 1, "EVEN 0 parts is 1");
    chop_even(1000, 99, c); CHECK(c.n == 24, "EVEN at most 24");
    const uint32_t b8 = beat8_of_bpm16(120 * 16);               // 22050 frames a beat
    CHECK(b8 == 22050 * 8, "120 BPM: %u", b8);
    for (uint32_t n = 0; n < NOTES; ++n) {
        Cuts d; chop_beat(441000, b8, n, d);
        const uint32_t step = note_frames(b8, n);
        CHECK(step == (uint32_t)(22050.0 * 8 * std::pow(2.0, (double)n - 6)), "note %u: %u frames", n, step);
        for (uint32_t i = 0; i < d.n; ++i) CHECK(d.at[i] == i * step, "BEAT cut");
        const uint32_t want = (441000 + step - 1) / step;
        CHECK(d.n == (want < 24 ? want : 24), "BEAT %u cuts, %u wanted", d.n, want);
    }
}

static void test_maps() {
    Slices s; s.n = 5;
    const uint32_t bright[5] = { 400, 100, 900, 50, 300 };
    for (uint32_t i = 0; i < 5; ++i) { s.start[i] = i * 100; s.end[i] = i * 100 + 100; s.bright[i] = bright[i]; }
    int m[KEYS];
    map_keys(s, MAP_ORDER, 1, 0, m);
    for (uint32_t k = 0; k < KEYS; ++k) CHECK(m[k] == (int)(k % 5), "ORDER key %u -> %d", k, m[k]);
    map_keys(s, MAP_SORT, 1, 0, m);
    const int sorted[5] = { 3, 1, 4, 0, 2 };
    for (uint32_t k = 0; k < KEYS; ++k) CHECK(m[k] == sorted[k % 5], "SORT key %u -> %d", k, m[k]);
    for (uint32_t seed = 1; seed < 200; ++seed) {
        map_keys(s, MAP_SHUFFLE, seed * 2654435761u, 0, m);
        int seen = 0;
        for (uint32_t k = 0; k < 5; ++k) seen |= 1 << m[k];
        CHECK(seen == 31, "SHUFFLE is a permutation (seed %u)", seed);
        for (uint32_t k = 5; k < KEYS; ++k) CHECK(m[k] == m[k % 5], "SHUFFLE wraps");
    }
    map_keys(s, MAP_ORDER, 1, 1, m);
    CHECK(m[0] == -1 && m[1] == 0 && m[6] == 0, "the first key left (LAZY)");
    Slices e; e.n = 0;
    map_keys(e, MAP_ORDER, 1, 0, m);
    for (uint32_t k = 0; k < KEYS; ++k) CHECK(m[k] == -1, "no slices: no key");
}

static void test_slices_peaks() {
    std::vector<uint32_t> hits = { 1000, 50000, 100000 };
    Loop l = make_loop(150000, 1, hits, 9, 0.001);
    Analysis* a = analyse(l, 1);
    Cuts c; c.n = 3; c.at[0] = 0; c.at[1] = 50000; c.at[2] = 100000;
    Slices s; slices_of(a, c, 150000, s);
    CHECK(s.n == 3 && s.end[0] == 50000 && s.end[2] == 150000, "slices end at the next cut and at the end");
    // hit 1 (h % 3 == 1) is bright: its slice brighter than the dark ones
    CHECK(s.bright[1] > s.bright[0] && s.bright[1] > s.bright[2], "the bright hit's slice is the brightest (%u %u %u)", s.bright[0], s.bright[1], s.bright[2]);
    // the peaks against the samples
    for (uint32_t f0 = 0; f0 + 5000 < 150000; f0 += 4321) {
        int32_t lo, hi; peaks_range(*a, 0, f0, f0 + 5000, lo, hi);
        int32_t elo = 32767, ehi = -32768;
        const uint32_t b0 = f0 / PEAK * PEAK, b1 = (f0 + 5000 + PEAK - 1) / PEAK * PEAK;
        for (uint32_t f = b0; f < b1 && f < 150000; ++f) { const int32_t v = l.data[2 * f]; if (v < elo) elo = v; if (v > ehi) ehi = v; }
        CHECK(lo == elo && hi == ehi, "peaks at %u: %d %d against %d %d", f0, lo, hi, elo, ehi);
    }
    delete a;
}

// Version 8's analysis step, with the layout's test inside the loop over the frames: the reference that version 9's
// branch-free reading of the frames (analyse_step) must equal bit for bit, stereo and mono, at any step's ends.
static void analyse_step_v8(Analysis& a, const s16* data, u32 from, u32 to, s32& prev) {
    const u32 st = a.stereo;
    for (u32 f = from; f < to; f += (u32)PEAK) {
        u32 end = f + (u32)PEAK;
        if (end > to) end = to;
        s32 l_lo = 32767, l_hi = -32768, r_lo = 32767, r_hi = -32768;
        u32 hf = 0, en = 0;
        for (u32 i = f; i < end; ++i) {
            s32 l, r;
            if (st) { l = data[2u * i]; r = data[2u * i + 1u]; }
            else { l = data[i]; r = l; }
            if (l < l_lo) l_lo = l;
            if (l > l_hi) l_hi = l;
            if (r < r_lo) r_lo = r;
            if (r > r_hi) r_hi = r;
            const s32 m = (l + r) >> 1;
            const s32 d = m - prev;
            hf += (u32)(d < 0 ? -d : d);
            en += (u32)(m < 0 ? -m : m);
            prev = m;
        }
        const u32 p = f / (u32)PEAK;
        if (p < (u32)PEAKS_MOST) {
            a.lo[0][p] = (s16)l_lo; a.hi[0][p] = (s16)l_hi;
            a.lo[1][p] = (s16)r_lo; a.hi[1][p] = (s16)r_hi;
        }
        const u32 h = f / (u32)HOP;
        if (h < (u32)HOPS_MOST) {
            if ((f & ((u32)HOP - 1u)) == 0u) { a.hf[h] = 0; a.en[h] = 0; }
            a.hf[h] += hf >> 4;
            a.en[h] += en >> 4;
        }
    }
}

static void test_step_same_as_v8() {
    uint32_t x = 777;
    auto rnd = [&]() { x = x * 1664525u + 1013904223u; return x; };
    for (int round = 0; round < 24; ++round) {
        const uint32_t stereo = round & 1u;
        const uint32_t frames = 1000u + rnd() % 200000u;
        std::vector<int16_t> data((stereo ? 2u : 1u) * frames + 8u);
        for (auto& v : data) {   // noise, silence, full scale and runs, so every compare and both ends are reached
            const uint32_t k = rnd();
            v = (int16_t)((k >> 28) == 0 ? 0 : (k >> 28) == 1 ? 32767 : (k >> 28) == 2 ? -32768 : (int32_t)(k >> 16) - 32768);
        }
        Analysis* a = new Analysis(); Analysis* b = new Analysis();
        std::memset((void*)a, 0x5a, sizeof *a); std::memset((void*)b, 0x5a, sizeof *b);
        a->stereo = b->stereo = stereo;
        int32_t pa = (int32_t)(rnd() & 0xffff) - 32768, pb = pa;
        const uint32_t step = round < 12 ? 32768u : 256u * (1u + rnd() % 64u);
        for (uint32_t f = 0; f < frames; f += step) {
            uint32_t to = f + step; if (to > frames) to = frames;
            analyse_step(*a, data.data(), f, to, pa);
            analyse_step_v8(*b, data.data(), f, to, pb);
        }
        CHECK(pa == pb, "the mix carried: %d against version 8's %d (stereo %u)", pa, pb, stereo);
        CHECK(std::memcmp(a, b, sizeof *a) == 0, "the analysis differs from version 8's (stereo %u, %u frames, step %u)", stereo, frames, step);
        delete a; delete b;
    }
}

int main() {
    test_arith();
    test_q31();
    test_tempo();
    test_transient();
    test_dense();
    test_even_beat();
    test_maps();
    test_slices_peaks();
    test_step_same_as_v8();
    std::printf("drumchop host test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
