// dc_core.h: drumchop's plain code, apart from the unit: the numbers of the drum sampler's key records, the chop
// (transients, even parts, beats, lazy taps), the keys' map, the waveform's columns. drumchop.cpp reads and writes the
// unit's words and calls these; the host checks run them on a computer. No library, no division by a variable
// (dc_udiv does it), no 64-bit arithmetic (dc_mulhi), so nothing here asks the unit for a name it does not offer.
#pragma once

namespace dc {
typedef unsigned u32;
typedef int s32;
typedef unsigned short u16;
typedef short s16;
typedef unsigned char u8;

// ---------------------------------------------------------------- arithmetic
// (a * b) >> 32, from four 16-bit products.
static inline u32 mulhi(u32 a, u32 b) {
    const u32 al = a & 0xffffu, ah = a >> 16, bl = b & 0xffffu, bh = b >> 16;
    const u32 ll = al * bl, lh = al * bh, hl = ah * bl, hh = ah * bh;
    const u32 mid = (ll >> 16) + (lh & 0xffffu) + (hl & 0xffffu);
    return hh + (lh >> 16) + (hl >> 16) + (mid >> 16);
}

// n / d by long division (d not 0); 0 for d 0.
static inline u32 udiv(u32 n, u32 d) {
    if (d == 0u || n < d) return 0u;
    u32 quot = 0, rest = 0;
    for (u32 bit = 0x80000000u; bit != 0u; bit >>= 1) {     // n's bits from the top, as on paper
        rest <<= 1;
        if (n & bit) rest |= 1u;
        if (rest >= d) { rest -= d; quot |= bit; }
    }
    return quot;
}

static inline u32 umod(u32 n, u32 d) { return n - udiv(n, d) * d; }

static inline s32 clampi(s32 v, s32 lo, s32 hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

// ---------------------------------------------------------------- the key records
// The drum sampler keeps 24 records of 8 words for each drum sound (galfaroth's veffdrumprobe FINDINGS 6, seen again
// here running the unit's own firmware): +0 pitch (semitones in the top 7 bits, a fine part below), +4 start and +8 end as Q31
// fractions of the sound's capacity (882,000 frames stereo, 529,200 mono), +0xc the play mode in the top 3 bits
// (0 gate, 1 one shot, 2 group, 3 loop: (2m + 1) << 28 is a mode's middle), +0x10 the direction (forward below
// 0x40000000), +0x14 the pan (0x40000000 the middle; bit 0 the A/B law), +0x18 the attack, +0x1c the gain
// (0x20000000 = 0 dB).
enum { KEYS = 24, REC_WORDS = 8, CAP_STEREO = 882000, CAP_MONO = 529200, MIN_Q = 0x00100000 };
enum { R_PITCH = 0, R_START = 1, R_END = 2, R_MODE = 3, R_DIR = 4, R_PAN = 5, R_ATTACK = 6, R_GAIN = 7 };

static inline u32 cap_of(u32 stereo) { return stereo ? (u32)CAP_STEREO : (u32)CAP_MONO; }

// A frame as the record's fraction: f * 2^31 / cap rounded up, from 2^31 / cap's whole part and its fraction in 32 bits.
// 2^31 / 882000 = 2434.7887...; 2^31 / 529200 = 4057.9811...
static inline u32 q31_of_frame(u32 f, u32 stereo) {
    const u32 whole = stereo ? 2434u : 4057u;
    const u32 part = stereo ? 3387511802u : 4214197238u;     // round(fraction x 2^32), the host checks hold them
    if (f == 0u) return 0u;
    const u32 q = f * whole + mulhi(f, part) + 2u;          // just above the exact fraction: the render's floor gives f
    return q > 0x7fffffffu ? 0x7fffffffu : q;
}

// The frame a fraction stands for: q * cap / 2^31.
static inline u32 frame_of_q31(u32 q, u32 stereo) { return mulhi(q & 0x7fffffffu, cap_of(stereo) << 1); }

// ---------------------------------------------------------------- single-precision floats, as bits (version 11)
// The drum sampler's page works out its view in single-precision floats (the unit has no float unit: its own
// routines do it, rounding to nearest, ties to even). drumchop draws the same columns only if it gets the very same
// numbers, so it does that arithmetic here on the bits, in whole numbers: normal numbers and zero only (nothing the
// page's view meets is smaller, larger, infinite or not a number). The host checks hold every operation against the
// computer's own floats.
typedef u32 fl;
enum : u32 { FL_ONE = 0x3f800000u, FL_TENTH = 0x3dcccccdu, FL_HI = 0x3f7ffe00u /* 32767 / 32768 */ };

static inline u32 fl_msb(u32 x) {                        // x not 0; no library call: a binary search
    u32 p = 0;
    if (x >> 16) { x >>= 16; p += 16; }
    if (x >> 8) { x >>= 8; p += 8; }
    if (x >> 4) { x >>= 4; p += 4; }
    if (x >> 2) { x >>= 2; p += 2; }
    if (x >> 1) p += 1;
    return p;
}

// (hi:lo + a sticky part below) x 2^e, rounded to 24 bits, as a float of the sign given
static inline fl fl_round(u32 sign, s32 e, u32 hi, u32 lo, u32 sticky) {
    if ((hi | lo) == 0u) return 0u;
    const s32 p = hi ? (s32)(32u + fl_msb(hi)) : (s32)fl_msb(lo);
    s32 s = p - 23;
    u32 m;
    if (s <= 0) m = lo << (u32)(-s);
    else {
        u32 rbit, below;                                  // the first bit dropped, and whether any lower one is set
        if (s < 32) {
            m = (lo >> (u32)s) | (hi << (u32)(32 - s));
            rbit = (lo >> (u32)(s - 1)) & 1u;
            below = s > 1 ? lo & ((1u << (u32)(s - 1)) - 1u) : 0u;
        } else if (s == 32) {
            m = hi; rbit = lo >> 31; below = lo & 0x7fffffffu;
        } else {
            m = hi >> (u32)(s - 32);
            rbit = (hi >> (u32)(s - 33)) & 1u;
            below = lo | (s > 33 ? hi & ((1u << (u32)(s - 33)) - 1u) : 0u);
        }
        if (rbit && (below || sticky || (m & 1u))) ++m;
        if (m == 0x1000000u) { m >>= 1; ++s; }
    }
    const s32 be = e + s + 150;
    return (sign << 31) | ((u32)be << 23) | (m & 0x7fffffu);
}
static inline fl fl_of_int(s32 v) { return v < 0 ? fl_round(1u, 0, 0u, (u32)(-v), 0u) : fl_round(0u, 0, 0u, (u32)v, 0u); }
static inline fl fl_scale2(fl x, s32 n) { return (x & 0x7fffffffu) ? x + ((u32)n << 23) : x; }   // x 2^n, exact
static inline fl fl_neg(fl x) { return (x & 0x7fffffffu) ? x ^ 0x80000000u : 0u; }
static inline int fl_lt(fl a, fl b) {                     // a < b, as the page compares: signed magnitudes
    const s32 ia = (a >> 31) ? -(s32)(a & 0x7fffffffu) : (s32)a, ib = (b >> 31) ? -(s32)(b & 0x7fffffffu) : (s32)b;
    return ia < ib;
}
static inline fl fl_mul(fl a, fl b) {
    if (!(a & 0x7fffffffu) || !(b & 0x7fffffffu)) return 0u;
    const u32 ma = (a & 0x7fffffu) | 0x800000u, mb = (b & 0x7fffffu) | 0x800000u;
    const s32 e = (s32)((a >> 23) & 255u) + (s32)((b >> 23) & 255u) - 300;
    return fl_round((a ^ b) >> 31, e, mulhi(ma, mb), ma * mb, 0u);
}
static inline fl fl_div(fl a, fl b) {                    // b not 0
    if (!(a & 0x7fffffffu)) return 0u;
    const u32 ma = (a & 0x7fffffu) | 0x800000u, mb = (b & 0x7fffffu) | 0x800000u;
    u32 q = 0, r = ma;
    for (u32 i = 0; i < 26u; ++i) { q <<= 1; if (r >= mb) { r -= mb; q |= 1u; } r <<= 1; }   // ma x 2^25 / mb
    const s32 e = (s32)((a >> 23) & 255u) - (s32)((b >> 23) & 255u) - 25;
    return fl_round((a ^ b) >> 31, e, 0u, q, r != 0u);
}
static inline fl fl_add(fl a, fl b) {
    if (!(a & 0x7fffffffu)) return b;
    if (!(b & 0x7fffffffu)) return a;
    if ((a & 0x7fffffffu) < (b & 0x7fffffffu)) { const fl t = a; a = b; b = t; }
    const u32 ea = (a >> 23) & 255u, eb = (b >> 23) & 255u;
    const u32 A = ((a & 0x7fffffu) | 0x800000u) << 6;
    u32 B = ((b & 0x7fffffu) | 0x800000u) << 6;
    const u32 d = ea - eb;
    if (d > 31u) B = 1u;                                  // only a sticky part left
    else if (d) B = (B >> d) | ((B & ((1u << d) - 1u)) != 0u);
    const u32 M = ((a ^ b) >> 31) ? A - B : A + B;
    if (M == 0u) return 0u;
    return fl_round(a >> 31, (s32)ea - 156, 0u, M, 0u);
}
static inline fl fl_sub(fl a, fl b) { return fl_add(a, fl_neg(b)); }
static inline s32 fl_trunc(fl x) {                       // toward 0; |x| under 2^31
    const s32 be = (s32)((x >> 23) & 255u);
    if (be < 127) return 0;
    const u32 m = (x & 0x7fffffu) | 0x800000u;
    const s32 sh = be - 150;
    const u32 v = sh >= 0 ? m << (u32)sh : m >> (u32)(-sh);
    return (x >> 31) ? -(s32)v : (s32)v;
}

// ---------------------------------------------------------------- the drum sampler's key wave (version 11)
// How TE's drum sampler page draws a key's wave (OS 1.7.3+0, read 2026-12-02 and held against its page in the
// stock page pixel for pixel; research/knowledge/os/drum-sampler.md, "How the page draws the key's wave"):
// - the view: the key's in and out as fractions of the sound's capacity, each divided by 32767 / 32768, widened by a
//   tenth of their span each side (cut at 0 and 1); the in and out zooms: the point (the record's word / 2^31) less and
//   plus 237 / capacity (474 frames over the panel's 474 columns);
// - the columns: frames sf = (in x capacity) and ef cut to whole frames, step (ef - sf) / columns; column i at
//   frame i x step + sf. A step over 64 frames reads the sample's overview (each 64 frames' sample of the greatest
//   size, the first such), one block a column; else the sample itself, the greatest of a column's frames. A value is
//   a sample >> 5 (1024 = full scale);
// - the key's gain, k = (g x g) x 16384 cut to a whole number, g the record's gain word / 2^31 divided by 32767 / 32768;
//   each value (v x k) >> 10, held to -1024..1024;
// - the bars (the KEY view): each column's size smoothed with the column before (0.7 / 0.3 in 1024ths), half of it
//   times the panel's height in rows, both ways from the middle; the zooms: unsmoothed, from the middle to the value.
static inline s32 te_size(s32 v) { const s32 x = v < 0 ? -v : v; return x > 32767 ? 32767 : x; }   // ABS (V)
static inline fl te_norm(u32 word) { return fl_div(fl_scale2(fl_of_int((s32)word), -31), (fl)FL_HI); }
// The KEY view's [a, b] from the key's in and out words
static inline void te_view_key(u32 in_w, u32 out_w, fl& a, fl& b) {
    const fl s = te_norm(in_w), e0 = te_norm(out_w);
    const fl e = fl_lt(s, e0) ? e0 : s;
    const fl m = fl_mul(fl_sub(e, s), (fl)FL_TENTH);
    a = fl_sub(s, m);
    if (a >> 31) a = 0u;
    b = fl_add(e, m);
    if (!fl_lt(b, (fl)FL_ONE)) b = FL_ONE;
}
// The in or out zoom's [a, b] around a point's word. Version 12: TE holds the point inside [half, 1 - half] first, so a
// key at the sample's very start (or end) zooms on the first (or last) 474 frames, not on frames before the start
static inline void te_view_zoom(u32 word, u32 cap, fl& a, fl& b) {
    const fl x = fl_scale2(fl_of_int((s32)word), -31);
    const fl half = fl_div(fl_of_int(237), fl_of_int((s32)cap));
    const fl top = fl_sub((fl)FL_ONE, half);
    fl c = fl_lt(half, x) ? x : half;
    if (!fl_lt(c, top)) c = top;
    a = fl_sub(c, half); b = fl_add(half, c);
}
// Version 12: TE's ease into a zoom (its page's draw, OS 1.7.3+0). It keeps the view it drew last and a time t (0 while
// no zoom is on). In a zoom, each frame: k = max(t - 0.5, 0) + 0.6, at most 1; the view = (1 - k) x the view kept + k x
// the zoom's; then t += the frame's milliseconds / 1024 x 2. So a zoom entered from the KEY view closes 60 % of the way
// at each frame for its first quarter second and lands at once after 0.45 s; one entered from the other zoom (t long
// past 0.45) lands at once. Each step in TE's own float arithmetic and order.
static inline void te_ease(fl ka, fl kb, fl ta, fl tb, fl& t, u32 dt_ms, fl& a, fl& b) {
    const fl d = fl_sub(t, 0x3f000000u);                       // t - 0.5
    const fl u = ((d >> 31) && d != 0x80000000u) ? 0u : d;      // below 0: 0 (TE leaves -0 as it is)
    fl k = fl_add(u, 0x3f19999au);                              // + 0.6
    if (!fl_lt(k, (fl)FL_ONE)) k = FL_ONE;
    const fl r = fl_sub((fl)FL_ONE, k);
    a = fl_add(fl_mul(r, ka), fl_mul(k, ta));
    b = fl_add(fl_mul(kb, r), fl_mul(tb, k));
    t = fl_add(fl_scale2(fl_of_int((s32)dt_ms), -9), t);       // (ms / 1024) x 2: both exact
}
// Version 12: TE's fade (the attack, or the release, by the fade mode: the direction word's two low bits) on its page,
// read at its draw (OS 1.7.3+0) and held against its page on a running unit model. In 1024ths of the view, from the in's and the
// out's shares i and o (not cut): L = ((((o - i) x k) >> 10) x 409) >> 10, k the attack as a float x 1024 cut; the
// attack's range [i, i + L) (mode 0 or 2), the release's [o - L, o) (mode 1 or 2). A column c (of 474) lies in a range
// [x0, x1) when 474 x0 <= 1024 c < 474 x1; its share f = ((1024 c / 474 - x0) << 10) / (x1 - x0); the panel's rows from
// its top + 1 down to bot - ((bot - top) f >> 10) (attack) or top + ((bot - top) f >> 10) (release) are TE's grey under
// the wave; the attack's range is asked first.
static inline void fade_ranges(s32 i, s32 o, s32 k, u32 mode, s32& a0, s32& a1, s32& r0, s32& r1) {
    const u32 span = o > i ? (u32)(o - i) : 0u;
    const s32 L = (s32)((((span * (u32)(k < 0 ? 0 : k)) >> 10) * 409u) >> 10);   // span under 2^22, k at most 1024
    a0 = a1 = r0 = r1 = 0;
    if (mode == 0u || mode == 2u) { a0 = i; a1 = i + L; }
    if (mode == 1u || mode == 2u) { r0 = o - L; r1 = o; }
}
static inline s32 fade_frac(u32 c, s32 x0, s32 x1) {
    const s32 at = (s32)(c << 10);
    if (!(474 * x0 <= at && at < 474 * x1)) return -1;
    const u32 pv = udiv(c << 10, 474u);
    return (s32)udiv((pv - (u32)x0) << 10, (u32)(x1 - x0));   // pv >= x0 here; under 2^22 << 10
}
// The last row of column c TE paints grey from the panel's top + 1 down (under the wave); top when none
static inline s32 fade_split(u32 c, s32 a0, s32 a1, s32 r0, s32 r1, s32 top, s32 bot) {
    s32 f = a1 > a0 ? fade_frac(c, a0, a1) : -1;
    if (f >= 0 && f < 1024) return bot - (((bot - top) * f) >> 10);
    f = r1 > r0 ? fade_frac(c, r0, r1) : -1;
    if (f >= 0 && f < 1024) return top + (((bot - top) * f) >> 10);
    return top;
}
// Version 12: TE's ATTACK number: the attack word as its float (the drum type's range, as the in and out), x 100, cut
static inline u32 te_percent(u32 word) { const s32 v = fl_trunc(fl_mul(te_norm(word), 0x42c80000u)); return v < 0 ? 0u : (u32)v; }
// log2 of a positive float in 2^-24ths, from its bits: the exponent, then the mantissa's bits by squaring (as on paper)
static inline s32 fl_log2_q24(fl x) {
    s32 e = (s32)((x >> 23) & 255u) - 127;
    u32 y = ((x & 0x7fffffu) | 0x800000u) << 8;                 // [1, 2) in 2^-31ths
    s32 f = 0;
    for (u32 i = 0; i < 24u; ++i) {
        const u32 h = mulhi(y, y);                                // y^2 in 2^-30ths of [1, 4)
        f <<= 1;
        if (h >= 0x80000000u) { y = h; f |= 1; }                  // y^2 >= 2: halved, a bit of 1
        else y = h << 1;
    }
    return e * (1 << 24) + f;
}
// Version 12: TE's gain in its header: 20 log10(16 g^2) cut toward 0, g the gain word as its float; "-inf" below -80
// (answered as -1000). 20 log10(2) = 6.0205999 in 2^-28ths: 1616142483 (log2 in 2^-24ths x that >> 28, sign kept)
static inline s32 te_db(u32 word) {
    const fl g = te_norm(word);
    const fl x = fl_mul(fl_mul(g, g), 0x41800000u);
    if (!(x & 0x7fffffffu) || (x >> 31)) return -1000;
    const s32 l = fl_log2_q24(x);
    const u32 m = (u32)(l < 0 ? -l : l);
    // m x 6.0206 in 2^-24ths, from 32-bit products: m (under 2^31) x 1616142483 / 2^28
    const u32 hi = mulhi(m, 1616142483u), lo = m * 1616142483u;
    const u32 q24 = (hi << 4) | (lo >> 28);                      // the product >> 28: dB in 2^-24ths
    const s32 db = (s32)(q24 >> 24);
    const s32 v = l < 0 ? -db : db;
    return v < -80 ? -1000 : v;
}
// A ruler's move (1024ths of a pixel) for the point x in the view [a, b]: TE cuts the share to 1024ths, then takes it of
// the panel's 474.5 pixels
static inline s32 te_share(fl x, fl a, fl b) { return fl_trunc(fl_mul(fl_div(fl_sub(x, a), fl_sub(b, a)), 0x44800000u)); }
static inline s32 te_ruler_of(s32 k) {
    k = k > 4096 ? 4096 : k < -4096 ? -4096 : k;        // a point far outside the view (then hidden, as on TE's page)
    return (k * 485888) >> 10;
}
static inline s32 te_ruler(fl x, fl a, fl b) { return te_ruler_of(te_share(x, a, b)); }
// The gain's factor, 1024 at 0 dB
static inline u32 te_gain_k(u32 word) { const fl g = te_norm(word); return (u32)fl_trunc(fl_mul(fl_mul(g, g), 0x46800000u)); }
static inline s32 te_scaled(s32 v, u32 k) { const s32 p = (v * (s32)k) >> 10; return p > 1024 ? 1024 : p < -1024 ? -1024 : p; }
// A frame of the view: frames [sf, ef] over n columns
struct TeSpan { s32 sf, ef; fl step, sff; };
static inline void te_span(fl a, fl b, u32 cap, u32 n, TeSpan& s) {
    const fl capf = fl_of_int((s32)cap);
    s.sf = fl_trunc(fl_mul(a, capf)); s.ef = fl_trunc(fl_mul(b, capf));
    s.step = fl_div(fl_of_int(s.ef - s.sf), fl_of_int((s32)n));
    s.sff = fl_of_int(s.sf);
}
// Version 12: the columns' numbers as floats, worked out once (474 at most): the same bits fl_of_int gives
static inline fl fl_col(u32 i) {
    static fl table[512];
    static u32 made;
    if (!made) { for (u32 k = 0; k < 512u; ++k) table[k] = fl_of_int((s32)k); made = 1; }
    return i < 512u ? table[i] : fl_of_int((s32)i);
}
static inline fl te_x(const TeSpan& s, u32 i) { return fl_add(fl_mul(fl_col(i), s.step), s.sff); }
static inline int te_coarse(const TeSpan& s) { return fl_lt(0x42800000u, s.step & 0x7fffffffu); }   // over 64 frames
// The smoothing of the KEY view's bars: the size before, the next value
static inline s32 te_smooth(s32 prev, s32 v) { const s32 x = v < 0 ? -v : v; return ((x * 716) >> 10) + ((prev * 308) >> 10); }

// ---------------------------------------------------------------- a sample's numbers, for the chop
enum { PEAK = 64, HOP = 256, PEAKS_MOST = 13784, HOPS_MOST = 3448, CANDS_MOST = 160, CUTS_MOST = 24 };

struct Cand { u32 frame, strength; };

// What the analysis keeps, in the pack's working memory.
struct Analysis {
    s16 lo[2][PEAKS_MOST], hi[2][PEAKS_MOST];   // each 64 frames' least and greatest, left and right
    u32 hf[HOPS_MOST];                            // each 256 frames' sum of |x[n] - x[n-1]| of the mix (the bright part)
    u32 en[HOPS_MOST];                            // each 256 frames' sum of |x[n]| of the mix
    Cand cands[CANDS_MOST];                       // onsets found, by frame
    u32 ncands, frames, stereo, peaks, hops;
};

// One step of the analysis: frames [from, to) of the sample (16-bit, left and right in turn when stereo) into the
// peaks and the hops. `prev` carries the mix's last value between steps. `from` and `to` are multiples of HOP (the
// last step may end at the sample's end). The frames are read with no branch on the layout and through two pointers
// that only ever step along the sample: `sh` is 1 for stereo (the right channel one halfword on), 0 for mono (the one
// channel read as both). A branch on the layout inside the loop let the core start, on each wrong guess of that branch,
// a load through a register that held a frame's number; an address made by an add in the loop does the same at its end.
static inline void analyse_step(Analysis& a, const s16* data, u32 from, u32 to, s32& prev) {
    const u32 sh = a.stereo ? 1u : 0u, step = 1u + sh;
    s32 pv = prev;
    for (u32 f = from; f < to; f += (u32)PEAK) {
        u32 end = f + (u32)PEAK;
        if (end > to) end = to;
        s32 l_lo = 32767, l_hi = -32768, r_lo = 32767, r_hi = -32768;
        u32 hf = 0, en = 0;
        const s16* pl = data + (f << sh);        // the left channel (mono: the one)
        const s16* pr = pl + sh;                  // the right (mono: the same)
        for (u32 n = end - f; n != 0u; --n) {
            const s32 l = *pl, r = *pr;
            pl += step; pr += step;
            if (l < l_lo) l_lo = l;
            if (l > l_hi) l_hi = l;
            if (r < r_lo) r_lo = r;
            if (r > r_hi) r_hi = r;
            const s32 m = (l + r) >> 1;
            const s32 d = m - pv;
            hf += (u32)(d < 0 ? -d : d);
            en += (u32)(m < 0 ? -m : m);
            pv = m;
        }
        const u32 pk = f / (u32)PEAK;
        if (pk < (u32)PEAKS_MOST) {
            a.lo[0][pk] = (s16)l_lo; a.hi[0][pk] = (s16)l_hi;
            a.lo[1][pk] = (s16)r_lo; a.hi[1][pk] = (s16)r_hi;
        }
        const u32 h = f / (u32)HOP;
        if (h < (u32)HOPS_MOST) {
            if ((f & ((u32)HOP - 1u)) == 0u) { a.hf[h] = 0; a.en[h] = 0; }
            a.hf[h] += hf >> 4;
            a.en[h] += en >> 4;
        }
    }
    prev = pv;
}

// The onsets, once the hops are in: the hops whose brightness jumps over the mean of the four before, at a local top
// over two hops each side, as candidates with their jump's size and frame (the hop where it began). The strongest
// CANDS_MOST are kept, in no set order. Answers their count.
static inline u32 find_onsets(Analysis& a) {
    u32 n = 0;
    const u32 hops = a.hops;
    for (u32 h = 1; h < hops; ++h) {
        u32 mean = 0;
        for (u32 k = 1; k <= 4u; ++k) mean += h >= k ? a.hf[h - k] : 0u;
        mean >>= 2;
        const u32 v = a.hf[h];
        if (v <= mean + (mean >> 3) + 8u) continue;
        const u32 jump = v - mean;
        int top = 1;
        for (u32 k = 1; k <= 2u && top; ++k) {
            if (h >= k && a.hf[h - k] > v) top = 0;
            if (h + k < hops && a.hf[h + k] > v) top = 0;
        }
        if (!top) continue;
        // a jump that is small against the level is no onset: at least an eighth of the mean
        if (jump < (mean >> 3)) continue;
        // the top is where the hit has filled its hops; it began at the first of the three before that rose by a
        // quarter of the jump
        u32 h0 = h;
        for (u32 k = 1; k <= 3u && h >= k; ++k) {
            if (a.hf[h - k] >= mean + (jump >> 2)) h0 = h - k;
            else break;
        }
        u32 at = n;
        if (n == (u32)CANDS_MOST) {                    // full: the weakest gives way to a stronger one (any order:
            u32 weakest = 0;                           // the chop picks by strength, the taps look at them all)
            for (u32 i = 1; i < n; ++i) if (a.cands[i].strength < a.cands[weakest].strength) weakest = i;
            if (a.cands[weakest].strength >= jump) continue;
            at = weakest;
        } else ++n;
        a.cands[at].frame = h0 * (u32)HOP;
        a.cands[at].strength = jump;
    }
    a.ncands = n;
    return n;
}

// The hit near frame f, on the samples: in [f - HOP, f + 2 HOP) the first frame whose mix reaches a quarter of the
// window's greatest, then 32 frames before it and back to where the mix crosses zero (within 256 frames).
// The sum of a frame's two channels (mono: its one channel), read at p with no branch on the layout: sh 1 stereo, 0 mono,
// mask 0 - sh (the right channel counted only when there is one). Loops walk p along the sample (see analyse_step).
static inline s32 mix_sum(const s16* p, u32 sh, s32 mask) { return (s32)p[0] + ((s32)p[sh] & mask); }

static inline u32 refine_onset(const s16* d, u32 stereo, u32 frames, u32 f) {
    if (f == 0u || f >= frames) return f < frames ? f : 0u;
    const u32 sh = stereo ? 1u : 0u, step = 1u + sh;
    const s32 mask = -(s32)sh;
    const u32 w0 = f > (u32)HOP ? f - (u32)HOP : 0u;
    u32 w1 = f + 2u * (u32)HOP;
    if (w1 > frames) w1 = frames;
    s32 top = 0;
    const s16* p = d + (w0 << sh);
    for (u32 n = w1 - w0; n != 0u; --n, p += step) {
        s32 m = ((s32)p[0] + (s32)p[sh]) >> 1;           // mono: (x + x) >> 1, the one channel
        if (m < 0) m = -m;
        if (m > top) top = m;
    }
    u32 at = f;
    if (top > 64) {
        p = d + (w0 << sh);
        for (u32 i = w0; i < w1; ++i, p += step) {
            s32 m = ((s32)p[0] + (s32)p[sh]) >> 1;
            if (m < 0) m = -m;
            if (4 * m >= top) { at = i; break; }
        }
    }
    u32 g = at > 32u ? at - 32u : 0u;
    const u32 lo = g > 256u ? g - 256u : 0u;
    s32 last = 0;
    p = d + ((g + 1u) << sh);
    for (u32 i = g + 1u; i > lo; --i) {
        p -= step;                                        // frame i - 1
        const s32 m = mix_sum(p, sh, mask);
        if (i != g + 1u && (m == 0 || (m < 0) != (last < 0))) return i - 1u;
        last = m;
    }
    return g;
}

// ---------------------------------------------------------------- the chop
enum Mode { M_TRANSIENT = 0, M_EVEN = 1, M_BEAT = 2, M_LAZY = 3, MODES = 4 };
enum Map { MAP_ORDER = 0, MAP_SORT = 1, MAP_SHUFFLE = 2, MAPS = 3 };
enum { NOTES = 7 };                            // 1/32, 1/16, 1/8, 1/4, 1/2, 1 bar, 2 bars

struct Cuts { u32 n; u32 at[CUTS_MOST]; };     // slice starts, ascending, the first at 0 or more

// Sorted insert, keeping at most CUTS_MOST; a cut closer than `gap` to one there is left out.
static inline int cuts_add(Cuts& c, u32 f, u32 gap) {
    if (c.n >= (u32)CUTS_MOST) return 0;
    u32 at = c.n;                                   // f's place: in front of every cut at or after it
    while (at != 0u && c.at[at - 1u] >= f) --at;
    const int near_before = at != 0u && f - c.at[at - 1u] < gap;
    const int near_after = at != c.n && c.at[at] - f < gap;
    if (near_before || near_after) return 0;
    for (u32 j = c.n++; j != at; --j) c.at[j] = c.at[j - 1u];
    c.at[at] = f;
    return 1;
}

// TRANSIENT: the onsets at least as strong as `sens` (0..99) asks, the strongest first, at most 24 slices, none
// closer than `gap` frames; the sample's start is always the first cut.
// Version 16: only inside the region [lo, hi) (the CHOP view's trim; the whole sample by default, the same cuts as
// before): its start the first cut, the strongest onset inside it the measure of sens.
static inline void chop_transient(const Analysis& a, u32 sens, u32 gap, Cuts& c, u32 lo = 0u, u32 hi = 0xffffffffu) {
    c.n = 0;
    if (hi > a.frames) hi = a.frames;
    cuts_add(c, lo, 0);
    u32 top = 0;
    for (u32 i = 0; i < a.ncands; ++i) if (a.cands[i].frame >= lo && a.cands[i].frame < hi && a.cands[i].strength > top) top = a.cands[i].strength;
    if (top == 0) return;
    // the threshold: the strongest at sens 0, falling with the square of the sensitivity to a 400th of it at 99
    const u32 s = sens > 99u ? 99u : sens;
    const u32 left = 100u - s;                                // 1..100
    u32 thr = mulhi(top, (left * left) * 429496u);            // top * left^2 / 10000
    if (thr < (top >> 9)) thr = top >> 9;
    // the strongest first: pick the best not yet taken, repeatedly (at most 160 x 24 looks)
    u32 taken[(CANDS_MOST + 31) / 32];
    for (u32 i = 0; i < (u32)(CANDS_MOST + 31) / 32u; ++i) taken[i] = 0;
    while (c.n < (u32)CUTS_MOST) {
        u32 best = 0xffffffffu, bs = 0;
        for (u32 i = 0; i < a.ncands; ++i) {
            if (taken[i >> 5] & (1u << (i & 31u))) continue;
            if (a.cands[i].strength >= thr && a.cands[i].strength > bs) { bs = a.cands[i].strength; best = i; }
        }
        if (best == 0xffffffffu) break;
        taken[best >> 5] |= 1u << (best & 31u);
        if (a.cands[best].frame < lo || a.cands[best].frame + gap >= hi) continue;
        cuts_add(c, a.cands[best].frame, gap);
    }
}

// EVEN: `parts` equal parts (1..24).
static inline void chop_even(u32 frames, u32 parts, Cuts& c) {
    c.n = 0;
    if (parts < 1u) parts = 1u;
    if (parts > (u32)CUTS_MOST) parts = (u32)CUTS_MOST;
    for (u32 k = 0; k < parts; ++k) c.at[c.n++] = udiv(k * frames, parts);
}

// The tempo's frames a beat x 8, from the BPM x 16: 2,646,000 frames a minute.
static inline u32 beat8_of_bpm16(u32 bpm16) {
    if (bpm16 < 20u * 16u || bpm16 > 400u * 16u) bpm16 = 120u * 16u;
    return udiv(2646000u << 7, bpm16);
}

// BEAT: a cut every note (`note` 0..6: 1/32, 1/16, 1/8, 1/4, 1/2, a bar, 2 bars of four beats), from the start, at most 24.
static inline u32 note_frames(u32 beat8, u32 note) {
    if (note > 6u) note = 6u;
    return beat8 >> (6u - note);                          // 1/32 is an eighth of a beat: beat8 >> 6
}
static inline void chop_beat(u32 frames, u32 beat8, u32 note, Cuts& c) {
    c.n = 0;
    const u32 step = note_frames(beat8, note);
    if (step == 0u) { c.at[c.n++] = 0; return; }
    for (u32 f = 0; f < frames && c.n < (u32)CUTS_MOST; f += step) c.at[c.n++] = f;
}

// A BPM x 16 from the unit's tempo, a float's bits; 0 when it is no tempo.
static inline u32 bpm16_of_bits(u32 bits) {
    const u32 e = (bits >> 23) & 0xffu;
    if ((bits >> 31) || e < 127u + 4u || e > 127u + 9u) return 0;   // 16 .. 1023 BPM
    const u32 m = (bits & 0x7fffffu) | 0x800000u;
    const s32 sh = (s32)e - 127 - 23 + 4;                           // value x 16
    return sh >= 0 ? m << sh : m >> (-sh);
}

// ---------------------------------------------------------------- slices onto keys
struct Slices { u32 n; u32 start[CUTS_MOST], end[CUTS_MOST]; u32 bright[CUTS_MOST]; };

// The slices of the cuts: each to the next cut, the last to the sample's end; their brightness (hf over en of their
// hops, in 1/1024ths) for SORT.
static inline void slices_of(const Analysis* a, const Cuts& c, u32 frames, Slices& s) {
    s.n = c.n;
    for (u32 i = 0; i < c.n; ++i) {
        s.start[i] = c.at[i];
        s.end[i] = i + 1u < c.n ? c.at[i + 1u] : frames;
        u32 hf = 0, en = 0;
        if (a) {
            u32 h0 = s.start[i] / (u32)HOP, h1 = (s.end[i] + (u32)HOP - 1u) / (u32)HOP;
            if (h1 > a->hops) h1 = a->hops;
            if (h1 > h0 + 64u) h1 = h0 + 64u;            // the slice's first 64 hops (1.5 s) say what it sounds like
            for (u32 h = h0; h < h1; ++h) { hf += a->hf[h] >> 4; en += a->en[h] >> 4; }
        }
        s.bright[i] = en ? udiv(hf, (en >> 10) + 1u) : 0u;
    }
}

static inline u32 xorshift(u32& x) {
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return x;
}

// The slice each key plays: `first` keys before it are left (out[k] = -1), the rest take the slices by the map,
// wrapping round when there are fewer slices than keys.
static inline void map_keys(const Slices& s, u32 map, u32 seed, u32 first, int* out) {
    int order[CUTS_MOST];
    const u32 n = s.n;
    for (u32 i = 0; i < n; ++i) order[i] = (int)i;
    if (map == (u32)MAP_SORT) {
        for (u32 i = 1; i < n; ++i) {                     // insertion sort by brightness, dark first
            const int v = order[i];
            u32 j = i;
            while (j > 0 && s.bright[order[j - 1]] > s.bright[v]) { order[j] = order[j - 1]; --j; }
            order[j] = v;
        }
    } else if (map == (u32)MAP_SHUFFLE && n > 1u) {
        u32 x = seed ? seed : 0x9e3779b9u;
        for (u32 i = n - 1u; i > 0; --i) {
            const u32 r = xorshift(x), d = i + 1u;
            const u32 j = r - udiv(r, d) * d;              // r mod (i + 1), by long division: no library
            const int t = order[i]; order[i] = order[j]; order[j] = t;
        }
    }
    for (u32 k = 0; k < (u32)KEYS; ++k) {
        if (k < first || n == 0u) { out[k] = -1; continue; }
        u32 i = k - first;
        while (i >= n) i -= n;
        out[k] = order[i];
    }
}

// ---------------------------------------------------------------- the waveform's columns
// The least and greatest of channel `ch` over frames [f0, f1), from the peaks (whole blocks of 64 touched); the caller
// reads the sample itself where a column holds fewer than 64 frames.
static inline void peaks_range(const Analysis& a, u32 ch, u32 f0, u32 f1, s32& lo, s32& hi) {
    lo = 32767; hi = -32768;
    u32 p0 = f0 / (u32)PEAK, p1 = (f1 + (u32)PEAK - 1u) / (u32)PEAK;
    if (p1 > a.peaks) p1 = a.peaks;
    if (p1 <= p0) p1 = p0 + 1u;
    if (p1 > a.peaks) { lo = hi = 0; return; }
    for (u32 p = p0; p < p1; ++p) {
        if (a.lo[ch][p] < lo) lo = a.lo[ch][p];
        if (a.hi[ch][p] > hi) hi = a.hi[ch][p];
    }
}

}   // namespace dc
