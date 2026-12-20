// TYMPAN: a synthesized drum kit engine (levels 9 and 10) in the
// CR-78 lineage -- tight, thin, one-off -- recreating no hardware
// and sampling nothing: every drum is made at note-on from a pitch-
// enveloped sine body, shaped noise, and a cluster of inharmonic
// square oscillators for the metal. Keys follow the stock Field
// drum layout: TE's drum utility labels the 24 keys F2..E4 (kick,
// kick alt, snare, snare alt, rim, snap, tambourine, then closed
// hat, kick, open hat, ride and crash among the rest); the keys it
// leaves blank carry the remaining CR-78 voices (maracas, guiro,
// bongos, congas, cowbell, claves). Four macros morph the kit --
// transient, decay, body, age -- anchored at each kit's voiced
// values; shift gives kit, metal, space and human. Pressing a knob
// chokes the ringing voices; shift+press locks strict vintage. Ten kits
// ship with the unit's value LFO engaged on transient. The page is
// in tympan_page.cpp; tables and kits are made by gen_tympan.py.
//
// Render allocates nothing, logs nothing, divides by no variable.
// Envelopes and pitch move once a block and are ramped across it;
// oscillators a drum does not use are not run.

#include "build_r6e_card.h"
#include "tympan.h"

extern "C" const Op1fCard op1f_card_tympan OP1F_NAMED("op1f_card_tympan");

#include "tympan_tables.inc"
#include "tympan_presets.inc"

// v10 voice table (gen_tympan.py): one row a key for the three new
// engines, interpreted at note-on into the same body/noise/metal
// primitives the 78 and Ace switches use.
struct TympanNewVoice {
    short f, body_amp, noise_amp, metal_amp, metal_f, click, thump;
    short body_dec, noise_dec, metal_dec, attack, gate_ms, period, width, length;
    i8 hp, lp, metal_lp, metal_hp, mode, coil, q; short aux;
};
#include "tympan_engines.inc"

enum { ASK = 0, FRAMES = 128, DSP = 64, BLOCK_DRUM = 56 };  // 128 frames at 88.2 kHz, DSP at 44.1
// v14 drum: nothing is applied after render (no synth trim/ADSR).
// 32oz measured ~4 dB louder than the same engine as synth; 5/8 is
// -4.08 dB, applied once to the block master (not per sample) so the
// judged v13 level is the starting point. EAR CALL: one constant.
enum { DRUM_TRIM_NUM = 13, DRUM_TRIM_SHIFT = 4 };  // PROTOTYPE B: 13/16, +2.28 dB vs v14.4
// PROTOTYPE B DRIVE (PORTA-AGE.md): +9 dB exponential into the EXISTING tanh,
// DRIVE_COMP stays indexed by age only (uncompensated = level+grit), +1.5 dB
// makeup, pre-shaper bias 3600*(d/100)^1.5 with its DC subtracted post-shaper
// (evens), tone -6 idx max above 50, total gain_q8 cap 1020 (table-safe, no per-sample clamp; 1280+clamp measured +2,075 strict MP-7 peak, rejected), lock <=20.
// d=0: mult/makeup unity, bias 0 -> trim-matched dry bit-exact. Space DSP
// forced 0 (code/voice_bytes NOT yet excised: prototype, see PROTOTYPE.md).
static const short DRIVE_MULT_Q8[101] = {
    256,259,261,264,267,270,272,275,278,281,284,287,290,293,296,299,302,305,308,312,315,318,322,325,328,332,335,339,342,346,349,353,357,360,364,368,372,376,380,383,387,392,396,400,404,408,412,417,421,425,430,434,439,443,448,453,457,462,467,472,477,482,487,492,497,502,507,513,518,523,529,534,540,545,551,557,563,569,574,580,586,593,599,605,611,618,624,631,637,644,650,657,664,671,678,685,692,699,707,714,722};
static const short DRIVE_MAKEUP_Q8[101] = {
    256,256,257,257,258,258,259,259,260,260,260,261,261,262,262,263,263,264,264,265,265,265,266,266,267,267,268,268,269,269,270,270,271,271,271,272,272,273,273,274,274,275,275,276,276,277,277,278,278,279,279,280,280,281,281,282,282,282,283,283,284,284,285,285,286,286,287,287,288,288,289,289,290,290,291,291,292,292,293,293,294,294,295,295,296,296,297,298,298,299,299,300,300,301,301,302,302,303,303,304,304};
static const short DRIVE_BIAS[101] = {
    0,4,10,19,29,40,53,67,81,97,114,131,150,169,189,209,230,252,275,298,322,346,371,397,423,450,477,505,533,562,592,621,652,682,714,745,778,810,843,877,911,945,980,1015,1051,1087,1123,1160,1197,1235,1273,1311,1350,1389,1429,1468,1509,1549,1590,1631,1673,1715,1757,1800,1843,1887,1930,1974,2019,2063,2108,2154,2199,2245,2292,2338,2385,2432,2480,2528,2576,2624,2673,2722,2772,2821,2871,2921,2972,3023,3074,3125,3177,3229,3281,3333,3386,3439,3493,3546,3600};
// v15.1 audit fix: the bias was NOT gain-compensated. gain_q8 runs
// 253 (clean kit, drive 100) to 1020 (capped, age up), so the same
// 3600 bias was up to 4x the designed even-harmonic dose exactly
// where age had already spent the gain cap -- and tanh(x+b)-tanh(b)
// DC is signal-dependent (subtracting bias_out zeroes it only at
// rest), so age+drive became a DC/half-wave knob: WALTZ kick age 80
// d100 DC -0.073 host, positive half FALLING as drive rises, LEAK
// bass age 100 DC -0.156, hats gaining a sub-300 Hz thump. Cap
// bias*gain_q8 at the clean-d100 product (3600*253 = 910,800): bias
// shrinks as age gain grows, so the shaper always sees at most the
// dose B was voiced with. Table is that cap at gain 248,256,..,1024,
// linearly interpolated (render divides by no variable; worst
// interpolated product 910,932, +0.014%). Every anchor gain is
// <=217 and every clean kit at d100 but TWIST/HUSTLE/BOLERO/GO GO is
// <=253, so anchors never take the branch and clean d100 is as
// chosen; what moves is aged/high-age drive only. Residual, plainly:
// a deeply saturated symmetric signal still rectifies toward
// -tanh(b) -- the cap restores the designed dose, it is not a DC
// blocker. Age-100 drive past the gain cap is then honestly
// near-dead (makeup/tone only), not disguised by DC excursion.
static const short DRIVE_BIAS_CAP[98] = {
    3672,3557,3450,3348,3252,3162,3077,2996,2919,2846,2776,2710,2647,2587,
    2530,2475,2422,2371,2323,2277,2232,2189,2148,2108,2070,2033,1997,1962,
    1929,1897,1866,1836,1807,1778,1751,1725,1699,1674,1650,1626,1603,1581,
    1559,1538,1518,1498,1478,1459,1441,1423,1405,1388,1371,1355,1339,1323,
    1308,1293,1279,1265,1251,1237,1224,1211,1198,1185,1173,1161,1150,1138,
    1127,1116,1105,1094,1084,1074,1064,1054,1044,1035,1025,1016,1007,998,
    990,981,973,964,956,948,940,933,925,918,910,903,896,889};

enum { DL_LINE = 16384, VOICE_BYTES = 33280 };

static int clamp16(int v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static u32 held_u(int v, int least, int most) { return (u32)(v < least ? least : v > most ? most : v); }

// semitone multipliers q15, -6..+6
static const int SEMI_Q15[13] = { 23170, 24548, 26008, 27554, 29193, 30929, 32768,
                                    34716, 36781, 38968, 41285, 43740, 46341 };
static u32 step_hz(int hz) { return (u32)hz * 97391u; }   // f * 2^32 / 44100, one step a frame
// metal runs at half rate (its cluster sits at 4-6 kHz); its filter
// coefficients come from 17 table steps up, one octave, to land on
// the named cutoff at the half rate
static int lp_half(int idx) { return TYMPAN_LP[idx + 17 > 99 ? 99 : idx + 17]; }

static inline int sine_near(const short* tab, u32 phase) __attribute__((always_inline));
static inline int sine_near(const short* tab, u32 phase) { return tab[phase >> 23]; }
int tympan_sine_read(u32 phase) { return TYMPAN_SINE[phase >> 23]; }

static inline int drive_eval(const short* tab, int x, int gain_q8) __attribute__((always_inline));
static inline int drive_eval(const short* tab, int x, int gain_q8) {
    // v12: interpolated for every voice, exactly the v11 kick
    // arithmetic (so the judged kick stays bit-exact). The plain
    // table was not just a staircase: at anchor drive one entry is
    // ~1,560-1,640 input units, so |mix| under ~780-820 mapped to
    // exactly zero and almost every non-kick tail was amputated at
    // -9..-21 dB re its own peak, gates never acting (v12 audits).
    // x is clamped16 and gain_q8 <= 1020 (B cap, proved: u in 512..261628), so u stays inside the table, no per-sample clamp.
    u32 u = (u32)(((x * gain_q8) >> 8) + 131072); u32 di = u >> 9;
    return tab[di] + (((tab[di + 1u] - tab[di]) * (int)(u & 511u)) >> 9);
}

// ---------------------------------------------------------------- published kits
static TympanKit edit_store[8][2];
static volatile u32 edit_live[8];
static volatile u32 edit_on[8];
static volatile u32 choke_stamp[8];  // v14.3: manual choke is per slot, not every Tympan slot
// One oscillator per voice, like the hardware both engines come
// from: a retrigger stamps its key (per slot) and any older voice
// of that key fades with the choke gain instead of stacking tails.
static volatile u32 key_stamp[8][25];  // 24 = bass tank, separate from kick (v14.3)

const TympanKit* tympan_kit_of(unsigned slot) {
    if (slot >= 8u || !edit_on[slot]) return &TYMPAN_FACTORY[0];
    return &edit_store[slot][edit_live[slot] & 1u];
}
void tympan_publish(unsigned slot, const TympanKit* kit) {
    if (slot >= 8u) return;
    tympan_kit_copy(edit_store[slot][(edit_live[slot] & 1u) ^ 1u], *kit);
    edit_live[slot] = (edit_live[slot] & 1u) ^ 1u;
    edit_on[slot] = 1;
}
void tympan_choke(unsigned slot) { choke_stamp[slot & 7u] += 1u; }

volatile u32 tympan_act_stamp, tympan_act_env, tympan_act_type;
volatile u32 tympan_hit_stamp, tympan_hit_type, tympan_hit_vel;
static volatile u32 tamb_count;

// ---------------------------------------------------------------- voice state
struct TympanState {
    u32 body_phase, metal_phase[4];
    u32 body_step, body_target;
    int body_env, noise_env, metal_env, click_env;
    int body_coeff, noise_coeff, metal_coeff, click_coeff;
    int body_amp, noise_amp, metal_amp, click_amp;
    int noise_hp_a, noise_lp_a, metal_hp_a;
    int noise_lp, noise_hp_lp, metal_hp_lp, tone_lp, tone_lp2;
    int noise_lp2, noise_hp_lp2, metal_hp_lp2, thump;
    int metal_lp, metal_lp2, metal_lp_a;
    u32 hold_metal, gate_noise, gate_metal;   // envelope plateau / hard gate, in samples
    u32 body_attack;                          // ringing-oscillator build-up, in samples
    u32 rng, age, max_age, choke_seen;
    int choke_gain, pan;                 // pan -32767..32767
    int crush_hold, crush_count, accent_env, prev_l, prev_r;
    int echo_lp; u32 metal_step;
    int room_lp, wet_out;   // v14.2: room pole; wet output, carried across blocks
    u32 key_seen, ace; int wet_send;   // choke stamp, engine id (0..4), space send q15
    u32 xmode, xperiod, xwidth, xlen, hold_noise;  // v10 envelope mode (99 = legacy)
    int coil_b, coil_a1, coil_a2, coil_lp, metal_ratio, metal_two, xaux;
    u32 dl_at, sounding, type, scrape;   // scrape: burst/ratchet phase
    u32 cut;                             // v14: CUT received, fast fade then end
    u32 kit_idx, choke_id, loud_until;   // v14.3: note-on kit/tank latch; last audible + echo margin
    int comp_ddecay, gate_n_coeff, gate_m_coeff;
    int master_prev, choke_prev, wet_peak, tone_cur, gain_cur, crush_prev;
    short dl[DL_LINE];
};
static_assert(sizeof(TympanState) <= (u32)VOICE_BYTES, "voice memory is what the ask says");

// v14: no note decoding. The drum block gives the exact key 0..23,
// so v13's phase-step table, two-octave normalisation and the odd-
// octave rotation caveat are all gone.

// decay index scaled by the decay macro's travel from its anchor:
// the 78 is tight at the anchor and opens up either side of it
static int dec_scaled(int dec, int ddecay) {
    return clampi(dec + ((ddecay * 3) >> 2), 2, 99);
}
// second envelope stage: below about -21 dB the 78's voices die
// faster than a plain exponential (noise gates shut, ringing
// oscillators lose their drive), so the tail coefficient's
// distance from unity grows by three quarters -- t-20 is
// untouched, t-40/t-60 pull in toward the reference ratios
static int tail_coeff(int coeff, int env) {
    if (env >= 3000) return coeff;
    int c = coeff - (((32768 - coeff) * 3) >> 2);
    return c < 2000 ? 2000 : c;
}
// Bodies steepen earlier and harder (v9 ring fix): measured, the
// references decay fast early and slow late, while one exponential
// held the pitched partial high through 25-100 ms -- where the ear
// tracks it as a note -- then cut it off. Below about -13 dB the
// tank loses drive at twice the rate. Noise/metal keep tail_coeff,
// so the approved hiss warmth and cymbal lengths are untouched.
static int body_tail_coeff(int coeff, int env) {
    if (env >= 7000) return coeff;
    int c = coeff - (32768 - coeff);
    return c < 2000 ? 2000 : c;
}
// hard gate for the long noise/metal voices, opening with the
// decay macro so the knob still stretches the ring when turned
static u32 gate_at(int base, int ddecay) {
    int g = base + ddecay * 220;
    return (u32)(g < 800 ? 800 : g);
}

// v14.3: a gate is the start of a fade, not a mute. The old table
// gate (20000/block, then tail steepening) silenced ER-9's open hat
// from -14 dB at its shipped default and from -2 dB at decay 100 in
// ~15 ms; crashes were chopped at -5..-11 dB at the 1.36 s clamp.
// Fade time is a quarter of the gate, 41..272 ms to -40 dB, and
// never slower than the voice's own coefficient -- so a voice that
// had already died by its gate (most anchors) is untouched, and a
// still-loud one ends as a tail instead of a chop. Ratchet/guiro/
// shaker trains fade by the same rule. Note-on only, no division.
static int gate_fade_coeff(u32 gate, int natural) {
    if (gate == 0xffffffffu) return natural;
    int fade = clampi((int)(gate >> 2), 1800, 12000);
    int lo = 0, hi = 60;  // binary: note-on is a peak block, no long scans
    while (lo < hi) { int mid = (lo + hi) >> 1; if ((32768 - TYMPAN_DEC64[mid]) * fade > 9666560) lo = mid + 1; else hi = mid; }
    int i = lo;
    int c = TYMPAN_DEC64[i];
    return c < natural ? c : natural;
}
// v14.3: decay for the fast tanks (claves, rims, blocks) in the
// index domain, like everything else. The linear coefficient
// (base + ddecay*260..320) made tau explode near unity then clamp:
// +3.5..4 dB RMS and a 3x tail inside five decay units, dead above.
// Distance from unity scales by the DEC64 table's own ratio, so
// the anchor coefficient is exact and travel is log-smooth.
static int coeff_scaled(int base, int ddecay) {
    int idx = clampi(36 + ((ddecay * 3) >> 2), 2, 99);
    if (idx == 36) return base;  // anchor exact
    int dist = ((((32768 - base) * (32768 - TYMPAN_DEC64[idx])) >> 8) * 1253) >> 12;  // /837, no libgcc
    return clampi(32768 - dist, 4000, 32650);
}

// Note-on out of line (v10): three table engines plus two switches
// made the render function big enough that the sample loop paid
// instruction-cache misses every block; strict dense MP-7 was
// 44.8k cold / 38.8k steady. The loop stays compact, note-on is cold.
// v12: note-on also Os. It is cold, switch-heavy code executed once a
// hit, so instruction-cache lines touched cost more than the extra
// instructions Os spends; -O2 inlining/unrolling of the two switches
// was the v12 peak (38,297/40,000 crossing). Os shrank the pack ~3.8 KB
// and, with bit-exact loop guards (silent metal pays no step math,
// gmode 0 short-circuits the gain chain, key bitmasks), brought the
// strict worst to 36,472 with audio bit-exact (opt/, 180 scenarios).
static void tympan_note_table(TympanState* v, const TympanKit& kit, int key, int engine, int dtrans, int ddecay, int dbody, int dmetal, int soft, int& f_body, int& f_start_mult, int& metal_base);
static void __attribute__((noinline, optimize("Os"))) tympan_note_on(TympanState* v, const Op1fDrumVoiceBlock* now,
        const TympanKit& kit, const int* val, int dtrans, int ddecay, int dbody, int dage, int locked) {
        int pkey = (int)(now->key < 24u ? now->key : 23u);  // exact stock drum key 0..23 (base 63); clamp as thump, NOT %24: unsigned modulo at -Os calls ___umulsi3_highpart, a libgcc name nobody offers and the loader leaves the pack out
        // v13 stock one-to-one placement (TE drum utility + TE
        // standard-layout diagram; see key-placement/README.md).
        // pkey is the STOCK slot; key is the v12 legacy voice that
        // voices it in this engine's circuit idiom, so every switch,
        // table, loop mask, choke stamp and space send below stays
        // legacy-indexed and the judged voices are bit-exact where a
        // slot is unmodified. Kick/snare alternates and bass 1-5
        // share their circuit's legacy voice (and choke stamp: one
        // kick tank, monophonic bass, like the hardware) and are
        // dosed apart at the end of note-on.
        //   F kick  F# kick-alt  G snare  G# snare-alt  A rim  A# clap
        //   B tamb  C shaker(08) C# closed D kick-long D# open E clave(10)
        //   F low-tom(11) F# ride G mid-tom(12) G# crash A hi-tom(13)
        //   A# cowbell B guiro(14) C..E bass 1-5
        static const i8 STOCK[24] = {0,0,2,2,4,5,6,7,8,0,10,19,
                                     16,13,12,15,14,17,11,0,0,0,0,0};
        int key = STOCK[pkey];
        if (pkey == 3 && kit.spare == 2) key = 3;  // MP-7 has a real second snare; use it
        int tune = clampi(dbody >> 4, -6, 6);        // body tunes the kit
        u32 bass_step = 0;  // v15.1: exact bass phase step, 0 = not a bass key
        int vel = (int)((now->velocity >> 24) & 127u);
        int human = clampi(val[P_HUMAN], 0, 100);
        v->rng = v->rng * 1664525u + 1013904223u;
        int jitter = ((int)(v->rng >> 24) - 128) * human >> 7;   // accent scatter
        int vgain = clampi(6500 + vel * 205 + jitter * 40, 4000, 32767);
        int soft = (kit.flags & TYMPAN_SOFT) ? 1 : 0;
        int engine = kit.spare;        // 0 78, 1 Ace, 2 Minipops, 3 coil/brush, 4 RC-ladder
        int ace = engine == 1;
        int metal_amt = clampi(val[P_METAL], 0, 100);
        if (locked) metal_amt = clampi(metal_amt, 0, (int)kit.metal_amt + 10);  // lock clamps metal too (v9)
        int dmetal = metal_amt - (int)kit.metal_amt;
        v->ace = (u32)engine;
        {   // same-voice choke, plus closed hat choking open, guiros each other
            // v14.3: bass 1-5 are their own tank (24). They shared the
            // kick stamp, so kick+bass -- a normal groove on the stock
            // layout -- could not sound together at all. Bass keys
            // still choke each other (monophonic), kick/kick-alt/long
            // still share. Ride<->crash mutual choke kept (taste flag).
            volatile u32* ks = key_stamp[now->slot & 7u];
            v->choke_id = (u32)(pkey >= 19 ? 24 : key);
            ks[v->choke_id] += 1u;
            if (key == 8) ks[10] += 1u;
            if (key == 11) ks[23] += 1u;
            if (key == 23) ks[11] += 1u;
            if (key == 7) ks[22] += 1u;    // v12: same-circuit pairs the
            if (key == 22) ks[7] += 1u;    // audit found stacking: maracas/
            if (key == 13) ks[15] += 1u;   // quijada/brush and cymbal
            if (key == 15) ks[13] += 1u;   // short/long choke each other
            v->key_seen = ks[v->choke_id];
        }
        // Space send per voice (v9): pitched bodies send little, so
        // the echo stops repeating notes; noise/short voices send
        // full, which is what a room is for.
        // v12: bells/cymbal/maracas/guiros no longer send full on four
        // engines (the v9 pitched-echo fault, still live there).
        v->wet_send = (key == 0 || key == 16) ? 4000
                    : (key == 12 || key == 14 || key == 18 || key == 21 || key == 1 ||
                       key == 17 || key == 20) ? 7000
                    : (key == 2 || key == 15 || key == 11 || key == 23) ? 12000
                    : (key == 7 || key == 22) ? 16000 : 32767;
        v->type = (u32)key;
        v->sounding = 1;
        v->cut = 0;
        v->age = 0;
        v->scrape = 0;
        v->choke_seen = choke_stamp[now->slot & 7u];
        v->choke_gain = 32767;
        v->body_phase = 0;                           // ringing osc starts at the trigger
        for (int i = 0; i < 4; ++i) {
            v->rng = v->rng * 1664525u + 1013904223u;
            v->metal_phase[i] = v->rng;
        }
        v->noise_lp = v->noise_hp_lp = v->metal_hp_lp = 0;
        v->noise_lp2 = v->noise_hp_lp2 = v->metal_hp_lp2 = 0;
        v->metal_lp = v->metal_lp2 = 0; v->metal_lp_a = lp_half(99);
        v->echo_lp = v->room_lp = v->wet_out = 0;   // v14.2: no stale wet state across hits
        v->tone_lp = v->tone_lp2 = 0; v->crush_hold = v->crush_count = v->crush_prev = 0;  // v14.3: stolen voice leaks no pole/hold state
        v->wet_peak = 0; v->loud_until = 0; v->choke_prev = 32767; v->tone_cur = v->gain_cur = -1;
        v->thump = 0; v->prev_l = v->prev_r = 0;
        v->hold_metal = 0; v->body_attack = 0;
        v->xmode = 99; v->xperiod = v->xwidth = v->xlen = v->hold_noise = 0;
        v->coil_b = v->coil_lp = v->metal_two = v->xaux = 0; v->metal_ratio = 369;
        v->gate_noise = v->gate_metal = 0xffffffffu;
        v->body_amp = v->noise_amp = v->metal_amp = v->click_amp = 0;
        {   // v14.3: accent is a ramp, not a switch. Binary at vel>=108
            // was +2.3..2.8 dB for one velocity step (107->108), and
            // jitter>60 switched random accents on mid-knob at human 61.
            // Velocity accent grows 100->127 (vel <=100, incl. every
            // judged anchor render, exact); human accent grows with
            // jitter past 25, so human 24 never accents and human 100
            // accents in proportion, no mode switch.
            int va = vel > 100 ? (vel - 100) * 1214 : 0;
            int ha = jitter > 25 ? (jitter - 25) * 440 : 0;
            v->accent_env = clampi(va > ha ? va : ha, 0, 32767);
        }
        v->body_env = v->noise_env = v->metal_env = v->click_env = 32767;
        v->body_coeff = v->noise_coeff = v->metal_coeff = TYMPAN_DEC64[36];
        // transient: click length and amount travel together
        v->click_coeff = TYMPAN_DEC64[clampi((soft ? 18 : 10) - (dtrans >> 3), 2, 40)];
        int click_base = clampi(6000 + dtrans * 170, 0, 26000);
        v->noise_hp_a = TYMPAN_LP[clampi(54 + (dtrans >> 2) - (dage >> 2), 4, 99)];
        v->noise_lp_a = TYMPAN_LP[clampi((int)kit.tone + 16 + (dtrans >> 2), 4, 99)];
        v->metal_hp_a = lp_half(clampi(78 + (dtrans >> 2), 4, 99));  // metallic resonance ~5.6 kHz
        v->pan = 0;
        int f_body = kit.kick_f, f_start_mult = 256;
        int metal_base = (int)kit.metal_f * 40;  // ~4080 Hz cluster
        // Metal, fixed (v9): the v7 steep-band noise makeup buried
        // the square cluster (groove RMS -27.40 dB at 0, -27.37 at
        // 100). At and below the kit anchor the gain is exactly the
        // judged v8 curve; above it the cluster opens hard, capped
        // where the velocity multiply cannot overflow.
        // v14.3: two-slope bonus, cap 64000 (64000*32767 still inside
        // int32). The old clamp made METAL bit-identical 85..100 on
        // WALTZ; anchor and below are exact, mid travel near the old
        // curve, and the top of the knob now moves.
        int metal_gain = metal_amt * 240 + (dmetal > 0
            ? (dmetal <= 30 ? dmetal * 850 : 25500 + (dmetal - 30) * 220) : 0);
        if (metal_gain > 64000) metal_gain = 64000;
        if (engine >= 2) {
            tympan_note_table(v, kit, key, engine, dtrans, ddecay, dbody, dmetal, soft, f_body, f_start_mult, metal_base);
        } else if (ace) {
        // ---- the organ-rhythm engine (Rhythm Ace lineage; service
        // notes and measured one-shots, analysis only, nothing
        // sampled). Passive LC tanks: flat pitch, a spike, then a
        // damped sine -- no pitch envelope anywhere. One shared
        // tuned noise band for maracas/hat/cymbal/tambourine (one
        // noise source, one trim in the hardware), snare broader,
        // guiro its own narrow band. No Metallic Beat cluster, so
        // the metal knob is SIZZLE here: noise band top and gate
        // length, anchored at the kit value. Deliberately not coil
        // ring -- a knob whose job is more ringing is the opposite
        // of what this engine is for.
        int a_hp = clampi(80 + (dtrans >> 3) + (dmetal >> 3), 4, 99);  // v12: narrower (audit dose 82/84 measured no >10k change, -7 dB)
        int a_lp = clampi(78 + (dtrans >> 3) + (dmetal >> 2), 4, 99);
        int siz_gate = dmetal * 35;
        f_start_mult = 256;                    // flat tanks
        switch (key) {
        case 0:  // kick: 56 Hz, long near-sine, trigger click only
            v->body_amp = 29000; f_body = kit.kick_f + (dbody >> 3);
            v->body_coeff = TYMPAN_DEC64[dec_scaled(kit.kick_dec, ddecay)];
            v->body_attack = 384;
            v->noise_amp = clampi((int)kit.kick_click * 120 + dtrans * 90, 0, 14000);
            v->noise_coeff = TYMPAN_DEC64[8]; v->gate_noise = 600;
            v->noise_hp_a = TYMPAN_LP[40]; v->noise_lp_a = TYMPAN_LP[56];
            v->click_amp = clampi((int)kit.kick_click * 150 + dtrans * 110, 0, 18000);
            if (soft) v->click_amp >>= 1;
            break;
        case 1:  // metronome, 1480 Hz (documented; takes woodblock's place)
            v->body_amp = 7200; f_body = 1480;
            v->body_coeff = TYMPAN_DEC64[dec_scaled(13, ddecay)];
            v->click_amp = click_base >> 2; v->pan = -3000;
            v->noise_hp_a = TYMPAN_LP[48]; v->noise_lp_a = TYMPAN_LP[60];
            break;
        case 2:  // snare: 313 Hz tank dead in ~20 ms under broad noise
            v->body_amp = 7000; f_body = 100 + kit.snare_f; v->body_attack = 128;
            v->body_coeff = TYMPAN_DEC64[dec_scaled(kit.snare_dec - 19, ddecay)];
            v->noise_amp = clampi((int)kit.snare_noise * 56, 0, 30000);
            v->noise_coeff = TYMPAN_DEC64[dec_scaled(kit.snare_dec, ddecay)];
            v->gate_noise = gate_at(4200 + siz_gate, ddecay);
            v->noise_hp_a = TYMPAN_LP[clampi(58 + (dtrans >> 3), 4, 99)];
            v->noise_lp_a = TYMPAN_LP[clampi(80 + (dtrans >> 3) + (dmetal >> 3), 4, 99)];
            v->click_amp = soft ? click_base >> 1 : click_base;
            break;
        case 3:  // castanets (invented): the claves tank, shorter
            v->body_amp = 7000; f_body = 2052 + (int)kit.metal_f;
            v->body_coeff = coeff_scaled(18773, ddecay);  // v14.3 index domain
            v->noise_amp = 1800; v->click_coeff = TYMPAN_DEC64[4]; v->noise_coeff = TYMPAN_DEC64[dec_scaled(3, ddecay)]; v->gate_noise = 320;
            v->noise_hp_a = TYMPAN_LP[58]; v->noise_lp_a = TYMPAN_LP[72];
            v->click_amp = click_base >> 1; v->pan = 3000;
            break;
        case 4:  // rim: 1190 Hz, 4 ms table duration, trigger thump
            v->body_amp = 15000; f_body = 1088 + (int)kit.metal_f;
            v->body_coeff = coeff_scaled(15100, ddecay);
            v->thump = -33000; v->pan = -5000;
            break;
        case 5:  // clap-lite (invented): snare band, no body
            v->noise_amp = 2100;   // v12: was ~9 dB over its own spec
            v->noise_coeff = TYMPAN_DEC64[dec_scaled(kit.clap_dec, ddecay)];
            v->gate_noise = gate_at(4200 + siz_gate, ddecay);
            v->noise_hp_a = TYMPAN_LP[clampi(56 + (dtrans >> 2), 4, 99)];
            v->noise_lp_a = TYMPAN_LP[clampi(78 + (dtrans >> 2) + (dmetal >> 3), 4, 99)];
            v->click_amp = click_base >> 1; v->pan = 4000;
            break;
        case 6:  // tambourine: quiet is the point (-17.5 dB table)
            v->noise_amp = 1750;
            v->noise_coeff = TYMPAN_DEC64[dec_scaled(40, ddecay)];
            v->gate_noise = gate_at(9700 + siz_gate, ddecay);
            v->noise_hp_a = TYMPAN_LP[a_hp]; v->noise_lp_a = TYMPAN_LP[a_lp];
            v->pan = 7000;
            break;
        case 7:  // maracas: shared band, 30 ms table, soft onset
            v->noise_amp = 7200;
            v->noise_coeff = TYMPAN_DEC64[dec_scaled(12, ddecay)];
            v->gate_noise = gate_at(1050 + siz_gate, ddecay);
            v->noise_hp_a = TYMPAN_LP[a_hp]; v->noise_lp_a = TYMPAN_LP[a_lp];
            v->pan = -7000;
            break;
        case 8:  // hi-hat: slow first, hard fall (the heard 45 ms voice)
            v->noise_amp = 7600;
            v->noise_coeff = TYMPAN_DEC64[dec_scaled(kit.hat_dec, ddecay)];
            v->gate_noise = gate_at(1400 + siz_gate, ddecay);
            v->noise_hp_a = TYMPAN_LP[a_hp]; v->noise_lp_a = TYMPAN_LP[a_lp];
            v->click_amp = clampi(1400 + dtrans * 200, 0, 17000);
            v->pan = 6000;
            break;
        case 9:  // tambourine low (invented): band pulled down
            v->noise_amp = 1800;
            v->noise_coeff = TYMPAN_DEC64[dec_scaled(38, ddecay)];
            v->gate_noise = gate_at(10600 + siz_gate, ddecay);
            v->noise_hp_a = TYMPAN_LP[clampi(a_hp - 7, 4, 99)];
            v->noise_lp_a = TYMPAN_LP[clampi(a_lp - 7, 4, 99)];
            v->pan = 5000;
            break;
        case 10: // open hat (invented): between hat and cymbal, no wash
            v->noise_amp = 7600;
            v->noise_coeff = TYMPAN_DEC64[dec_scaled(33, ddecay)];
            v->gate_noise = gate_at(7600 + siz_gate, ddecay);
            v->noise_hp_a = TYMPAN_LP[a_hp]; v->noise_lp_a = TYMPAN_LP[a_lp];
            v->click_amp = clampi(1400 + dtrans * 190, 0, 16000);
            v->pan = 6000;
            break;
        case 11: // guiro: 13 ms multivibrator period, narrow 4.2 kHz band
            v->noise_amp = 1900;
            v->noise_coeff = TYMPAN_DEC64[dec_scaled(80, ddecay)];  // v12: flat scrape, gate is the cut
            v->gate_noise = gate_at(11500, ddecay);
            v->noise_hp_a = TYMPAN_LP[clampi(66 + (dtrans >> 3), 4, 99)];  // v12: toward the 4.2 kHz service ring
            v->noise_lp_a = TYMPAN_LP[clampi(70 + (dtrans >> 3) + (dmetal >> 3), 4, 99)];
            v->pan = -6000;
            break;
        case 12: // bongo low, 231 Hz flat
            v->body_amp = 13500; f_body = (int)kit.tom_f + 63; v->body_attack = 128;
            v->body_coeff = TYMPAN_DEC64[dec_scaled(kit.tom_dec + 1, ddecay)];
            v->noise_amp = 3500; v->noise_coeff = TYMPAN_DEC64[10];
            v->noise_hp_a = TYMPAN_LP[54]; v->noise_lp_a = TYMPAN_LP[64];
            v->click_amp = click_base >> 3; v->pan = -8000;
            break;
        case 13: // cymbal, shorter gate (ride place; same voice as 15)
            v->noise_amp = 7300;
            v->noise_coeff = TYMPAN_DEC64[dec_scaled(40, ddecay)];
            v->gate_noise = gate_at(11500 + siz_gate, ddecay);
            v->noise_hp_a = TYMPAN_LP[a_hp]; v->noise_lp_a = TYMPAN_LP[a_lp];
            v->click_amp = clampi(1400 + dtrans * 180, 0, 15000);
            v->pan = 9000;
            break;
        case 14: // bongo high, 447 Hz, t-20 ~24 ms, 1.2 kHz knock kept
            v->body_amp = 13500; f_body = (int)kit.tom_f + 279; v->body_attack = 128;
            v->body_coeff = TYMPAN_DEC64[dec_scaled(kit.tom_dec - 16, ddecay)];
            v->noise_amp = 3600; v->noise_coeff = TYMPAN_DEC64[8]; v->gate_noise = 500;
            v->noise_hp_a = TYMPAN_LP[52]; v->noise_lp_a = TYMPAN_LP[62];
            v->click_amp = click_base >> 2; v->pan = -5000;
            break;
        case 15: // cymbal long: t-40 ~300 ms, ending not ringing
            v->noise_amp = 7900;
            v->noise_coeff = TYMPAN_DEC64[dec_scaled(45, ddecay)];
            v->gate_noise = gate_at(14200 + siz_gate, ddecay);
            v->noise_hp_a = TYMPAN_LP[a_hp]; v->noise_lp_a = TYMPAN_LP[a_lp];
            v->click_amp = clampi(1400 + dtrans * 180, 0, 15000);
            break;
        case 16: // conga low, 168 Hz flat (table says louder than kick; capped near it)
            v->body_amp = 27500; f_body = kit.tom_f; v->body_attack = 192;
            v->body_coeff = TYMPAN_DEC64[dec_scaled(kit.tom_dec - 4, ddecay)];  // v12: the one genuine ringer (+6 dB 25-50 ms)
            v->noise_amp = 4500; v->noise_coeff = TYMPAN_DEC64[11];
            v->noise_hp_a = TYMPAN_LP[48]; v->noise_lp_a = TYMPAN_LP[58];
            v->click_amp = click_base >> 3; v->pan = 7000;
            break;
        case 17: // cowbell: two LC sines 984+1176, H louder, no hold
            v->metal_amp = 15000;
            metal_base = 882 + (int)kit.metal_f;
            v->metal_coeff = TYMPAN_DEC64[dec_scaled(20, ddecay)];
            v->metal_env = 0;
            v->metal_hp_a = lp_half(8);
            v->metal_lp_a = lp_half(52);
            v->noise_amp = 3000; v->noise_coeff = TYMPAN_DEC64[8]; v->gate_noise = 500;
            v->noise_hp_a = TYMPAN_LP[46]; v->noise_lp_a = TYMPAN_LP[58];
            v->click_amp = click_base >> 2; v->pan = -4000;
            break;
        case 18: // conga high (invented), 252 Hz
            v->body_amp = 12000; f_body = (int)kit.tom_f + 84; v->body_attack = 128;
            v->body_coeff = TYMPAN_DEC64[dec_scaled(kit.tom_dec - 3, ddecay)];
            v->noise_amp = 2100; v->noise_coeff = TYMPAN_DEC64[11];
            v->click_amp = click_base >> 3; v->pan = 8000;
            break;
        case 19: // claves, 2154 Hz, spike-forward, t-20 ~9 ms
            v->body_amp = 5200; f_body = 2052 + (int)kit.metal_f;
            v->body_coeff = coeff_scaled(22603, ddecay);  // v14.3: was +4 dB cliff at decay 60-65, dead above
            v->noise_amp = 900; v->noise_coeff = TYMPAN_DEC64[5]; v->click_coeff = TYMPAN_DEC64[4]; v->gate_noise = 400;
            v->noise_hp_a = TYMPAN_LP[52]; v->noise_lp_a = TYMPAN_LP[66];
            v->click_amp = click_base >> 2; v->pan = 5000;
            break;
        case 20: // agogo (invented): the cowbell pair up a fourth-ish
            v->metal_amp = 12500;
            metal_base = 1138 + (int)kit.metal_f;
            v->metal_coeff = TYMPAN_DEC64[dec_scaled(16, ddecay)];
            v->metal_env = 0;
            v->metal_hp_a = lp_half(10);
            v->metal_lp_a = lp_half(56);
            v->noise_amp = 3000; v->noise_coeff = TYMPAN_DEC64[8]; v->gate_noise = 500;
            v->noise_hp_a = TYMPAN_LP[48]; v->noise_lp_a = TYMPAN_LP[60];
            v->click_amp = click_base >> 2; v->pan = -2000;
            break;
        case 21: // conga slap (invented): shell hint + snare-band burst
            v->body_amp = 5000; f_body = kit.tom_f;
            v->body_coeff = TYMPAN_DEC64[dec_scaled(kit.tom_dec - 20, ddecay)];
            v->noise_amp = 1800; v->noise_coeff = TYMPAN_DEC64[12];
            v->noise_hp_a = TYMPAN_LP[54]; v->noise_lp_a = TYMPAN_LP[74];
            v->click_amp = click_base >> 1; v->pan = 6000;
            break;
        case 22: // maraca swell (invented), shortened
            v->noise_amp = 13500;
            v->noise_coeff = TYMPAN_DEC64[dec_scaled(46, ddecay)];
            v->gate_noise = gate_at(11500 + siz_gate, ddecay);
            v->noise_hp_a = TYMPAN_LP[a_hp]; v->noise_lp_a = TYMPAN_LP[a_lp];
            v->pan = -8000;
            break;
        default: // guiro long: the documented second rate, 8 ms (loop)
            v->noise_amp = 1750;
            v->noise_coeff = TYMPAN_DEC64[dec_scaled(87, ddecay)];
            v->gate_noise = gate_at(24300, ddecay);
            v->noise_hp_a = TYMPAN_LP[clampi(66 + (dtrans >> 3), 4, 99)];  // v12: toward the 4.2 kHz service ring
            v->noise_lp_a = TYMPAN_LP[clampi(70 + (dtrans >> 3) + (dmetal >> 3), 4, 99)];
            v->pan = -6000;
            break;
        }
        // v14.3: Ace shared-band voices got QUIETER as transient rose
        // (open hat -0.7 dB RMS, -1.7 peak 0->100: the HP/LP indices
        // narrowed the band and no dose compensated). Band-loss makeup,
        // anchor exact.
        if ((1u << key) & 0xa5c0u)  // tamb/maracas/closed/open/ride/crash
            v->noise_amp = clampi((v->noise_amp * (32768 + dtrans * 150)) >> 15, 0, 30000);
        v->noise_amp = clampi(v->noise_amp + ((v->noise_amp * dmetal) >> 8), 0, 30000);
        } else
        switch (key) {
        case 0:  // F kick
            v->body_amp = 32000; f_body = kit.kick_f + (dbody >> 3);
            f_start_mult = 288; v->body_coeff = TYMPAN_DEC64[dec_scaled(kit.kick_dec, ddecay)];
            v->body_attack = 512;
            v->noise_amp = clampi((int)kit.kick_click * 150 + dtrans * 120, 0, 20000);
            v->noise_coeff = TYMPAN_DEC64[8]; v->gate_noise = 700;
            v->noise_hp_a = TYMPAN_LP[40]; v->noise_lp_a = TYMPAN_LP[56];
            v->click_amp = clampi((int)kit.kick_click * 200 + dtrans * 150, 0, 26000);
            if (soft) v->click_amp >>= 1;
            break;
        case 1:  // F# woodblock (invented in family)
            v->body_amp = 11500; f_body = 720 + (int)kit.metal_f;
            f_start_mult = 320; v->body_coeff = TYMPAN_DEC64[dec_scaled(10, ddecay)];
            v->click_amp = click_base >> 1; v->pan = -3000;  // v12: invented, was louder than kick
            v->noise_hp_a = TYMPAN_LP[44]; v->noise_lp_a = TYMPAN_LP[56];
            break;
        case 2:  // G snare
            // v9: the tank was tied to the noise decay and pinged
            // +16 dB hot at 50 ms vs the reference. Louder, much
            // faster: knock up, ring down. Reference-true, not taste.
            v->body_amp = 8500; f_body = 100 + kit.snare_f; v->body_attack = 128;
            f_start_mult = 272; v->body_coeff = TYMPAN_DEC64[dec_scaled(kit.snare_dec - 13, ddecay)];
            v->noise_amp = clampi((int)kit.snare_noise * 68, 0, 30000);  // v12: spike then plateau,
            v->noise_coeff = TYMPAN_DEC64[dec_scaled(kit.snare_dec, ddecay)];  // not flat loud noise
            v->gate_noise = 3300;
            v->noise_hp_a = TYMPAN_LP[clampi(58 + (dtrans >> 3), 4, 99)];  // steep band, see loop
            v->noise_lp_a = TYMPAN_LP[clampi(75 + (dtrans >> 3), 4, 99)];
            v->click_amp = (click_base * 3) >> 2;
            break;
        case 3:  // G# castanets (invented): paired clicks, dry
            v->body_amp = 7000; f_body = 2000 + (int)kit.metal_f;
            f_start_mult = 260; v->body_coeff = TYMPAN_DEC64[dec_scaled(4, ddecay)];
            v->noise_amp = 5000;
            v->noise_coeff = TYMPAN_DEC64[dec_scaled(6, ddecay)];
            v->noise_hp_a = TYMPAN_LP[58]; v->noise_lp_a = TYMPAN_LP[68];
            v->click_amp = click_base >> 1; v->pan = 3000;  // v12: dry castanets, not a second snare
            break;
        case 4:  // A rim shot
            v->body_amp = 21000; f_body = 1300 + (int)kit.metal_f;
            f_start_mult = 265; v->body_coeff = coeff_scaled(15100, ddecay);
            v->thump = -54000;  // v12: velocity-scaled centrally                       // trigger pulse, decays in the loop
            v->pan = -5000;
            break;
        case 5:  // A# handclap-lite (invented, stock clap place): dry, soft
            v->noise_amp = 6000;   // v12: was the hottest voice in the kit
            v->noise_coeff = TYMPAN_DEC64[dec_scaled(kit.clap_dec, ddecay)];
            v->noise_hp_a = TYMPAN_LP[clampi(58 + (dtrans >> 2), 4, 99)];
            v->noise_lp_a = TYMPAN_LP[clampi(64 + (dtrans >> 2), 4, 99)];
            v->click_amp = click_base >> 1; v->pan = 4000;
            break;
        case 6:  // B tambourine: jingle metal over hiss
            // measured strong/weak: same peak, short/long gate, not 3:1 level
            v->metal_amp = (metal_gain >> 2) + (dmetal > 0 ? clampi(dmetal * 520, 0, 22000) : 0); v->noise_amp = 4900;
            v->metal_coeff = v->noise_coeff = TYMPAN_DEC64[dec_scaled(50, ddecay)];
            v->gate_noise = v->gate_metal = gate_at((tamb_count++ & 1u) ? 9800 : 6800, ddecay);
            v->noise_hp_a = TYMPAN_LP[clampi(68 + (dtrans >> 3), 4, 99)];  // v12: narrower jingle
            v->noise_lp_a = TYMPAN_LP[clampi(66 + (dtrans >> 3), 4, 99)];
            v->metal_lp_a = lp_half(54);
            v->pan = 7000;
            break;
        case 7:  // C maracas: band noise, onset in the loop
            v->noise_amp = 14000;
            v->noise_coeff = TYMPAN_DEC64[dec_scaled(12, ddecay)];
            v->gate_noise = 1400;
            v->noise_hp_a = TYMPAN_LP[clampi(76 + (dtrans >> 3), 4, 99)];
            v->noise_lp_a = TYMPAN_LP[clampi(71 + (dtrans >> 3), 4, 99)];
            v->click_amp = clampi(2500 + dtrans * 180, 0, 16000);
            v->pan = -7000;
            break;
        case 8:  // C# closed hat
            v->metal_amp = metal_gain; v->noise_amp = 19000;
            v->metal_coeff = v->noise_coeff = TYMPAN_DEC64[dec_scaled(kit.hat_dec - 2, ddecay)];
            v->gate_noise = v->gate_metal =
                (u32)(210 + dec_scaled(kit.hat_dec, ddecay) * 46 + metal_amt * 18);
            v->metal_lp_a = lp_half(70);
            v->noise_hp_a = TYMPAN_LP[clampi(79 + (dtrans >> 3), 4, 99)];  // v12: warmth kept, band narrowed
            v->noise_lp_a = TYMPAN_LP[clampi(68 + (dtrans >> 3), 4, 99)];
            v->click_amp = clampi(3000 + dtrans * 230, 0, 20000);  // was 0: transient had no bite
            v->pan = 6000;
            break;
        case 9:  // D tambourine low (invented): darker jingle, longer
            v->metal_amp = (metal_gain >> 2) + (dmetal > 0 ? clampi(dmetal * 520, 0, 22000) : 0); v->noise_amp = 5300;
            metal_base = (int)kit.metal_f * 30;
            v->metal_coeff = v->noise_coeff = TYMPAN_DEC64[dec_scaled(50, ddecay)];
            v->gate_noise = v->gate_metal = gate_at(9500, ddecay);
            v->noise_hp_a = TYMPAN_LP[clampi(60 + (dtrans >> 3), 4, 99)];
            v->noise_lp_a = TYMPAN_LP[clampi(59 + (dtrans >> 3), 4, 99)];
            v->metal_hp_a = lp_half(clampi(70 + (dtrans >> 2), 4, 99));
            v->metal_lp_a = lp_half(58);
            v->pan = 5000;
            break;
        case 10: // D# open hat
            v->metal_amp = (metal_gain * 3) >> 2; v->noise_amp = 14200;
            v->metal_coeff = v->noise_coeff =
                TYMPAN_DEC64[dec_scaled(clampi(kit.hat_dec + 26, 0, 99), ddecay)];
            v->gate_noise = v->gate_metal = gate_at(9000, ddecay);
            v->metal_lp_a = lp_half(70);
            v->noise_hp_a = TYMPAN_LP[clampi(79 + (dtrans >> 3), 4, 99)];  // v12: warmth kept, band narrowed
            v->noise_lp_a = TYMPAN_LP[clampi(68 + (dtrans >> 3), 4, 99)];
            v->click_amp = clampi(3000 + dtrans * 220, 0, 19000);
            v->pan = 6000;
            break;
        case 11: // E guiro: scraped band noise, ratchet in the loop
            v->noise_amp = 11000;
            v->noise_coeff = TYMPAN_DEC64[dec_scaled(80, ddecay)];  // v12: actually flat (58 fell -8.6 dB)
            v->gate_noise = gate_at(12000, ddecay);
            v->noise_hp_a = TYMPAN_LP[clampi(74 + (dtrans >> 3), 4, 99)];  // v12: band was ~1.3 k low and leaky
            v->noise_lp_a = TYMPAN_LP[clampi(72 + (dtrans >> 3), 4, 99)];
            v->pan = -6000;
            break;
        case 12: // F bongo low
            v->body_amp = 32000; f_body = (int)kit.tom_f * 2;
            f_start_mult = 300; v->body_attack = 256; v->body_coeff = TYMPAN_DEC64[dec_scaled(6, ddecay)];
            v->noise_amp = 8500; v->noise_coeff = TYMPAN_DEC64[10];
            v->noise_hp_a = TYMPAN_LP[54]; v->noise_lp_a = TYMPAN_LP[62];  // 2.5 kHz click partial
            v->click_amp = click_base >> 3; v->pan = -8000;
            break;
        case 13: // F# ride: ping over quiet metal
            v->noise_amp = 12500;
            v->noise_coeff = TYMPAN_DEC64[dec_scaled(47, ddecay)];  // v9 mild: invented wash in a little
            v->noise_hp_a = TYMPAN_LP[clampi(80 + (dtrans >> 3), 4, 99)];
            v->noise_lp_a = TYMPAN_LP[clampi(69 + (dtrans >> 3), 4, 99)];
            v->metal_amp = (metal_gain * 3) >> 2;  // v12: ride ping up, wash down. v14.3 note: an intended metal LP 78 sat inside this comment since v12, so the JUDGED ride is the widest pole (99); kept, ear call flagged with A/B, not silently darkened
            v->metal_coeff = TYMPAN_DEC64[dec_scaled(47, ddecay)];
            v->click_amp = clampi(3000 + dtrans * 200, 0, 17000);
            v->gate_noise = v->gate_metal = gate_at(13500, ddecay);
            v->pan = 9000;
            break;
        case 14: // G bongo high
            v->body_amp = 26000; f_body = (int)kit.tom_f * 3;
            f_start_mult = 300; v->body_attack = 256; v->body_coeff = TYMPAN_DEC64[dec_scaled(12, ddecay)];
            v->noise_amp = 4500; v->noise_coeff = TYMPAN_DEC64[10];
            v->noise_hp_a = TYMPAN_LP[54]; v->noise_lp_a = TYMPAN_LP[62];
            v->click_amp = click_base >> 3; v->pan = -5000;
            break;
        case 15: // G# crash cymbal
            v->metal_amp = metal_gain; v->noise_amp = 10600;
            v->metal_coeff = v->noise_coeff = TYMPAN_DEC64[dec_scaled(53, ddecay)];
            v->metal_lp_a = lp_half(70);
            v->gate_noise = v->gate_metal = gate_at(19500, ddecay);
            v->noise_hp_a = TYMPAN_LP[clampi(79 + (dtrans >> 3), 4, 99)];  // v12: warmth kept, band narrowed
            v->noise_lp_a = TYMPAN_LP[clampi(68 + (dtrans >> 3), 4, 99)];
            v->click_amp = clampi(3000 + dtrans * 200, 0, 17000);
            break;
        case 16: // A conga low
            // v9 mild taste (away from the reference, Alex's ear):
            // it had no click at all -- a naked sine reads as a note.
            v->body_amp = 28000; f_body = kit.tom_f; v->body_attack = 384;
            f_start_mult = 296; v->body_coeff = TYMPAN_DEC64[dec_scaled(kit.tom_dec - 3, ddecay)];
            v->noise_amp = 6000; v->noise_coeff = TYMPAN_DEC64[13];
            v->click_amp = click_base >> 2;
            v->noise_hp_a = TYMPAN_LP[48]; v->noise_lp_a = TYMPAN_LP[56];
            v->pan = 7000;
            break;
        case 17: // A# cowbell: two squares, quiet, envelope holds then falls
            v->metal_amp = clampi(14500 + metal_amt * 110, 0, 30000);  // v12: taste-short, dose had overshot to a tick
            metal_base = (int)kit.metal_f * 43 >> 3;   // 545 Hz at the WALTZ anchor
            v->metal_coeff = TYMPAN_DEC64[dec_scaled(18, ddecay)];
            v->hold_metal = 600; v->metal_env = 0;
            v->metal_hp_a = lp_half(clampi(12 + (dtrans >> 2), 4, 99));
            v->metal_lp_a = lp_half(32);   // v12: 18 strangled the 545 Hz tone itself
            v->noise_amp = 1300; v->noise_coeff = TYMPAN_DEC64[8]; v->gate_noise = 500;
            v->noise_hp_a = TYMPAN_LP[44]; v->noise_lp_a = TYMPAN_LP[54];  // knock over tone
            v->click_amp = click_base >> 2; v->pan = -4000;
            break;
        case 18: // B conga high
            v->body_amp = 15000; f_body = (int)kit.tom_f * 3 >> 1; v->body_attack = 256;
            f_start_mult = 296; v->body_coeff = TYMPAN_DEC64[dec_scaled(kit.tom_dec - 11, ddecay)];
            v->noise_amp = 5500; v->noise_coeff = TYMPAN_DEC64[13];
            v->click_amp = click_base >> 2;
            v->pan = 8000;
            break;
        case 19: // C claves
            v->body_amp = 3800; f_body = 2530 + (int)kit.metal_f;
            f_start_mult = 265; v->body_coeff = TYMPAN_DEC64[dec_scaled(5, ddecay)];
            v->noise_amp = 6000; v->noise_coeff = TYMPAN_DEC64[7]; v->gate_noise = 400;
            v->noise_hp_a = TYMPAN_LP[52]; v->noise_lp_a = TYMPAN_LP[60];  // knock over tone
            v->pan = 5000;
            break;
        case 20: // C# agogo (invented second cowbell pitch)
            v->metal_amp = clampi(17500 + metal_amt * 110, 0, 30000);
            v->hold_metal = 600; v->metal_env = 0;
            metal_base = (int)kit.metal_f * 33 >> 2;
            v->metal_coeff = TYMPAN_DEC64[dec_scaled(20, ddecay)];
            v->metal_hp_a = lp_half(clampi(20 + (dtrans >> 2), 4, 99));
            v->metal_lp_a = lp_half(38);
            v->noise_amp = 1500; v->noise_coeff = TYMPAN_DEC64[8]; v->gate_noise = 500;
            v->noise_hp_a = TYMPAN_LP[46]; v->noise_lp_a = TYMPAN_LP[56];  // knock over tone
            v->click_amp = click_base >> 2; v->pan = -2000;
            break;
        case 21: // D conga slap
            v->body_amp = 7000; f_body = (int)kit.tom_f * 7 >> 2;  // a slap is noise, a hint of shell
            f_start_mult = 340; v->body_coeff = TYMPAN_DEC64[dec_scaled(kit.tom_dec - 17, ddecay)];
            v->noise_amp = 4800; v->noise_coeff = TYMPAN_DEC64[16];
            v->noise_hp_a = TYMPAN_LP[52]; v->noise_lp_a = TYMPAN_LP[62];  // v12: band was never set
            v->click_amp = click_base >> 1; v->pan = 6000;
            break;
        case 22: // D# maraca swell (invented): long onset in the loop
            v->noise_amp = 21500;
            v->noise_coeff = TYMPAN_DEC64[dec_scaled(51, ddecay)];  // v12: swell that swells (see gmode 13)
            v->gate_noise = gate_at(12500, ddecay);
            v->noise_hp_a = TYMPAN_LP[clampi(79 + (dtrans >> 3), 4, 99)];  // v12: warmth kept, band narrowed
            v->noise_lp_a = TYMPAN_LP[clampi(68 + (dtrans >> 3), 4, 99)];
            v->pan = -8000;
            break;
        default: // E guiro long
            v->noise_amp = 9500;
            v->noise_coeff = TYMPAN_DEC64[dec_scaled(88, ddecay)];  // ref 820 ms flat; 726 here, taste-capped
            v->gate_noise = gate_at(32000, ddecay);
            v->noise_hp_a = TYMPAN_LP[clampi(74 + (dtrans >> 3), 4, 99)];  // v12: band was ~1.3 k low and leaky
            v->noise_lp_a = TYMPAN_LP[clampi(72 + (dtrans >> 3), 4, 99)];
            v->pan = -6000;
            break;
        }
        if (v->body_attack) v->body_env = 0;
        if (key == 0) {
        // v11 kick pass, one fix in five doses (diagnosis.md, measured
        // against the real one-shots). V10's body was silent for the
        // whole note-on block (env 0, so body_on false) and swelled to
        // a 13-16 ms peak over a tiny band-noise hiss: a naked sine
        // with no front event, which the ear tracks as a ringing note
        // even though our tails measured shorter than every reference.
        // Now the tank starts part-way up -- the references' first
        // cycle is present but smaller than their peak, so neither
        // silence nor a modern full-scale first cycle -- the band
        // noise/click is gone (wrong spectrum: too quiet to thump,
        // loud enough to hiss above 4 kHz), and the thump is what the
        // hardware's is: a lowpassed trigger pulse, in the low/mid,
        // reinforcing the first half-cycle. Body down so the pulse
        // has clamp16 headroom; decay trimmed only where the middle
        // genuinely held too much (MP-7, Maestro) or a long kit rang
        // (caps, applied to the base index so the decay knob still
        // opens fully at 100). Kick only: every other voice, kit
        // field and knob word is untouched.
        //   doses: body x/256, env0, attack, pulse, pulse/click,
        //          tank tone q15, pulse decay q15, dec offset, dec cap
        static const short KICK[5][9] = {
            {218, 22900, 384, 19500, 200, 5152, 32276, -1, 40},  // 78: click-forward, biggest pulse
            {238, 18000, 384, 14000, 150, 3530, 32472, -2, 40},  // Ace: dark pulse, long sine kept
            {228, 19700, 320, 12000, 140, 4165, 32276, -3, 31},  // MP-7: modest pulse, middle shortened
            {250, 13100, 384,     0,   0,    0,     0, -3, 36},  // Maestro: no click at all, 2f knock below
            {246, 18000, 320,  9500, 130, 4351, 32399,  0, 99},  // ER-9: smallest dose, decay was exact
        };
        const short* kd = KICK[engine];
        v->body_amp = (v->body_amp * kd[0]) >> 8;
        v->body_env = kd[1]; v->body_attack = (u32)kd[2];
        v->noise_amp = 0; v->click_amp = 0;
        v->tone_lp = v->tone_lp2 = 0;   // no previous sound in the poles
        int kdec = (int)kit.kick_dec + kd[7];
        if (kdec > kd[8]) kdec = kd[8];
        v->body_coeff = TYMPAN_DEC64[dec_scaled(kdec, ddecay)];
        // transient firms the thump, it does not brighten it
        int front = 32768 + dtrans * 240;
        v->xaux = kd[5];  // the tank's own tone ceiling, see render
        if (kd[3]) {
            int pulse = kd[3] + (int)kit.kick_click * kd[4];
            pulse = clampi((pulse * front) >> 15, 0, 22000);
            v->thump = (pulse * vgain) >> 15;
            v->xwidth = (u32)kd[6];
        }
        if (engine == 0) f_start_mult = 345;  // +35%, settle slowed in the loop
        if (engine == 3) {
            // the boxy knock: a short 2f sine (real 2f -27.5 dB, ours
            // was -39), dead by ~25 ms, on the idle metal oscillator.
            // No pulse, no noise -- this machine is clickless.
            v->metal_amp = clampi(((4600 + (int)kit.kick_click * 90) * front) >> 15, 0, 9000);
            metal_base = f_body * 2; v->metal_two = 1; v->metal_ratio = 256;
            v->metal_env = 32767; v->metal_phase[0] = v->metal_phase[1] = 0;
            v->metal_coeff = TYMPAN_DEC64[6];
            v->metal_hp_a = 400; v->metal_lp_a = 22000;
        }
        }

        if (key != 0) {
        // v12 voice audit pass, central mechanism (three audits, every
        // voice measured against its counterpart; doses per engine live
        // in the switches/tables, the shared bugs live here). The kick
        // bug was in every pitched body: env 0 made body_on false for
        // the whole note-on block, and the rise truncated (attack 64
        // reached 29% env, 128 half, 256 three quarters), so click
        // noise was voiced loud enough to cover the front -- 30-50 dB
        // brighter than any real tank -- and the sine arrived naked.
        // Now, kick-style: tanks start part-way up, band noise/click
        // comes off the low tonal voices entirely (which also turns
        // noise_on off and pays for the interpolated shaper), and the
        // knock is a lowpassed trigger pulse through the tank's own
        // tone ceiling. Transient firms the pulse, never brightens it.
        int low = key == 12 || key == 14 || key == 16 || key == 18;
        if (engine == 0 && low) v->body_attack = key == 16 ? 256u : 192u;
        if (v->body_attack && v->body_amp)
            v->body_env = (key == 2 || (engine == 3 && key == 1)) ? 22000 : 19000;
        if (low && v->body_amp) {
            // hold the judged peak: env now reaches 79-94%, not 50-87%
            int comp = v->body_attack <= 128u ? 240 : v->body_attack <= 192u ? 250
                     : v->body_attack <= 256u ? 262 : 268;
            v->body_amp = (v->body_amp * comp) >> 8;
            v->noise_amp = 0; v->click_amp = 0;
            v->tone_lp = v->tone_lp2 = 0;
            v->xaux = key == 16 ? 6000 : key == 14 ? 11000 : 9000;  // tank ceiling ~1.4-2.9 kHz
            if (!v->xwidth && !v->thump) {   // mode-0 tonal only; xwidth is free there
                static const short PULSE[5] = { 90, 70, 60, 40, 32 };  // ER-9 blips smallest, Maestro near-clickless
                int pulse = (v->body_amp * PULSE[engine]) >> 8;
                pulse = clampi((pulse * (32768 + dtrans * 240)) >> 15, 0, 16000);
                v->thump = (pulse * vgain) >> 15;
                v->xwidth = 32320u;          // pulse tau ~1.7 ms
            }
        }
        if (engine == 3 && key == 1) {       // blocks: env was 29%, mostly click
            v->body_amp = (v->body_amp * 175) >> 8;
            v->xaux = 11000; v->tone_lp = v->tone_lp2 = 0;
        }
        if (key == 17 || key == 20) {
            v->click_amp >>= 1;              // knock under the tone, not over it
            if (engine == 0 && !v->metal_env) v->metal_env = 10000;  // knock dosed down, tone present
            if (engine != 0 && engine != 2 && v->metal_amp) {
                // sine bells present in block 0, phase 0 (78 keeps its
                // knock-forward ring-up; MP-7 pings already strike)
                if (!v->metal_env) v->metal_env = engine == 1 ? 14000 : 24000;
                v->metal_phase[0] = v->metal_phase[1] = 0;
            }
        }
        if (v->thump && key == 4) v->thump = (v->thump * vgain) >> 15;  // rim spike was velocity-deaf
        {   // a click that is a click: the default envelope (t20 ~26 ms,
            // ~40 soft) was a hiss sustain on castanets/claves/bells
            int cc = (key == 1 || key == 3 || key == 17 || key == 19 || key == 20) ? 3
                   : (key == 8 || key == 10 || key == 13 || key == 15) ? 5
                   : (key == 2 || key == 5 || key == 21) ? 7 : 0;
            if (cc) v->click_coeff = TYMPAN_DEC64[clampi(cc - (dtrans >> 4), 2, 20)];
        }
        }
        // v13 stock-slot variants: the only new voicing. All doses
        // are ratios on the engine's own kick/snare circuit, so each
        // engine keeps its idiom (Maestro stays clickless, ER-9 stays
        // a blip); builder to ear-check levels, not re-voice circuits.
        if (pkey == 1) {              // kick alt: up a major third-ish, tighter, firmer front
            f_body = (f_body * 320) >> 8;
            v->body_coeff = TYMPAN_DEC64[dec_scaled((int)kit.kick_dec - 12, ddecay)];
            v->thump = (v->thump * 5) >> 2; v->pan = -2500;
            if (engine == 3) metal_base = f_body * 2;
        } else if (pkey == 9) {       // D kick (TE utility): lower, longer, softer front
            f_body = (f_body * 224) >> 8;
            v->body_coeff = TYMPAN_DEC64[dec_scaled((int)kit.kick_dec + 10, ddecay)];
            v->thump >>= 1; v->pan = 0;
            if (engine == 3) metal_base = f_body * 2;
        } else if (pkey == 3 && key == 2) {       // snare alt: higher tank, drier/shorter noise, off-centre
            if (f_body) f_body = (f_body * 344) >> 8;
            if (v->body_amp) v->body_coeff = TYMPAN_DEC64[dec_scaled(14, ddecay)];
            v->noise_amp = (v->noise_amp * 176) >> 8;
            v->noise_coeff = TYMPAN_DEC64[dec_scaled(18, ddecay)];
            if (v->gate_noise > 6000u) v->gate_noise = 6000u;
            v->pan = 3500;
        } else if (pkey >= 19) {      // bass 1-5: the kick tank tuned C C# D D# E (65..82 Hz),
            static const short BASS_HZ[5] = {65, 69, 73, 78, 82};  // nominal only now (Maestro metal hint)
            // v15.1 audit fix: the integer-Hz table measured
            // -15/-10/-16/0/-12 cents vs C2-E2 (the >>14 tune path
            // truncated a few cents more), so the bass row sat ~1/7
            // semitone flat against any tuned synth or tape loop,
            // unevenly. Exact phase steps, round(f * 2^32 / 44100)
            // for C2 65.4064 .. E2 82.4069 (A440); human drift still
            // applies on top, as designed, and is none at human 0.
            static const u32 BASS_STEP[5] = {6370030u, 6748811u, 7150117u, 7575285u, 8025735u};
            bass_step = BASS_STEP[pkey - 19];
            f_body = BASS_HZ[pkey - 19]; f_start_mult = 256;  // flat (no pitch sweep), long, quiet front
            v->body_coeff = TYMPAN_DEC64[dec_scaled(62, ddecay)];
            v->body_amp = (v->body_amp * 235) >> 8;
            v->thump >>= 2; v->metal_amp >>= 1; v->pan = 0;
            if (engine == 3) metal_base = f_body * 2;
        }
        if (f_body < 30) f_body = 30;
        // v15.1: bass keeps its fractional step through the body-knob
        // tune too ((step>>8)*semi>>7 loses <0.07 cents; the judged
        // >>14 path below is untouched for every other voice)
        u32 target = bass_step ? ((bass_step >> 8) * (u32)SEMI_Q15[tune + 6]) >> 7
                               : step_hz(f_body);
        if (!bass_step) target = ((target >> 14) * (u32)SEMI_Q15[tune + 6]) >> 1;
        int drift = ((((((int)(v->rng >> 20) & 255) - 128) * human) * 10923) >> 18);  // /24, no libgcc  // v14.3: drift scales with human (exact at 24, none at 0; noise itself still varies)
        target = (u32)((int)target + (((int)(target >> 15) * drift * 7) >> 3));
        // tanks vary in decay more than pitch. v14.3: scale the
        // distance from unity, do not add to the coefficient -- the
        // absolute offset was up to 5x tau scatter near unity (CR-78
        // kick decay60/human24 t-50 0.28..0.83 s; the old comment's
        // "+-8%" was wrong by an order of magnitude). Now ~+-9% tau
        // at human 24, ~+-39% at 100, none at 0.
        if (v->body_amp) {
            int dist = 32768 - v->body_coeff;
            dist += (dist * ((((int)(v->rng >> 18) & 7) - 3) * human)) >> 10;
            v->body_coeff = clampi(32768 - dist, 4000, 32650);
        }
        v->body_target = target;
        v->body_step = (target >> 8) * (u32)f_start_mult;
        int metal_hz = (key == 17 || key == 20 || engine >= 2) ? metal_base
                     : metal_base + (int)kit.hat_tone * 2 + jitter * 2;
        u32 mstep = step_hz(clampi(metal_hz, 120, 9000));
        mstep = ((mstep >> 14) * (u32)SEMI_Q15[tune + 6]) >> 1;
        v->metal_step = (u32)((int)mstep + (((int)(mstep >> 15) * drift * 7) >> 3));
        if (bass_step && engine == 3) v->metal_step = target << 1;  // v15.1: Maestro bass metal is the tank octave -- exact, not 2x integer Hz
        v->body_amp = (v->body_amp * vgain) >> 15;
        v->body_amp = clampi(v->body_amp + ((dbody * v->body_amp) >> 8), 0, 32000);
        v->noise_amp = (v->noise_amp * vgain) >> 15;
        v->metal_amp = (v->metal_amp * vgain) >> 15;
        v->click_amp = (v->click_amp * vgain) >> 15;
        // v14.3: loudness comp latched at note-on (the decay knob was
        // a live backwards volume knob: -4.3 dB ducking a ringing
        // crash, LFO-on-decay = tremolo), and frozen where the body
        // coefficient saturates -- bass decay is identical from about
        // +8 (32650 ceiling, kept: raising it is an ear call), so the
        // knob no longer only makes bass quieter past 60. Kick/tank
        // caps likewise; noise voices keep full compensation.
        v->comp_ddecay = pkey >= 19 ? clampi(ddecay, -100, 12)
                       : key == 0 ? clampi(ddecay, -100, 48)
                       : (key == 16 || key == 12 || key == 14) ? clampi(ddecay, -100, 56)
                       : ddecay;
        v->gate_n_coeff = gate_fade_coeff(v->gate_noise, v->noise_coeff);
        v->gate_m_coeff = gate_fade_coeff(v->gate_metal, v->metal_coeff);
        // a safety ceiling only; the audible-end detector in render
        // is the real end (v14.3), so this must never be the chop
        v->max_age = 340000u;
        tympan_act_type = (u32)key;   // blob weight is voice-indexed: legacy is right
        tympan_act_env = 32767;
        tympan_hit_type = (u32)key; tympan_hit_vel = (u32)vel;
        tympan_hit_stamp += 1u;   // the page's blob moves only on hits
}


static void __attribute__((noinline, optimize("Os"))) tympan_note_table(TympanState* v, const TympanKit& kit, int key, int engine, int dtrans, int ddecay, int dbody, int dmetal, int soft, int& f_body, int& f_start_mult, int& metal_base) {
        // ---- v10 engines (tables in gen_tympan.py, specs in
        // tympan-v10/specs/). Flat tanks everywhere, no pitch
        // envelope, no square cluster. The metal knob is BALANCE
        // (2: low/high tilt, the machine's own control), COIL
        // (3: damping resistor on the noise coils), AIR (4: noise
        // highpass and gate together -- thinner and glassier).
        const TympanNewVoice& w = TYMPAN_NEW[engine - 2][key];
        static const short PAN24[24] = {0,-3000,0,3000,-5000,4000,7000,-7000,6000,5000,6000,-6000,
                                        -8000,9000,-5000,0,7000,-4000,8000,5000,-2000,6000,-8000,-6000};
        static const i8 BASE_TOM[3] = {27,22,18}, BASE_HAT[3] = {14,22,12};
        int body_off = (int)kit.tom_dec - BASE_TOM[engine-2];   // kit decay offsets
        int noise_off = (int)kit.hat_dec - BASE_HAT[engine-2];
        f_start_mult = 256;
        f_body = key == 0 ? kit.kick_f + (dbody >> 3) : w.f;
        v->body_amp = w.body_amp; v->body_attack = (u32)w.attack;
        int bd = key == 0 ? kit.kick_dec : w.body_dec;
        v->body_coeff = bd < 0 ? coeff_scaled(-bd * 100, ddecay)  // v14.3 index domain (claves/rims/blocks)
                               : TYMPAN_DEC64[dec_scaled(bd + (key ? body_off : 0), ddecay)];
        v->noise_amp = (w.noise_amp * (engine == 2 ? 18 : engine == 3 ? 26 : 16)) >> 5;  // played levels, measured
        if (key == 2) v->noise_amp = (v->noise_amp * (int)kit.snare_noise) >> 5;
        v->noise_coeff = w.noise_dec < 0 ? coeff_scaled(-w.noise_dec * 100, ddecay)
                                         : TYMPAN_DEC64[dec_scaled(w.noise_dec + noise_off, ddecay)];
        int hp = w.hp, lp = w.lp + (dtrans >> 3);
        if (engine == 2) lp += dmetal >> 3;                     // BALANCE top
        if (engine == 4 && w.hp >= 66) {                        // AIR thins the glass
            // v14.3: AIR was inverted/dead -- fullest hats at 0, -4.2 dB
            // RMS 0->100, -1.1 dB in one unit at 99 (HP index step
            // against LP 99). Half the HP travel, makeup both ways so
            // level rises gently with air instead of falling; anchor exact.
            hp += dmetal >> 4; if (hp > 90) hp = 90;  // no last-unit HP step against LP 99
            v->noise_amp = clampi((v->noise_amp * (32768 + dmetal * (dmetal > 0 ? 400 : 250))) >> 15, 0, 30000);
        }
        v->noise_hp_a = TYMPAN_LP[clampi(hp, 4, 99)];
        v->noise_lp_a = TYMPAN_LP[clampi(lp, 4, 99)];
        if (w.gate_ms) {
            int g = w.gate_ms * 44 + (engine == 4 ? dmetal * (w.gate_ms >> 4) : 0);
            g = ((g * clampi(100 + ddecay * 2 + noise_off * 4, 20, 220)) * 41) >> 12;  // /100, no libcall
            v->gate_noise = (u32)clampi(g, 500, 60000);
        }
        // v14.3: table click tamed above the anchor (MP-7 snare peak
        // +7.4 dB anchor->100, click was the voice; CR-78 travels
        // +4.7 total). Anchor and below exact; above, a third of the dose.
        v->click_amp = w.click ? clampi(w.click + dtrans * (dtrans > 0 ? 20 : 110) + ((int)kit.kick_click - 6) * 120, 0, 24000)
                               : clampi(dtrans * 35, 0, 3500);  // transient admits the pulse
        if (soft) v->click_amp = (v->click_amp * 3) >> 2;
        v->thump = w.thump; v->pan = PAN24[key];
        v->xmode = (u32)w.mode; v->xperiod = (u32)w.period;
        v->xwidth = (u32)w.width; v->xlen = (u32)w.length; v->xaux = w.aux;
        if (w.mode == 0) v->hold_noise = (u32)w.length;         // cymbal plateau
        if (w.mode == 2) {                                      // diode ramp / swell
            int r = w.length - dtrans * (w.length >> 6);        // transient articulates
            v->xlen = (u32)clampi(r, 40, 9000); v->hold_noise = v->xlen;
            // v14.3: slope derived FROM the clamped length. Length and
            // slope used to move independently, so at the transient
            // rails the ramp reached 1-5% and expiry jumped to full
            // gain (Maestro shaker transient 0: 13 ms of silence, then
            // a full-level onset at a block boundary). Binary search,
            // no variable division; near the anchor the slope is the
            // table's own within a unit or two.
            int need = 32767 - (int)v->xwidth, lo = 1, hi = 1024;
            while (lo < hi) { int mid = (lo + hi) >> 1; if (mid * (int)v->xlen >= need) hi = mid; else lo = mid + 1; }
            v->xaux = lo;
        }
        if (w.coil >= 0) {
            int qs = clampi(w.q + ((dmetal * 7) >> 6), 0, 16);  // COIL damping
            const short* c = TYMPAN_COIL[w.coil * 17 + qs];
            v->coil_b = c[0]; v->coil_a1 = c[1]; v->coil_a2 = c[2];
            // v14.3: makeup follows the Q STEP as well as the knob --
            // Q moved every ~9 units against a continuous makeup, so
            // COIL sawtoothed -0.7 dB against its own travel
            v->noise_amp = clampi((v->noise_amp * (32768 + (qs - w.q) * 1400)) >> 15, 0, 30000);
        }
        if (w.metal_amp) {
            v->metal_amp = w.metal_amp; metal_base = w.metal_f; v->metal_two = 1;
            v->metal_coeff = TYMPAN_DEC64[dec_scaled(w.metal_dec + body_off, ddecay)];
            v->metal_hp_a = lp_half(w.metal_hp); v->metal_lp_a = lp_half(w.metal_lp);
            v->metal_ratio = engine == 2 ? 256 : engine == 3 ? 454 : 287;
            if (engine != 2) v->metal_env = 0;                  // bells ring up; pings strike
            else v->metal_phase[1] = v->metal_phase[0];         // one ping, not two cancelling
        }
        if (engine == 2) {                                      // BALANCE, anchored exact
            v->noise_amp = clampi((v->noise_amp * (32768 + dmetal * 470)) >> 15, 0, 30000);
            v->body_amp = clampi((v->body_amp * (32768 - dmetal * 180)) >> 15, 0, 32000);
            if (key == 7 || key == 22 || key == 11 || key == 23) v->wet_send = 7000;
            if (key == 15 || key == 3) v->wet_send = 12000;
        }
        if (engine == 4) {
            if (key == 15) v->wet_send = 12000;
            if (key == 7 || key == 22) v->wet_send = 16000;
            if (key == 17 || key == 20) v->wet_send = 7000;
        }
}

extern "C" unsigned tympan_render(const Op1fDrumVoiceBlock* now) OP1F_NAMED("tympan_render");
extern "C" unsigned tympan_render(const Op1fDrumVoiceBlock* now) {
    int* out = now->out;
    TympanState* v = (TympanState*)now->state;
    if (now->bytes < (u32)BLOCK_DRUM || v == 0) {
        for (u32 k = 0; k < (u32)FRAMES * 2u; ++k) out[k] = 0;
        return 0;
    }
    // v14: macros/kit/lock are more values (base 65), handed every
    // block with T4/LFO-layer moves applied -- authoritative here, so
    // no published edit copy and no frame race. now->values (the stock
    // key's pitch/start/end/mode/direction/pan/fade/gain) is NOT read,
    // deliberately, after reading build_r6e_card.h base 63 (2026-12-18):
    // values[0] pitch (semitones >>25, fine below), [3] mode >>29,
    // [5] pan [6] fade [7] gain 0..0x7fffffff, middle = knob middle --
    // but no unity/dB law is stated, and the kit underneath is arbitrary
    // (whatever kit was picked/previewed before tympan): its per-key
    // gain/pan/pitch were tuned for its samples, can be 0 (silent key)
    // or detuned, and would make Tympan's voiced balance depend on
    // pick history. step (2^27 at pitch/octave 0) is likewise ignored,
    // so drum octave/tuning do not move pitch -- a rhythm box, as v13.
    // CUT from the stock choke group IS honoured (below). Velocity is
    // applied in note-on exactly as v13; own per-voice pan stays.
    // Revisit only with a known neutral kit underneath + measured law.
    unsigned more_count = 0;
    const int* val = op1f_more_of_drum_voice(now, &more_count);
    static const int FALLBACK[P_MORE] = {38,36,44,20,24,10,2,24,0,20};  // WALTZ-ish starts + drive
    if (!val || more_count < 9u) { val = FALLBACK; more_count = (unsigned)P_MORE; }  // B: 9-value old sound must not fall back whole
    if (now->events & (u32)OP1F_VOICE_FRESH) {
        v->sounding = 0;
        v->rng = 0x9e3779b9u + now->voice * 2654435761u + (now->slot & 7u) * 2246822519u;
        v->dl_at = 0;
        v->choke_seen = choke_stamp[now->slot & 7u];
        v->choke_gain = 32767;
    }
    // v14.3: kit latched at note-on. Render used to re-read the
    // CURRENT kit every block, so ringing tails took the new kit's
    // drive/tone/anchors on any navigation (+4.4..5.6 dB crash tail
    // jumps) and a jumped echo tap replayed the attack a second
    // time. Tails now finish as struck; LFO-on-kit changes next
    // hits only. Age/space/transient-tone stay live, against the
    // latched kit's anchors.
    if (now->events & (u32)OP1F_VOICE_BEGINS) v->kit_idx = held_u(val[P_KIT], 0, 29);
    const TympanKit& kit = TYMPAN_FACTORY[v->kit_idx < 30u ? v->kit_idx : 24u];
    int dtrans = clampi(val[P_TRANSIENT], 0, 100) - (int)kit.trans0;
    int ddecay = clampi(val[P_DECAY], 0, 100) - (int)kit.decay0;
    int dbody = clampi(val[P_BODY], 0, 100) - (int)kit.body0;
    int dage = clampi(val[P_AGE], 0, 100) - (int)kit.age0;
    int locked = val[P_LOCK] ? 1 : 0;   // v14: saved more value, not edit-buffer flag
    if (locked) {   // strict-vintage lock: travel clamped to 1978 ranges
        dtrans = clampi(dtrans, -20, 15);
        ddecay = clampi(ddecay, -25, 10);
        dbody = clampi(dbody, -12, 12);
        dage = clampi(dage, -10, 20);
    }

    if (now->events & (u32)OP1F_VOICE_BEGINS)
        tympan_note_on(v, now, kit, val, dtrans, ddecay, dbody, dage, locked);
    // ENDS (key release) does not cut a one-shot; the decay is the
    // envelope, and with no synth ADSR nothing else ends the tail.
    // CUT (stock choke group of the kit underneath, or a steal) gets a
    // fast clickless fade: 0.25 a block reaches silence in ~6 blocks
    // (~9 ms), then the voice is returned. Own cross-voice choke
    // (key_stamp: closed>open, cymbal/guiro/maracas pairs, same tank)
    // is unchanged v13 and does not depend on the kit underneath.
    if ((now->events & (u32)OP1F_VOICE_CUT) && !(now->events & (u32)OP1F_VOICE_BEGINS))
        v->cut = 1;
    if (!v->sounding || v->age > v->max_age) {
        v->sounding = 0;
        for (u32 k = 0; k < (u32)FRAMES * 2u; ++k) out[k] = 0;
        return 0;
    }
    if (v->cut)
        v->choke_gain = (v->choke_gain * 8192) >> 15;
    else if (choke_stamp[now->slot & 7u] != v->choke_seen ||
        (v->choke_id < 25u && key_stamp[now->slot & 7u][v->choke_id] != v->key_seen))
        v->choke_gain = (v->choke_gain * 25590) >> 15;
    if (v->choke_gain < 60) v->choke_gain = 0;
    // v14.3: a fully choked voice is freed (it used to render full
    // DSP, wet sounding, for ~0.8 s); one block at zero first so the
    // ramp below actually reaches silence instead of cutting to it
    if (v->choke_gain == 0 && v->choke_prev == 0) {
        v->sounding = 0;
        for (u32 k = 0; k < (u32)FRAMES * 2u; ++k) out[k] = 0;
        return 0;
    }

    // live macro staging: age drives and darkens, space is shift+grey
    int drive_amt = clampi((int)kit.drive + dage, 0, 99);
    int drv = clampi(more_count > 9u ? val[P_DRIVE] : 20, 0, locked ? 20 : 100);
    int gain_q8 = (TYMPAN_DRIVE_GAIN[drive_amt] * DRIVE_MULT_Q8[drv]) >> 8;
    if (gain_q8 > 1020) gain_q8 = 1020;
    int age_abs = clampi((int)kit.age0 + dage, 0, 100);
    int tone_idx = 93 - ((age_abs * 3) >> 4) + (((int)kit.tone - 58) >> 2) + (dtrans >> 3);
    if (v->ace == 4) {  // AIR lifts the ceiling too (v14.3: lock-clamped, was a lock leak)
        int mm = clampi(val[P_METAL], 0, 100);
        if (locked) mm = clampi(mm, 0, (int)kit.metal_amt + 10);
        tone_idx += (mm - (int)kit.metal_amt) >> 3;
    }
    if (drv > 50) tone_idx -= (drv - 50) >> 3;  // B: max -6, fizz manners not voicing
    int tone_a = TYMPAN_LP[clampi(tone_idx, 8, 99)];
    // v11 kick: the two tone poles are the tank's poles (~0.7-1.2 kHz
    // ceiling, age can still pull below it). They lowpass the trigger
    // pulse and bury the 512-step sine table's -38 dB steps at 60 Hz,
    // which measured as most of the kick's >4 kHz floor -- no extra
    // per-sample filter, which the strict budget would not carry.
    // v12: same ceiling on the low tonal tanks (xaux > 1000 only there
    // and on kick; ramp/scrape aux values are all under 700)
    if (v->xaux > 1000 && tone_a > v->xaux) tone_a = v->xaux;
    // v14.3: live tone/drive move a quarter of the way a block
    // instead of stepping whole (age sweeps and LFO-on-age zipper);
    // exact at note-on and whenever the knobs are still
    if (v->tone_cur < 0) { v->tone_cur = tone_a; v->gain_cur = gain_q8; }
    else {
        int dt = tone_a - v->tone_cur, dg = gain_q8 - v->gain_cur;
        v->tone_cur += (dt >> 2) + (dt > 0 ? 1 : dt < 0 ? -1 : 0);
        v->gain_cur += (dg >> 2) + (dg > 0 ? 1 : dg < 0 ? -1 : 0);
        tone_a = v->tone_cur; gain_q8 = v->gain_cur;
    }
    // age also pulls the noise/metal band tops down (tape, not fizz)
    int drive_bias = DRIVE_BIAS[drv];
    if (gain_q8 > 253) {  // v15.1: bias*gain cap, see DRIVE_BIAS_CAP (slewed gain, so it tracks LFO/age moves)
        int bi = (gain_q8 >> 3) - 31;
        int bcap = DRIVE_BIAS_CAP[bi] + (((DRIVE_BIAS_CAP[bi + 1] - DRIVE_BIAS_CAP[bi]) * (gain_q8 & 7)) >> 3);
        if (drive_bias > bcap) drive_bias = bcap;
    }
    int drive_bias_out = drive_eval(TYMPAN_DRIVE, drive_bias, gain_q8);  // slewed gain, no DC step
    int warm_q15 = 32768 - age_abs * 90;
    int crush = clampi((int)kit.crush + (dage >> 1), 0, 99);
    int crush_shift = crush >> 4;
    int crush_hold_n = 1;  // v14.3: sample-and-hold removed. Averaging before
    // the hold was built and measured first: HF>14k 9.7% -> 9.3%, the
    // zero-order hold itself is the image. Bit-crush, dust and drive
    // keep the age; anchors (hold 1) are exact.
    int dust_amt = clampi((int)kit.dust + dage - 10, 0, 99);
    int space_amt = 0;  // B: SPACE replaced by DRIVE; stored slot 6 ignored in DSP, kept for v14.4 revert
    int echo_wet = space_amt * 160;
    // v14.3: space is continuous from 0. Wet used to switch on at 6
    // with the room already near half strength (kit.room constant),
    // and switch off mid-echo in one block. Room fades in over
    // 0..16 (exact old law at 16+), echo was already proportional,
    // and a sounding wet is run out to silence when space shuts.
    int wet_on = 0;  // B: no wet, compiler can see it
    int room_wet = (clampi((int)kit.room + (space_amt >> 1), 0, 99) * 64 *
                    (space_amt < 16 ? space_amt : 16)) >> 4;
    int echo_fb = space_amt ? 6000 + space_amt * 60 : 0;
    int tap = clampi((int)kit.echo_t * 176, 2600, DL_LINE - 512);
    int width = 46;
    int pan_l = 32767 - ((v->pan > 0 ? v->pan : 0) * width >> 7);
    int pan_r = 32767 - ((v->pan < 0 ? -v->pan : 0) * width >> 7);

    // envelope courses across the block
    int b0 = v->body_env, n0 = v->noise_env, m0 = v->metal_env, c0 = v->click_env;
    int n_coeff = v->age < v->hold_noise ? 32767
                : v->age > v->gate_noise ? v->gate_n_coeff : v->noise_coeff;  // v14.3 gate fade, see gate_fade_coeff
    int m_coeff = v->age < v->hold_metal ? 32767
                : v->age > v->gate_metal ? v->gate_m_coeff : v->metal_coeff;
    v->body_env = v->age < v->body_attack
        ? b0 + (((32767 - b0) * 75) >> 8) : (b0 * body_tail_coeff(v->body_coeff, b0)) >> 15;
    v->noise_env = (n0 * (v->age > v->gate_noise ? n_coeff : tail_coeff(n_coeff, n0))) >> 15;  // v14.3: gate fade is not re-steepened at low level
    v->metal_env = (v->type == 17 || v->type == 20 || v->metal_two) && v->age < 256 && m0 < 32000
        ? m0 + (((32767 - m0) * 75) >> 8) : (m0 * (v->age > v->gate_metal ? m_coeff : tail_coeff(m_coeff, m0))) >> 15;
    v->click_env = (c0 * v->click_coeff) >> 15;
    // per-component gain courses: one multiply a block, not a sample
    int bg0 = (b0 * v->body_amp) >> 15, ng0 = (n0 * v->noise_amp) >> 15;
    int mg0 = (m0 * v->metal_amp) >> 15, cg0 = (c0 * v->click_amp) >> 15;
    int bg_inc = (((v->body_env * v->body_amp) >> 15) - bg0) << 9;
    int ng_inc = (((v->noise_env * v->noise_amp) >> 15) - ng0) << 9;
    int mg_inc = (((v->metal_env * v->metal_amp) >> 15) - mg0) << 9;
    int cg_inc = (((v->click_env * v->click_amp) >> 15) - cg0) << 9;
    int bg_acc = bg0 << 15, ng_acc = ng0 << 15, mg_acc = mg0 << 15, cg_acc = cg0 << 15;
    // v14.3 audible-end detector. The old test killed a voice when
    // component gains were low and ONE instantaneous echo sample
    // crossed +-40 -- echo_lp crosses that constantly while a
    // diffuse echo rings, room/wet were never checked, and the
    // third repeat sat unexamined in the line: decay+space tails
    // were amputated at -28..-38 dBFS, exactly when a user opens
    // both knobs. Now any audible dry gain or wet PEAK (measured
    // over the whole previous block, room included) extends life
    // by a full tap plus margin, so every repeat gets heard and
    // the voice ends only after a tap of actual quiet.
    // v15.1 audit fix: the detector read PRE-drive gains, so the
    // same tail was cut ~9 dB louder at drive 100 (Ace snare d100
    // ended at -50.8 dBFS last-10 ms vs -60.2 at d0). Test the gains
    // scaled by the actual small-signal drive boost -- slewed
    // gain_q8 * makeup, against this kit/age's own drive-20 value
    // (mult 315, makeup 265, same 1020 cap) -- so the threshold
    // follows what is heard: clean d100 ends at ~4.5 units instead
    // of 12, while age 100, whose gain is already capped, barely
    // moves (~10.5; its tails measured fine, and dense all-max pays
    // almost nothing). At or under drive 20 the scale clamps to the
    // reference and both tests are the old integer tests exactly,
    // so every anchor tail is bit-exact. The component-on test
    // scales with it, or the extra life would render silence.
    int end_scale = (gain_q8 * DRIVE_MAKEUP_Q8[drv]) >> 8;
    int ref_g = (TYMPAN_DRIVE_GAIN[drive_amt] * 315) >> 8;
    if (ref_g > 1020) ref_g = 1020;
    int end_unit = (ref_g * 265) >> 8;
    if (end_scale < end_unit) end_scale = end_unit;
    int end_thr = 12 * end_unit, on_thr = 8 * end_unit;
    int bg_s = bg0 * end_scale, ng_s = ng0 * end_scale;
    int mg_s = mg0 * end_scale, cg_s = cg0 * end_scale;
    if (bg_s >= end_thr || ng_s >= end_thr || mg_s >= end_thr || cg_s >= end_thr || v->wet_peak >= 50)
        v->loud_until = v->age + (wet_on ? (u32)tap + 8000u : 0u);
    if (v->age > 1500u && v->age > v->loud_until &&
        bg_s < end_thr && ng_s < end_thr && mg_s < end_thr && cg_s < end_thr && v->wet_peak < 50) {
        v->sounding = 0;
        for (u32 k = 0; k < (u32)FRAMES * 2u; ++k) out[k] = 0;
        return 0;
    }
    // components whose gain course has died are not run
    int body_on = bg_s > on_thr, noise_on = ng_s > on_thr || cg_s > on_thr, metal_on = mg_s > on_thr;
    // pitch falls toward the body, fast at first
    u32 body_step_old = v->body_step;
    int step_diff = (int)v->body_target - (int)v->body_step;
    // v11: the 78 kick's drop is heard over the first ~25 ms (tau
    // ~11 ms), not spent in 4 ms under the attack; all else as was
    v->body_step = (v->type == 0 && v->ace == 0)
        ? (u32)((int)v->body_step + (step_diff >> 3) + (step_diff > 0 ? 1 : step_diff < 0 ? -1 : 0))
        : (u32)((int)v->body_step + (step_diff >> 2) + (step_diff >> 5) + (step_diff > 0 ? 1 : step_diff < 0 ? -1 : 0));
    static const short METAL_RATIO[4] = { 256, 353, 387, 512 };  // metallic beat 4080/5620/6170 + octave
    u32 msteps[4] = {0,0,0,0};
    int metal_osc = 4;
    if (metal_on) {   // v12 opt: silent metal pays no step math (bit-exact)
        u32 mstep = v->metal_step;
        for (int i = 0; i < 4; ++i)
            msteps[i] = (mstep >> 8) * (u32)METAL_RATIO[i];
        if (v->type == 17 || v->type == 20 || v->metal_two) {
            msteps[1] = (mstep >> 8) * (u32)(v->ace >= 2 ? v->metal_ratio : v->ace ? 306 : 369);
            metal_osc = 2;
        }
    }

    // everything the loop touches is cached in locals: voice memory
    // is far away and per-sample field access costs more than the DSP
    u32 rng = v->rng, dl_at = v->dl_at, scrape = v->scrape, age = v->age;
    u32 body_phase = v->body_phase, body_step = body_step_old, type = v->type;
    int body_step_inc = ((int)v->body_step - (int)body_step_old) >> 6;  // v14.3: pitch ramped across the block, not a 689 Hz staircase (flat tanks exact)
    u32 mph[4] = { v->metal_phase[0], v->metal_phase[1], v->metal_phase[2], v->metal_phase[3] };
    int tone_lp = v->tone_lp, tone_lp2 = v->tone_lp2, echo_lp = v->echo_lp, room_lp = v->room_lp;
    int noise_lp = v->noise_lp, noise_hp_lp = v->noise_hp_lp, metal_hp_lp = v->metal_hp_lp;
    int noise_lp2 = v->noise_lp2, noise_hp_lp2 = v->noise_hp_lp2, metal_hp_lp2 = v->metal_hp_lp2;
    int metal_lp = v->metal_lp, metal_lp2 = v->metal_lp2, metal_lp_a = v->metal_lp_a;
    int thump = v->thump;
    int body_amp = v->body_amp, noise_amp = v->noise_amp;
    int noise_lp_a = (v->noise_lp_a * warm_q15) >> 15, noise_hp_a = v->noise_hp_a, metal_hp_a = v->metal_hp_a;
    metal_lp_a = (metal_lp_a * warm_q15) >> 15;
    int crush_hold = v->crush_hold, crush_count = v->crush_count;
    int choke_gain = v->choke_gain;
    int wet_send = v->wet_send;
    const short* sine_tab = TYMPAN_SINE;
    const short* drive_tab = TYMPAN_DRIVE;
    short* dl = v->dl;
    int master = ((26000 >> 8) * TYMPAN_DRIVE_COMP[drive_amt]) >> 7;
    {   // partial loudness compensation (v9), anchored: decay was
        // +11.5 dB RMS and age +8.8 dB over their travel, unmade-up.
        // About half the rate above the anchor, a quarter below
        // (peaks do not fall with decay, so boosting the shut end
        // at full rate would only clip). Defaults are unchanged.
        int comp = 32768
            - (v->comp_ddecay > 0 ? v->comp_ddecay * 200 : v->comp_ddecay * 100)  // v14.3 latched+frozen, see note-on
            - (dage > 0 ? dage * 155 : dage * 78);
        master = (master >> 2) * clampi(comp, 15000, 46000) >> 13;
    }
    master = (master >> 5) * choke_gain >> 10;
    master = (master * DRUM_TRIM_NUM) >> DRUM_TRIM_SHIFT;
    master = (master * DRIVE_MAKEUP_Q8[drv]) >> 8;  // B makeup, unity at 0
    master += ((master >> 5) * (v->accent_env >> 5) * 3) >> 8;  // accent ~+3 dB, 18 ms
    v->accent_env = (v->accent_env * 27330) >> 15;
    int held_mix = 0, held_metal = 0;
    int wet = wet_on ? v->wet_out : 0, wet_inc = 0, fb_sig = 0;
    int echo_on = age > (u32)tap, room_on = age > 1733u;   // block grain: a tap starts at most a block late, never on stale line
    int wet_live = wet_on && room_on;   // nothing can come back before the 39 ms tap: fresh hits (the peak blocks) pay no wet at all
    int dust_env = bg0 > ng0 ? bg0 : ng0;   // v12: real gains, not phantom
    if (mg0 > dust_env) dust_env = mg0;     // envelopes of silent components
    int last_env = 0;
    int steep_band = v->ace >= 2 || (int)(((1u << type) & 0xc0afc4u) != 0);  // keys 2,6-11,13,15,22,23
    int coil_b = v->coil_b, coil_a1 = v->coil_a1, coil_a2 = v->coil_a2, coil_lp = v->coil_lp;
    u32 xwidth = v->xwidth, xlen = v->xlen; int xaux = v->xaux;
    int prev_l = v->prev_l, prev_r = v->prev_r;
    // per-voice modes decided once a call, not a sample
    int voice_ace = (int)v->ace;
    int mode = v->xmode != 99u ? (int)v->xmode
             : type == 5 ? 1 : type == 7 ? 2 : type == 22 ? 3 : (type == 11 || type == 23) ? 4 : 0;
    u32 scrape_period = v->xmode != 99u ? (v->xperiod ? v->xperiod : 573u)
                      : type == 5 ? 441u : (voice_ace == 1 && type == 23) ? 353u : 573u;  // v12: clap bursts 10 ms apart
    // cost guard: the note-on block (interpreter/switch + every
    // component sounding) skips dust and crush for 1.45 ms
    int fresh_hit = (now->events & (u32)OP1F_VOICE_BEGINS) != 0;
    if (fresh_hit) crush_shift = 0;
    // v12: no crackle hiss on kick or the tonal tanks/bells/claves either
    int dust_on = !fresh_hit && dust_amt > 3 && dust_env > 200 &&
                  !((1u << type) & 0x1f5003u);  // keys 0,1,12,14,16,17,18,19,20
    u32 xmode = v->xmode;  // locals only in the sample loop
    // one gain mode a call, expired ramps/bursts become plain: the
    // sample loop pays one predictable test, not two chains (v10
    // strict dense was 2 blocks over before this)
    int gmode = xmode != 99u ? (int)xmode : mode ? mode + 10 : 0;
    if ((gmode == 1 || gmode == 2) && age >= xlen) gmode = 0;
    if (gmode == 11 && age >= 1323u) gmode = 0;
    if (gmode == 12 && age >= 90u) gmode = 0;
    if (gmode == 13 && age >= 8000u) gmode = 0;
    // v12: Ace shared-band voices and the 78 tambourine build over
    // ~4 ms instead of starting at full level (real rms peak 7-23 ms)
    if (xmode == 99u && age < 200u &&
        ((voice_ace == 1 && ((1u << type) & 0xa540u)) ||
         (voice_ace == 0 && type == 6))) gmode = 15;
    int scrape_on = (mode == 1 || mode == 3 || mode == 4 || mode == 5);
    int master2 = master >> 2; int* op = out;
    // v14.3: ONE master ramp across the block. Accent (-4.5% steps
    // at 689 Hz for 18 ms on every loud hit), choke (-22% steps),
    // CUT (x0.25 a block, an outright click despite its comment)
    // and live age/comp moves were all block staircases applied
    // constant within the block -- the space bug's closest sibling.
    // Constant master (still knobs, no accent/choke) is bit-exact.
    if (now->events & (u32)OP1F_VOICE_BEGINS) v->master_prev = master2;
    int master_acc = v->master_prev << 9, master_inc = (master2 - v->master_prev) << 3;
    int choke_acc = v->choke_prev << 9, choke_inc = (choke_gain - v->choke_prev) << 3;
    int choking = choke_gain < 32767 || v->choke_prev < 32767;
    int wet_peak = 0;
    int pan_gl = pan_l >= 32767 ? 32768 : pan_l;   // (mono*32768)>>15 == mono exact
    int pan_gr = pan_r >= 32767 ? 32768 : pan_r;
    int pulse_on = thump && xwidth >= 30000u;  // v11 kick / v12 tank pulse, ~10 ms
    // perf: specialised copies of the ONE sample loop below, generated by
    // gen_spec.py from the generic loop text with dispatch-proved invariants
    // substituted as constants. Do not hand-edit a copy: edit the generic
    // loop (the last else) and regenerate.
    if (fresh_hit==1 && steep_band==1 && wet_live==0 && dust_on==0 && scrape_on==0 && choking==0 && (coil_b?1:0)==0 && gmode==0 && crush_shift==0 && master_inc==0) {
    for (u32 k = 0; k < (u32)DSP; ++k) {
        bg_acc += bg_inc; ng_acc += ng_inc; mg_acc += mg_inc; cg_acc += cg_inc;
        
        int mix = 0;
        if (__builtin_expect(body_on,1)) {
            mix += (sine_near(sine_tab, body_phase) * (bg_acc >> 15)) >> 15;
            body_phase += body_step; body_step = (u32)((int)body_step + body_step_inc);
        }
        rng = rng * 1664525u + 1013904223u;
        int white = (int)(rng >> 16) - 32768;
        {                                                      // noise full rate: the 78's top is 9-10 kHz
            held_mix = 0;
            if (__builtin_expect(noise_on,1)) {
              if (0) {
                // coil in the collector load: RBJ bandpass (state in
                // the band fields) + one output pole. q14 coeffs,
                // RMS makeup folded into b0 at generation.
                int y = (coil_b * (white - noise_hp_lp2) - coil_a1 * noise_lp - coil_a2 * noise_lp2) >> 14;
                if (y > 60000) y = 60000; else if (y < -60000) y = -60000;
                noise_hp_lp2 = noise_hp_lp; noise_hp_lp = white;
                noise_lp2 = noise_lp; noise_lp = y;
                coil_lp += ((y - coil_lp) * noise_lp_a) >> 15;
                int band = coil_lp;
                int n_gain = ng_acc >> 15;
                if (__builtin_expect(0,0)==0) {}
                else if (0 == 1) n_gain = (n_gain * (age + k < xlen && scrape >= xwidth ? 5000 : 32767)) >> 15;
                else if (0 == 2) n_gain = (n_gain * clampi((int)xwidth + (int)(age + k) * xaux, 0, 32767)) >> 15;
                else if (0 == 3) { int b = scrape < xwidth ? 32767 - (int)scrape * xaux : (int)xlen;
                    if (scrape < 64u) b = (b * (int)scrape) >> 6;  // v12: clickless idiom, diode rise a burst
                    n_gain = (n_gain * (b < (int)xlen && scrape >= 64u ? (int)xlen : b)) >> 15; }
                held_mix += (band * n_gain) >> 10;
                held_mix += (band * (cg_acc >> 14)) >> 12;
              } else {
                noise_lp += ((white - noise_lp) * noise_lp_a) >> 15;
                noise_lp2 += ((noise_lp - noise_lp2) * noise_lp_a) >> 15;
                int band;
                if (1) {  // true 2x1-pole HP: subtracting a cascaded LP is only 6 dB/oct and leaked hiss to 1 kHz
                    noise_hp_lp += ((noise_lp2 - noise_hp_lp) * noise_hp_a) >> 15;
                    int h1 = noise_lp2 - noise_hp_lp;
                    noise_hp_lp2 += ((h1 - noise_hp_lp2) * noise_hp_a) >> 15;
                    band = h1 - noise_hp_lp2;
                } else {
                    noise_hp_lp += ((noise_lp2 - noise_hp_lp) * noise_hp_a) >> 15;
                    noise_hp_lp2 += ((noise_hp_lp - noise_hp_lp2) * noise_hp_a) >> 15;
                    band = noise_lp2 - noise_hp_lp2;
                }
                int n_gain = ng_acc >> 15;
                if (__builtin_expect(0,0)==0) {}
                else if (0 == 1) n_gain = (n_gain * (age + k < xlen && scrape >= xwidth ? 5000 : 32767)) >> 15;
                else if (0 == 2) n_gain = (n_gain * clampi((int)xwidth + (int)(age + k) * xaux, 0, 32767)) >> 15;
                else if (0 == 3) {
                    int b = scrape < xwidth ? 32767 - (int)scrape * xaux : (int)xlen;
                    n_gain = (n_gain * (b < (int)xlen ? (int)xlen : b)) >> 15;
                } else if (0 == 5) {  // quijada: tooth, silence, ghost
                    int b = scrape < xwidth ? 32767 - (int)scrape * 230
                          : (scrape >= 1500u && scrape < 1600u) ? 4600 - (int)(scrape - 1500u) * 40 : 0;
                    n_gain = (n_gain * (b < 0 ? 0 : b)) >> 15;
                } else if (0 == 11) n_gain = (n_gain * (age + k < 1323u && scrape >= 120u ? 4000 : 32767)) >> 15;
                else if (0 == 12 && age + k < 90u) n_gain = (n_gain * (int)((age + k) * 360u)) >> 15;
                else if (0 == 13 && age + k < 8000u) n_gain = (n_gain * (int)((age + k) * 4u + 800u)) >> 15;
                else if (0 == 15) { int r = (int)(age + k) * 180; n_gain = (n_gain * (r > 32767 ? 32767 : r)) >> 15; }
                else if (0 == 14) n_gain = (n_gain * (scrape < 260u ? 32767 - (int)scrape * 108 : 900)) >> 15;
                if (1) {
                    held_mix += (band * n_gain) >> 10;   // makeup for the narrow band
                    held_mix += (band * (cg_acc >> 14)) >> 12;
                } else {
                    held_mix += (band * n_gain) >> 12;
                    held_mix += (band * (cg_acc >> 14)) >> 14;   // click through the voice's own band
                }
              }
            }
            if (__builtin_expect(metal_on,0)==0) held_metal = 0;
            if (__builtin_expect(metal_on,0) && !(k & 1u)) {      // metal at half rate
                int sq = 0;
                if (metal_osc == 2) {          // cowbell/agogo: ringing sines, not squares
                    sq = voice_ace == 1 ? (sine_near(sine_tab, mph[0]) * 3 + sine_near(sine_tab, mph[1]) * 5) >> 3
                                   : (sine_near(sine_tab, mph[0]) + sine_near(sine_tab, mph[1])) >> 1;  // Ace L:H 0.6:1.0
                    mph[0] += msteps[0] << 1; mph[1] += msteps[1] << 1;
                } else {
                    sq += (mph[0] & 0x80000000u) ? 9000 : -9000; mph[0] += msteps[0] << 1;
                    sq += (mph[1] & 0x80000000u) ? 9000 : -9000; mph[1] += msteps[1] << 1;
                    sq += (mph[2] & 0x80000000u) ? 9000 : -9000; mph[2] += msteps[2] << 1;
                    sq += (mph[3] & 0x80000000u) ? 9000 : -9000; mph[3] += msteps[3] << 1;
                }
                metal_hp_lp += ((sq - metal_hp_lp) * metal_hp_a) >> 15;
                metal_hp_lp2 += ((metal_hp_lp - metal_hp_lp2) * metal_hp_a) >> 15;
                metal_lp += (((sq - metal_hp_lp2) - metal_lp) * metal_lp_a) >> 15;
                metal_lp2 += ((metal_lp - metal_lp2) * metal_lp_a) >> 15;
                held_metal = (((metal_lp2 * 3) >> 2) * (mg_acc >> 15)) >> 15;   // makeup for the metal lowpass
            }
            held_mix += held_metal;
        }
        mix += held_mix;
        if (__builtin_expect(thump!=0,0)) { mix += thump; thump = pulse_on ? (thump * (int)xwidth) >> 15 : thump - (thump >> 4); }  // kick pulse / rim tick
        if (0) {                                    // age: crackle, hiss, gated by the hit
            int crackle = (((rng >> 8) & 255u) < (u32)(dust_amt >> 2)) ? (white >> 1) : 0;  // v14.3: trigger bits apart from white -- crackle was 100% negative polarity, a DC thump under the dust
            mix += ((crackle >> (9 - (dust_amt >> 4))) * dust_env) >> 13;
            mix += ((white >> (14 - (dust_amt >> 4))) * dust_env) >> 13;
        }
        int driven = drive_eval(drive_tab, clamp16(mix + drive_bias), gain_q8) - drive_bias_out;  // v12: interpolated, all voices
        tone_lp += ((driven - tone_lp) * tone_a) >> 15;
        tone_lp2 += ((tone_lp - tone_lp2) * tone_a) >> 15;
        int dry = (tone_lp2 * (master_acc >> 9)) >> 13;
        if (__builtin_expect(0!=0,1)) {
            // v14.3: the two samples are averaged before the hold.
            // Unfiltered sample-and-hold switched in at crush 32 and
            // hats got BRIGHTER in one age unit (Maestro open HF>14k
            // 0.1% -> 13.2%) -- the space decimation bug at a smaller
            // dose. Hold 1 (every anchor) is exact.
            dry = (dry >> 0) << 0;
        }
        // v14.2 space. The old wet ran at an eighth rate (one
        // unfiltered delay sample every 8, linearly ramped) and its
        // output restarted from 0 every 64-sample block: the
        // block-rate chop put a fixed 689 Hz harmonic series on every
        // kit (93% of the CR-78 clave's wet energy), and decimating
        // hats/metal with no anti-alias filter folded the 4-11 kHz
        // cluster down to fixed 177/437/1088 Hz rings -- Alex's
        // "nasty ringing in the higher registers", a bug, not voicing.
        // Full-rate wet was measured first and broke the budget
        // (strict MP-7 peak 41,119/40,000), so the taps run at half
        // rate, 22.05 kHz: above everything the tone poles let the
        // dry contain in any amount, so nothing folds into the wet
        // band, and the output is interpolated and carried across
        // blocks in the voice state, never chopped. Echo through a
        // ~2.3 kHz pole (the old 9000 at an eighth rate had collapsed
        // to ~280 Hz), the 39 ms room tap through ~2.9 kHz so it
        // stays a dark slap, feedback from the filtered echo so each
        // repeat darkens. The line is written even when space is
        // shut, so turning space up mid-tail echoes this hit, not
        // stale samples from a previous voice.
        if (0) {
            if (!(k & 1u)) {
                int ech = echo_on ? dl[(dl_at - (u32)tap) & (u32)(DL_LINE - 1)] : 0;
                int room = dl[(dl_at - 1733u) & (u32)(DL_LINE - 1)];
                echo_lp += ((ech - echo_lp) * 15800) >> 15;
                room_lp += ((room - room_lp) * 18400) >> 15;
                int wt = (echo_lp * echo_wet + room_lp * room_wet) >> 15;
                int wa = wt < 0 ? -wt : wt; if (wa > wet_peak) wet_peak = wa;
                wet_inc = (wt - wet) >> 1;
                fb_sig = (echo_lp * echo_fb) >> 15;
            }
            wet += wet_inc;
        }
        // v14.3: choke/CUT fade the WET too, on the same ramp (a
        // closed hat used to leave the open hat's echo at full level,
        // knob choke did not choke the space, CUT deleted it hard)
        int mono = dry + wet;  // soft limit: extremes saturate, never clip
        if (__builtin_expect(mono > 26000,0)) mono = 26000 + ((mono - 26000) >> 2);
        if (__builtin_expect(mono < -26000,0)) mono = -26000 + ((mono + 26000) >> 2);
        mono = clamp16(mono);
        int ol = (mono * pan_gl) >> 15;
        int orr = (mono * pan_gr) >> 15;
        // 44.1 kHz DSP to the unit's 88.2 kHz: linear interpolation
        *op++ = ((prev_l + ol) >> 1) << 16;
        *op++ = ((prev_r + orr) >> 1) << 16;
        *op++ = ol << 16;
        *op++ = orr << 16;
        prev_l = ol; prev_r = orr;
    }
    }
    else if (fresh_hit==1 && wet_live==0 && dust_on==0 && choking==0 && crush_shift==0 && master_inc==0) {
    for (u32 k = 0; k < (u32)DSP; ++k) {
        bg_acc += bg_inc; ng_acc += ng_inc; mg_acc += mg_inc; cg_acc += cg_inc;
        
        int mix = 0;
        if (__builtin_expect(body_on,1)) {
            mix += (sine_near(sine_tab, body_phase) * (bg_acc >> 15)) >> 15;
            body_phase += body_step; body_step = (u32)((int)body_step + body_step_inc);
        }
        rng = rng * 1664525u + 1013904223u;
        if (__builtin_expect(scrape_on,0) && __builtin_expect(++scrape >= scrape_period,0)) scrape = 0;
        int white = (int)(rng >> 16) - 32768;
        {                                                      // noise full rate: the 78's top is 9-10 kHz
            held_mix = 0;
            if (__builtin_expect(noise_on,1)) {
              if (__builtin_expect(coil_b!=0,0)) {
                // coil in the collector load: RBJ bandpass (state in
                // the band fields) + one output pole. q14 coeffs,
                // RMS makeup folded into b0 at generation.
                int y = (coil_b * (white - noise_hp_lp2) - coil_a1 * noise_lp - coil_a2 * noise_lp2) >> 14;
                if (y > 60000) y = 60000; else if (y < -60000) y = -60000;
                noise_hp_lp2 = noise_hp_lp; noise_hp_lp = white;
                noise_lp2 = noise_lp; noise_lp = y;
                coil_lp += ((y - coil_lp) * noise_lp_a) >> 15;
                int band = coil_lp;
                int n_gain = ng_acc >> 15;
                if (__builtin_expect(gmode,0)==0) {}
                else if (gmode == 1) n_gain = (n_gain * (age + k < xlen && scrape >= xwidth ? 5000 : 32767)) >> 15;
                else if (gmode == 2) n_gain = (n_gain * clampi((int)xwidth + (int)(age + k) * xaux, 0, 32767)) >> 15;
                else if (gmode == 3) { int b = scrape < xwidth ? 32767 - (int)scrape * xaux : (int)xlen;
                    if (scrape < 64u) b = (b * (int)scrape) >> 6;  // v12: clickless idiom, diode rise a burst
                    n_gain = (n_gain * (b < (int)xlen && scrape >= 64u ? (int)xlen : b)) >> 15; }
                held_mix += (band * n_gain) >> 10;
                held_mix += (band * (cg_acc >> 14)) >> 12;
              } else {
                noise_lp += ((white - noise_lp) * noise_lp_a) >> 15;
                noise_lp2 += ((noise_lp - noise_lp2) * noise_lp_a) >> 15;
                int band;
                if (__builtin_expect(steep_band,1)) {  // true 2x1-pole HP: subtracting a cascaded LP is only 6 dB/oct and leaked hiss to 1 kHz
                    noise_hp_lp += ((noise_lp2 - noise_hp_lp) * noise_hp_a) >> 15;
                    int h1 = noise_lp2 - noise_hp_lp;
                    noise_hp_lp2 += ((h1 - noise_hp_lp2) * noise_hp_a) >> 15;
                    band = h1 - noise_hp_lp2;
                } else {
                    noise_hp_lp += ((noise_lp2 - noise_hp_lp) * noise_hp_a) >> 15;
                    noise_hp_lp2 += ((noise_hp_lp - noise_hp_lp2) * noise_hp_a) >> 15;
                    band = noise_lp2 - noise_hp_lp2;
                }
                int n_gain = ng_acc >> 15;
                if (__builtin_expect(gmode,0)==0) {}
                else if (gmode == 1) n_gain = (n_gain * (age + k < xlen && scrape >= xwidth ? 5000 : 32767)) >> 15;
                else if (gmode == 2) n_gain = (n_gain * clampi((int)xwidth + (int)(age + k) * xaux, 0, 32767)) >> 15;
                else if (gmode == 3) {
                    int b = scrape < xwidth ? 32767 - (int)scrape * xaux : (int)xlen;
                    n_gain = (n_gain * (b < (int)xlen ? (int)xlen : b)) >> 15;
                } else if (gmode == 5) {  // quijada: tooth, silence, ghost
                    int b = scrape < xwidth ? 32767 - (int)scrape * 230
                          : (scrape >= 1500u && scrape < 1600u) ? 4600 - (int)(scrape - 1500u) * 40 : 0;
                    n_gain = (n_gain * (b < 0 ? 0 : b)) >> 15;
                } else if (gmode == 11) n_gain = (n_gain * (age + k < 1323u && scrape >= 120u ? 4000 : 32767)) >> 15;
                else if (gmode == 12 && age + k < 90u) n_gain = (n_gain * (int)((age + k) * 360u)) >> 15;
                else if (gmode == 13 && age + k < 8000u) n_gain = (n_gain * (int)((age + k) * 4u + 800u)) >> 15;
                else if (gmode == 15) { int r = (int)(age + k) * 180; n_gain = (n_gain * (r > 32767 ? 32767 : r)) >> 15; }
                else if (gmode == 14) n_gain = (n_gain * (scrape < 260u ? 32767 - (int)scrape * 108 : 900)) >> 15;
                if (__builtin_expect(steep_band,1)) {
                    held_mix += (band * n_gain) >> 10;   // makeup for the narrow band
                    held_mix += (band * (cg_acc >> 14)) >> 12;
                } else {
                    held_mix += (band * n_gain) >> 12;
                    held_mix += (band * (cg_acc >> 14)) >> 14;   // click through the voice's own band
                }
              }
            }
            if (__builtin_expect(metal_on,0)==0) held_metal = 0;
            if (__builtin_expect(metal_on,0) && !(k & 1u)) {      // metal at half rate
                int sq = 0;
                if (metal_osc == 2) {          // cowbell/agogo: ringing sines, not squares
                    sq = voice_ace == 1 ? (sine_near(sine_tab, mph[0]) * 3 + sine_near(sine_tab, mph[1]) * 5) >> 3
                                   : (sine_near(sine_tab, mph[0]) + sine_near(sine_tab, mph[1])) >> 1;  // Ace L:H 0.6:1.0
                    mph[0] += msteps[0] << 1; mph[1] += msteps[1] << 1;
                } else {
                    sq += (mph[0] & 0x80000000u) ? 9000 : -9000; mph[0] += msteps[0] << 1;
                    sq += (mph[1] & 0x80000000u) ? 9000 : -9000; mph[1] += msteps[1] << 1;
                    sq += (mph[2] & 0x80000000u) ? 9000 : -9000; mph[2] += msteps[2] << 1;
                    sq += (mph[3] & 0x80000000u) ? 9000 : -9000; mph[3] += msteps[3] << 1;
                }
                metal_hp_lp += ((sq - metal_hp_lp) * metal_hp_a) >> 15;
                metal_hp_lp2 += ((metal_hp_lp - metal_hp_lp2) * metal_hp_a) >> 15;
                metal_lp += (((sq - metal_hp_lp2) - metal_lp) * metal_lp_a) >> 15;
                metal_lp2 += ((metal_lp - metal_lp2) * metal_lp_a) >> 15;
                held_metal = (((metal_lp2 * 3) >> 2) * (mg_acc >> 15)) >> 15;   // makeup for the metal lowpass
            }
            held_mix += held_metal;
        }
        mix += held_mix;
        if (__builtin_expect(thump!=0,0)) { mix += thump; thump = pulse_on ? (thump * (int)xwidth) >> 15 : thump - (thump >> 4); }  // kick pulse / rim tick
        if (0) {                                    // age: crackle, hiss, gated by the hit
            int crackle = (((rng >> 8) & 255u) < (u32)(dust_amt >> 2)) ? (white >> 1) : 0;  // v14.3: trigger bits apart from white -- crackle was 100% negative polarity, a DC thump under the dust
            mix += ((crackle >> (9 - (dust_amt >> 4))) * dust_env) >> 13;
            mix += ((white >> (14 - (dust_amt >> 4))) * dust_env) >> 13;
        }
        int driven = drive_eval(drive_tab, clamp16(mix + drive_bias), gain_q8) - drive_bias_out;  // v12: interpolated, all voices
        tone_lp += ((driven - tone_lp) * tone_a) >> 15;
        tone_lp2 += ((tone_lp - tone_lp2) * tone_a) >> 15;
        int dry = (tone_lp2 * (master_acc >> 9)) >> 13;
        if (__builtin_expect(0!=0,1)) {
            // v14.3: the two samples are averaged before the hold.
            // Unfiltered sample-and-hold switched in at crush 32 and
            // hats got BRIGHTER in one age unit (Maestro open HF>14k
            // 0.1% -> 13.2%) -- the space decimation bug at a smaller
            // dose. Hold 1 (every anchor) is exact.
            dry = (dry >> 0) << 0;
        }
        // v14.2 space. The old wet ran at an eighth rate (one
        // unfiltered delay sample every 8, linearly ramped) and its
        // output restarted from 0 every 64-sample block: the
        // block-rate chop put a fixed 689 Hz harmonic series on every
        // kit (93% of the CR-78 clave's wet energy), and decimating
        // hats/metal with no anti-alias filter folded the 4-11 kHz
        // cluster down to fixed 177/437/1088 Hz rings -- Alex's
        // "nasty ringing in the higher registers", a bug, not voicing.
        // Full-rate wet was measured first and broke the budget
        // (strict MP-7 peak 41,119/40,000), so the taps run at half
        // rate, 22.05 kHz: above everything the tone poles let the
        // dry contain in any amount, so nothing folds into the wet
        // band, and the output is interpolated and carried across
        // blocks in the voice state, never chopped. Echo through a
        // ~2.3 kHz pole (the old 9000 at an eighth rate had collapsed
        // to ~280 Hz), the 39 ms room tap through ~2.9 kHz so it
        // stays a dark slap, feedback from the filtered echo so each
        // repeat darkens. The line is written even when space is
        // shut, so turning space up mid-tail echoes this hit, not
        // stale samples from a previous voice.
        if (0) {
            if (!(k & 1u)) {
                int ech = echo_on ? dl[(dl_at - (u32)tap) & (u32)(DL_LINE - 1)] : 0;
                int room = dl[(dl_at - 1733u) & (u32)(DL_LINE - 1)];
                echo_lp += ((ech - echo_lp) * 15800) >> 15;
                room_lp += ((room - room_lp) * 18400) >> 15;
                int wt = (echo_lp * echo_wet + room_lp * room_wet) >> 15;
                int wa = wt < 0 ? -wt : wt; if (wa > wet_peak) wet_peak = wa;
                wet_inc = (wt - wet) >> 1;
                fb_sig = (echo_lp * echo_fb) >> 15;
            }
            wet += wet_inc;
        }
        // v14.3: choke/CUT fade the WET too, on the same ramp (a
        // closed hat used to leave the open hat's echo at full level,
        // knob choke did not choke the space, CUT deleted it hard)
        int mono = dry + wet;  // soft limit: extremes saturate, never clip
        if (__builtin_expect(mono > 26000,0)) mono = 26000 + ((mono - 26000) >> 2);
        if (__builtin_expect(mono < -26000,0)) mono = -26000 + ((mono + 26000) >> 2);
        mono = clamp16(mono);
        int ol = (mono * pan_gl) >> 15;
        int orr = (mono * pan_gr) >> 15;
        // 44.1 kHz DSP to the unit's 88.2 kHz: linear interpolation
        *op++ = ((prev_l + ol) >> 1) << 16;
        *op++ = ((prev_r + orr) >> 1) << 16;
        *op++ = ol << 16;
        *op++ = orr << 16;
        prev_l = ol; prev_r = orr;
    }
    }
    else if (fresh_hit==0 && steep_band==1 && wet_live==1 && scrape_on==0 && choking==0 && (coil_b?1:0)==0 && gmode==0) {
    for (u32 k = 0; k < (u32)DSP; ++k) {
        bg_acc += bg_inc; ng_acc += ng_inc; mg_acc += mg_inc; cg_acc += cg_inc;
        master_acc += master_inc;
        int mix = 0;
        if (__builtin_expect(body_on,1)) {
            mix += (sine_near(sine_tab, body_phase) * (bg_acc >> 15)) >> 15;
            body_phase += body_step; body_step = (u32)((int)body_step + body_step_inc);
        }
        rng = rng * 1664525u + 1013904223u;
        int white = (int)(rng >> 16) - 32768;
        {                                                      // noise full rate: the 78's top is 9-10 kHz
            held_mix = 0;
            if (__builtin_expect(noise_on,1)) {
              if (0) {
                // coil in the collector load: RBJ bandpass (state in
                // the band fields) + one output pole. q14 coeffs,
                // RMS makeup folded into b0 at generation.
                int y = (coil_b * (white - noise_hp_lp2) - coil_a1 * noise_lp - coil_a2 * noise_lp2) >> 14;
                if (y > 60000) y = 60000; else if (y < -60000) y = -60000;
                noise_hp_lp2 = noise_hp_lp; noise_hp_lp = white;
                noise_lp2 = noise_lp; noise_lp = y;
                coil_lp += ((y - coil_lp) * noise_lp_a) >> 15;
                int band = coil_lp;
                int n_gain = ng_acc >> 15;
                if (__builtin_expect(0,0)==0) {}
                else if (0 == 1) n_gain = (n_gain * (age + k < xlen && scrape >= xwidth ? 5000 : 32767)) >> 15;
                else if (0 == 2) n_gain = (n_gain * clampi((int)xwidth + (int)(age + k) * xaux, 0, 32767)) >> 15;
                else if (0 == 3) { int b = scrape < xwidth ? 32767 - (int)scrape * xaux : (int)xlen;
                    if (scrape < 64u) b = (b * (int)scrape) >> 6;  // v12: clickless idiom, diode rise a burst
                    n_gain = (n_gain * (b < (int)xlen && scrape >= 64u ? (int)xlen : b)) >> 15; }
                held_mix += (band * n_gain) >> 10;
                held_mix += (band * (cg_acc >> 14)) >> 12;
              } else {
                noise_lp += ((white - noise_lp) * noise_lp_a) >> 15;
                noise_lp2 += ((noise_lp - noise_lp2) * noise_lp_a) >> 15;
                int band;
                if (1) {  // true 2x1-pole HP: subtracting a cascaded LP is only 6 dB/oct and leaked hiss to 1 kHz
                    noise_hp_lp += ((noise_lp2 - noise_hp_lp) * noise_hp_a) >> 15;
                    int h1 = noise_lp2 - noise_hp_lp;
                    noise_hp_lp2 += ((h1 - noise_hp_lp2) * noise_hp_a) >> 15;
                    band = h1 - noise_hp_lp2;
                } else {
                    noise_hp_lp += ((noise_lp2 - noise_hp_lp) * noise_hp_a) >> 15;
                    noise_hp_lp2 += ((noise_hp_lp - noise_hp_lp2) * noise_hp_a) >> 15;
                    band = noise_lp2 - noise_hp_lp2;
                }
                int n_gain = ng_acc >> 15;
                if (__builtin_expect(0,0)==0) {}
                else if (0 == 1) n_gain = (n_gain * (age + k < xlen && scrape >= xwidth ? 5000 : 32767)) >> 15;
                else if (0 == 2) n_gain = (n_gain * clampi((int)xwidth + (int)(age + k) * xaux, 0, 32767)) >> 15;
                else if (0 == 3) {
                    int b = scrape < xwidth ? 32767 - (int)scrape * xaux : (int)xlen;
                    n_gain = (n_gain * (b < (int)xlen ? (int)xlen : b)) >> 15;
                } else if (0 == 5) {  // quijada: tooth, silence, ghost
                    int b = scrape < xwidth ? 32767 - (int)scrape * 230
                          : (scrape >= 1500u && scrape < 1600u) ? 4600 - (int)(scrape - 1500u) * 40 : 0;
                    n_gain = (n_gain * (b < 0 ? 0 : b)) >> 15;
                } else if (0 == 11) n_gain = (n_gain * (age + k < 1323u && scrape >= 120u ? 4000 : 32767)) >> 15;
                else if (0 == 12 && age + k < 90u) n_gain = (n_gain * (int)((age + k) * 360u)) >> 15;
                else if (0 == 13 && age + k < 8000u) n_gain = (n_gain * (int)((age + k) * 4u + 800u)) >> 15;
                else if (0 == 15) { int r = (int)(age + k) * 180; n_gain = (n_gain * (r > 32767 ? 32767 : r)) >> 15; }
                else if (0 == 14) n_gain = (n_gain * (scrape < 260u ? 32767 - (int)scrape * 108 : 900)) >> 15;
                if (1) {
                    held_mix += (band * n_gain) >> 10;   // makeup for the narrow band
                    held_mix += (band * (cg_acc >> 14)) >> 12;
                } else {
                    held_mix += (band * n_gain) >> 12;
                    held_mix += (band * (cg_acc >> 14)) >> 14;   // click through the voice's own band
                }
              }
            }
            if (__builtin_expect(metal_on,0)==0) held_metal = 0;
            if (__builtin_expect(metal_on,0) && !(k & 1u)) {      // metal at half rate
                int sq = 0;
                if (metal_osc == 2) {          // cowbell/agogo: ringing sines, not squares
                    sq = voice_ace == 1 ? (sine_near(sine_tab, mph[0]) * 3 + sine_near(sine_tab, mph[1]) * 5) >> 3
                                   : (sine_near(sine_tab, mph[0]) + sine_near(sine_tab, mph[1])) >> 1;  // Ace L:H 0.6:1.0
                    mph[0] += msteps[0] << 1; mph[1] += msteps[1] << 1;
                } else {
                    sq += (mph[0] & 0x80000000u) ? 9000 : -9000; mph[0] += msteps[0] << 1;
                    sq += (mph[1] & 0x80000000u) ? 9000 : -9000; mph[1] += msteps[1] << 1;
                    sq += (mph[2] & 0x80000000u) ? 9000 : -9000; mph[2] += msteps[2] << 1;
                    sq += (mph[3] & 0x80000000u) ? 9000 : -9000; mph[3] += msteps[3] << 1;
                }
                metal_hp_lp += ((sq - metal_hp_lp) * metal_hp_a) >> 15;
                metal_hp_lp2 += ((metal_hp_lp - metal_hp_lp2) * metal_hp_a) >> 15;
                metal_lp += (((sq - metal_hp_lp2) - metal_lp) * metal_lp_a) >> 15;
                metal_lp2 += ((metal_lp - metal_lp2) * metal_lp_a) >> 15;
                held_metal = (((metal_lp2 * 3) >> 2) * (mg_acc >> 15)) >> 15;   // makeup for the metal lowpass
            }
            held_mix += held_metal;
        }
        mix += held_mix;
        if (__builtin_expect(thump!=0,0)) { mix += thump; thump = pulse_on ? (thump * (int)xwidth) >> 15 : thump - (thump >> 4); }  // kick pulse / rim tick
        if (__builtin_expect(dust_on,0)) {                                    // age: crackle, hiss, gated by the hit
            int crackle = (((rng >> 8) & 255u) < (u32)(dust_amt >> 2)) ? (white >> 1) : 0;  // v14.3: trigger bits apart from white -- crackle was 100% negative polarity, a DC thump under the dust
            mix += ((crackle >> (9 - (dust_amt >> 4))) * dust_env) >> 13;
            mix += ((white >> (14 - (dust_amt >> 4))) * dust_env) >> 13;
        }
        int driven = drive_eval(drive_tab, clamp16(mix + drive_bias), gain_q8) - drive_bias_out;  // v12: interpolated, all voices
        tone_lp += ((driven - tone_lp) * tone_a) >> 15;
        tone_lp2 += ((tone_lp - tone_lp2) * tone_a) >> 15;
        int dry = (tone_lp2 * (master_acc >> 9)) >> 13;
        if (__builtin_expect(crush_shift!=0,1)) {
            // v14.3: the two samples are averaged before the hold.
            // Unfiltered sample-and-hold switched in at crush 32 and
            // hats got BRIGHTER in one age unit (Maestro open HF>14k
            // 0.1% -> 13.2%) -- the space decimation bug at a smaller
            // dose. Hold 1 (every anchor) is exact.
            dry = (dry >> crush_shift) << crush_shift;
        }
        // v14.2 space. The old wet ran at an eighth rate (one
        // unfiltered delay sample every 8, linearly ramped) and its
        // output restarted from 0 every 64-sample block: the
        // block-rate chop put a fixed 689 Hz harmonic series on every
        // kit (93% of the CR-78 clave's wet energy), and decimating
        // hats/metal with no anti-alias filter folded the 4-11 kHz
        // cluster down to fixed 177/437/1088 Hz rings -- Alex's
        // "nasty ringing in the higher registers", a bug, not voicing.
        // Full-rate wet was measured first and broke the budget
        // (strict MP-7 peak 41,119/40,000), so the taps run at half
        // rate, 22.05 kHz: above everything the tone poles let the
        // dry contain in any amount, so nothing folds into the wet
        // band, and the output is interpolated and carried across
        // blocks in the voice state, never chopped. Echo through a
        // ~2.3 kHz pole (the old 9000 at an eighth rate had collapsed
        // to ~280 Hz), the 39 ms room tap through ~2.9 kHz so it
        // stays a dark slap, feedback from the filtered echo so each
        // repeat darkens. The line is written even when space is
        // shut, so turning space up mid-tail echoes this hit, not
        // stale samples from a previous voice.
        if (1) {
            if (!(k & 1u)) {
                int ech = echo_on ? dl[(dl_at - (u32)tap) & (u32)(DL_LINE - 1)] : 0;
                int room = dl[(dl_at - 1733u) & (u32)(DL_LINE - 1)];
                echo_lp += ((ech - echo_lp) * 15800) >> 15;
                room_lp += ((room - room_lp) * 18400) >> 15;
                int wt = (echo_lp * echo_wet + room_lp * room_wet) >> 15;
                int wa = wt < 0 ? -wt : wt; if (wa > wet_peak) wet_peak = wa;
                wet_inc = (wt - wet) >> 1;
                fb_sig = (echo_lp * echo_fb) >> 15;
            }
            wet += wet_inc;
        }
        // v14.3: choke/CUT fade the WET too, on the same ramp (a
        // closed hat used to leave the open hat's echo at full level,
        // knob choke did not choke the space, CUT deleted it hard)
        int mono = dry + wet;  // soft limit: extremes saturate, never clip
        if (__builtin_expect(mono > 26000,0)) mono = 26000 + ((mono - 26000) >> 2);
        if (__builtin_expect(mono < -26000,0)) mono = -26000 + ((mono + 26000) >> 2);
        mono = clamp16(mono);
        int ol = (mono * pan_gl) >> 15;
        int orr = (mono * pan_gr) >> 15;
        // 44.1 kHz DSP to the unit's 88.2 kHz: linear interpolation
        *op++ = ((prev_l + ol) >> 1) << 16;
        *op++ = ((prev_r + orr) >> 1) << 16;
        *op++ = ol << 16;
        *op++ = orr << 16;
        prev_l = ol; prev_r = orr;
    }
    }
    else if (fresh_hit==0 && steep_band==1 && wet_live==0 && scrape_on==0 && choking==0 && (coil_b?1:0)==0 && gmode==0) {
    for (u32 k = 0; k < (u32)DSP; ++k) {
        bg_acc += bg_inc; ng_acc += ng_inc; mg_acc += mg_inc; cg_acc += cg_inc;
        master_acc += master_inc;
        int mix = 0;
        if (__builtin_expect(body_on,1)) {
            mix += (sine_near(sine_tab, body_phase) * (bg_acc >> 15)) >> 15;
            body_phase += body_step; body_step = (u32)((int)body_step + body_step_inc);
        }
        rng = rng * 1664525u + 1013904223u;
        int white = (int)(rng >> 16) - 32768;
        {                                                      // noise full rate: the 78's top is 9-10 kHz
            held_mix = 0;
            if (__builtin_expect(noise_on,1)) {
              if (0) {
                // coil in the collector load: RBJ bandpass (state in
                // the band fields) + one output pole. q14 coeffs,
                // RMS makeup folded into b0 at generation.
                int y = (coil_b * (white - noise_hp_lp2) - coil_a1 * noise_lp - coil_a2 * noise_lp2) >> 14;
                if (y > 60000) y = 60000; else if (y < -60000) y = -60000;
                noise_hp_lp2 = noise_hp_lp; noise_hp_lp = white;
                noise_lp2 = noise_lp; noise_lp = y;
                coil_lp += ((y - coil_lp) * noise_lp_a) >> 15;
                int band = coil_lp;
                int n_gain = ng_acc >> 15;
                if (__builtin_expect(0,0)==0) {}
                else if (0 == 1) n_gain = (n_gain * (age + k < xlen && scrape >= xwidth ? 5000 : 32767)) >> 15;
                else if (0 == 2) n_gain = (n_gain * clampi((int)xwidth + (int)(age + k) * xaux, 0, 32767)) >> 15;
                else if (0 == 3) { int b = scrape < xwidth ? 32767 - (int)scrape * xaux : (int)xlen;
                    if (scrape < 64u) b = (b * (int)scrape) >> 6;  // v12: clickless idiom, diode rise a burst
                    n_gain = (n_gain * (b < (int)xlen && scrape >= 64u ? (int)xlen : b)) >> 15; }
                held_mix += (band * n_gain) >> 10;
                held_mix += (band * (cg_acc >> 14)) >> 12;
              } else {
                noise_lp += ((white - noise_lp) * noise_lp_a) >> 15;
                noise_lp2 += ((noise_lp - noise_lp2) * noise_lp_a) >> 15;
                int band;
                if (1) {  // true 2x1-pole HP: subtracting a cascaded LP is only 6 dB/oct and leaked hiss to 1 kHz
                    noise_hp_lp += ((noise_lp2 - noise_hp_lp) * noise_hp_a) >> 15;
                    int h1 = noise_lp2 - noise_hp_lp;
                    noise_hp_lp2 += ((h1 - noise_hp_lp2) * noise_hp_a) >> 15;
                    band = h1 - noise_hp_lp2;
                } else {
                    noise_hp_lp += ((noise_lp2 - noise_hp_lp) * noise_hp_a) >> 15;
                    noise_hp_lp2 += ((noise_hp_lp - noise_hp_lp2) * noise_hp_a) >> 15;
                    band = noise_lp2 - noise_hp_lp2;
                }
                int n_gain = ng_acc >> 15;
                if (__builtin_expect(0,0)==0) {}
                else if (0 == 1) n_gain = (n_gain * (age + k < xlen && scrape >= xwidth ? 5000 : 32767)) >> 15;
                else if (0 == 2) n_gain = (n_gain * clampi((int)xwidth + (int)(age + k) * xaux, 0, 32767)) >> 15;
                else if (0 == 3) {
                    int b = scrape < xwidth ? 32767 - (int)scrape * xaux : (int)xlen;
                    n_gain = (n_gain * (b < (int)xlen ? (int)xlen : b)) >> 15;
                } else if (0 == 5) {  // quijada: tooth, silence, ghost
                    int b = scrape < xwidth ? 32767 - (int)scrape * 230
                          : (scrape >= 1500u && scrape < 1600u) ? 4600 - (int)(scrape - 1500u) * 40 : 0;
                    n_gain = (n_gain * (b < 0 ? 0 : b)) >> 15;
                } else if (0 == 11) n_gain = (n_gain * (age + k < 1323u && scrape >= 120u ? 4000 : 32767)) >> 15;
                else if (0 == 12 && age + k < 90u) n_gain = (n_gain * (int)((age + k) * 360u)) >> 15;
                else if (0 == 13 && age + k < 8000u) n_gain = (n_gain * (int)((age + k) * 4u + 800u)) >> 15;
                else if (0 == 15) { int r = (int)(age + k) * 180; n_gain = (n_gain * (r > 32767 ? 32767 : r)) >> 15; }
                else if (0 == 14) n_gain = (n_gain * (scrape < 260u ? 32767 - (int)scrape * 108 : 900)) >> 15;
                if (1) {
                    held_mix += (band * n_gain) >> 10;   // makeup for the narrow band
                    held_mix += (band * (cg_acc >> 14)) >> 12;
                } else {
                    held_mix += (band * n_gain) >> 12;
                    held_mix += (band * (cg_acc >> 14)) >> 14;   // click through the voice's own band
                }
              }
            }
            if (__builtin_expect(metal_on,0)==0) held_metal = 0;
            if (__builtin_expect(metal_on,0) && !(k & 1u)) {      // metal at half rate
                int sq = 0;
                if (metal_osc == 2) {          // cowbell/agogo: ringing sines, not squares
                    sq = voice_ace == 1 ? (sine_near(sine_tab, mph[0]) * 3 + sine_near(sine_tab, mph[1]) * 5) >> 3
                                   : (sine_near(sine_tab, mph[0]) + sine_near(sine_tab, mph[1])) >> 1;  // Ace L:H 0.6:1.0
                    mph[0] += msteps[0] << 1; mph[1] += msteps[1] << 1;
                } else {
                    sq += (mph[0] & 0x80000000u) ? 9000 : -9000; mph[0] += msteps[0] << 1;
                    sq += (mph[1] & 0x80000000u) ? 9000 : -9000; mph[1] += msteps[1] << 1;
                    sq += (mph[2] & 0x80000000u) ? 9000 : -9000; mph[2] += msteps[2] << 1;
                    sq += (mph[3] & 0x80000000u) ? 9000 : -9000; mph[3] += msteps[3] << 1;
                }
                metal_hp_lp += ((sq - metal_hp_lp) * metal_hp_a) >> 15;
                metal_hp_lp2 += ((metal_hp_lp - metal_hp_lp2) * metal_hp_a) >> 15;
                metal_lp += (((sq - metal_hp_lp2) - metal_lp) * metal_lp_a) >> 15;
                metal_lp2 += ((metal_lp - metal_lp2) * metal_lp_a) >> 15;
                held_metal = (((metal_lp2 * 3) >> 2) * (mg_acc >> 15)) >> 15;   // makeup for the metal lowpass
            }
            held_mix += held_metal;
        }
        mix += held_mix;
        if (__builtin_expect(thump!=0,0)) { mix += thump; thump = pulse_on ? (thump * (int)xwidth) >> 15 : thump - (thump >> 4); }  // kick pulse / rim tick
        if (__builtin_expect(dust_on,0)) {                                    // age: crackle, hiss, gated by the hit
            int crackle = (((rng >> 8) & 255u) < (u32)(dust_amt >> 2)) ? (white >> 1) : 0;  // v14.3: trigger bits apart from white -- crackle was 100% negative polarity, a DC thump under the dust
            mix += ((crackle >> (9 - (dust_amt >> 4))) * dust_env) >> 13;
            mix += ((white >> (14 - (dust_amt >> 4))) * dust_env) >> 13;
        }
        int driven = drive_eval(drive_tab, clamp16(mix + drive_bias), gain_q8) - drive_bias_out;  // v12: interpolated, all voices
        tone_lp += ((driven - tone_lp) * tone_a) >> 15;
        tone_lp2 += ((tone_lp - tone_lp2) * tone_a) >> 15;
        int dry = (tone_lp2 * (master_acc >> 9)) >> 13;
        if (__builtin_expect(crush_shift!=0,1)) {
            // v14.3: the two samples are averaged before the hold.
            // Unfiltered sample-and-hold switched in at crush 32 and
            // hats got BRIGHTER in one age unit (Maestro open HF>14k
            // 0.1% -> 13.2%) -- the space decimation bug at a smaller
            // dose. Hold 1 (every anchor) is exact.
            dry = (dry >> crush_shift) << crush_shift;
        }
        // v14.2 space. The old wet ran at an eighth rate (one
        // unfiltered delay sample every 8, linearly ramped) and its
        // output restarted from 0 every 64-sample block: the
        // block-rate chop put a fixed 689 Hz harmonic series on every
        // kit (93% of the CR-78 clave's wet energy), and decimating
        // hats/metal with no anti-alias filter folded the 4-11 kHz
        // cluster down to fixed 177/437/1088 Hz rings -- Alex's
        // "nasty ringing in the higher registers", a bug, not voicing.
        // Full-rate wet was measured first and broke the budget
        // (strict MP-7 peak 41,119/40,000), so the taps run at half
        // rate, 22.05 kHz: above everything the tone poles let the
        // dry contain in any amount, so nothing folds into the wet
        // band, and the output is interpolated and carried across
        // blocks in the voice state, never chopped. Echo through a
        // ~2.3 kHz pole (the old 9000 at an eighth rate had collapsed
        // to ~280 Hz), the 39 ms room tap through ~2.9 kHz so it
        // stays a dark slap, feedback from the filtered echo so each
        // repeat darkens. The line is written even when space is
        // shut, so turning space up mid-tail echoes this hit, not
        // stale samples from a previous voice.
        if (0) {
            if (!(k & 1u)) {
                int ech = echo_on ? dl[(dl_at - (u32)tap) & (u32)(DL_LINE - 1)] : 0;
                int room = dl[(dl_at - 1733u) & (u32)(DL_LINE - 1)];
                echo_lp += ((ech - echo_lp) * 15800) >> 15;
                room_lp += ((room - room_lp) * 18400) >> 15;
                int wt = (echo_lp * echo_wet + room_lp * room_wet) >> 15;
                int wa = wt < 0 ? -wt : wt; if (wa > wet_peak) wet_peak = wa;
                wet_inc = (wt - wet) >> 1;
                fb_sig = (echo_lp * echo_fb) >> 15;
            }
            wet += wet_inc;
        }
        // v14.3: choke/CUT fade the WET too, on the same ramp (a
        // closed hat used to leave the open hat's echo at full level,
        // knob choke did not choke the space, CUT deleted it hard)
        int mono = dry + wet;  // soft limit: extremes saturate, never clip
        if (__builtin_expect(mono > 26000,0)) mono = 26000 + ((mono - 26000) >> 2);
        if (__builtin_expect(mono < -26000,0)) mono = -26000 + ((mono + 26000) >> 2);
        mono = clamp16(mono);
        int ol = (mono * pan_gl) >> 15;
        int orr = (mono * pan_gr) >> 15;
        // 44.1 kHz DSP to the unit's 88.2 kHz: linear interpolation
        *op++ = ((prev_l + ol) >> 1) << 16;
        *op++ = ((prev_r + orr) >> 1) << 16;
        *op++ = ol << 16;
        *op++ = orr << 16;
        prev_l = ol; prev_r = orr;
    }
    }
    else {
    for (u32 k = 0; k < (u32)DSP; ++k) {
        bg_acc += bg_inc; ng_acc += ng_inc; mg_acc += mg_inc; cg_acc += cg_inc;
        master_acc += master_inc;
        int mix = 0;
        if (__builtin_expect(body_on,1)) {
            mix += (sine_near(sine_tab, body_phase) * (bg_acc >> 15)) >> 15;
            body_phase += body_step; body_step = (u32)((int)body_step + body_step_inc);
        }
        rng = rng * 1664525u + 1013904223u;
        if (__builtin_expect(scrape_on,0) && __builtin_expect(++scrape >= scrape_period,0)) scrape = 0;
        int white = (int)(rng >> 16) - 32768;
        {                                                      // noise full rate: the 78's top is 9-10 kHz
            held_mix = 0;
            if (__builtin_expect(noise_on,1)) {
              if (__builtin_expect(coil_b!=0,0)) {
                // coil in the collector load: RBJ bandpass (state in
                // the band fields) + one output pole. q14 coeffs,
                // RMS makeup folded into b0 at generation.
                int y = (coil_b * (white - noise_hp_lp2) - coil_a1 * noise_lp - coil_a2 * noise_lp2) >> 14;
                if (y > 60000) y = 60000; else if (y < -60000) y = -60000;
                noise_hp_lp2 = noise_hp_lp; noise_hp_lp = white;
                noise_lp2 = noise_lp; noise_lp = y;
                coil_lp += ((y - coil_lp) * noise_lp_a) >> 15;
                int band = coil_lp;
                int n_gain = ng_acc >> 15;
                if (__builtin_expect(gmode,0)==0) {}
                else if (gmode == 1) n_gain = (n_gain * (age + k < xlen && scrape >= xwidth ? 5000 : 32767)) >> 15;
                else if (gmode == 2) n_gain = (n_gain * clampi((int)xwidth + (int)(age + k) * xaux, 0, 32767)) >> 15;
                else if (gmode == 3) { int b = scrape < xwidth ? 32767 - (int)scrape * xaux : (int)xlen;
                    if (scrape < 64u) b = (b * (int)scrape) >> 6;  // v12: clickless idiom, diode rise a burst
                    n_gain = (n_gain * (b < (int)xlen && scrape >= 64u ? (int)xlen : b)) >> 15; }
                held_mix += (band * n_gain) >> 10;
                held_mix += (band * (cg_acc >> 14)) >> 12;
              } else {
                noise_lp += ((white - noise_lp) * noise_lp_a) >> 15;
                noise_lp2 += ((noise_lp - noise_lp2) * noise_lp_a) >> 15;
                int band;
                if (__builtin_expect(steep_band,1)) {  // true 2x1-pole HP: subtracting a cascaded LP is only 6 dB/oct and leaked hiss to 1 kHz
                    noise_hp_lp += ((noise_lp2 - noise_hp_lp) * noise_hp_a) >> 15;
                    int h1 = noise_lp2 - noise_hp_lp;
                    noise_hp_lp2 += ((h1 - noise_hp_lp2) * noise_hp_a) >> 15;
                    band = h1 - noise_hp_lp2;
                } else {
                    noise_hp_lp += ((noise_lp2 - noise_hp_lp) * noise_hp_a) >> 15;
                    noise_hp_lp2 += ((noise_hp_lp - noise_hp_lp2) * noise_hp_a) >> 15;
                    band = noise_lp2 - noise_hp_lp2;
                }
                int n_gain = ng_acc >> 15;
                if (__builtin_expect(gmode,0)==0) {}
                else if (gmode == 1) n_gain = (n_gain * (age + k < xlen && scrape >= xwidth ? 5000 : 32767)) >> 15;
                else if (gmode == 2) n_gain = (n_gain * clampi((int)xwidth + (int)(age + k) * xaux, 0, 32767)) >> 15;
                else if (gmode == 3) {
                    int b = scrape < xwidth ? 32767 - (int)scrape * xaux : (int)xlen;
                    n_gain = (n_gain * (b < (int)xlen ? (int)xlen : b)) >> 15;
                } else if (gmode == 5) {  // quijada: tooth, silence, ghost
                    int b = scrape < xwidth ? 32767 - (int)scrape * 230
                          : (scrape >= 1500u && scrape < 1600u) ? 4600 - (int)(scrape - 1500u) * 40 : 0;
                    n_gain = (n_gain * (b < 0 ? 0 : b)) >> 15;
                } else if (gmode == 11) n_gain = (n_gain * (age + k < 1323u && scrape >= 120u ? 4000 : 32767)) >> 15;
                else if (gmode == 12 && age + k < 90u) n_gain = (n_gain * (int)((age + k) * 360u)) >> 15;
                else if (gmode == 13 && age + k < 8000u) n_gain = (n_gain * (int)((age + k) * 4u + 800u)) >> 15;
                else if (gmode == 15) { int r = (int)(age + k) * 180; n_gain = (n_gain * (r > 32767 ? 32767 : r)) >> 15; }
                else if (gmode == 14) n_gain = (n_gain * (scrape < 260u ? 32767 - (int)scrape * 108 : 900)) >> 15;
                if (__builtin_expect(steep_band,1)) {
                    held_mix += (band * n_gain) >> 10;   // makeup for the narrow band
                    held_mix += (band * (cg_acc >> 14)) >> 12;
                } else {
                    held_mix += (band * n_gain) >> 12;
                    held_mix += (band * (cg_acc >> 14)) >> 14;   // click through the voice's own band
                }
              }
            }
            if (__builtin_expect(metal_on,0)==0) held_metal = 0;
            if (__builtin_expect(metal_on,0) && !(k & 1u)) {      // metal at half rate
                int sq = 0;
                if (metal_osc == 2) {          // cowbell/agogo: ringing sines, not squares
                    sq = voice_ace == 1 ? (sine_near(sine_tab, mph[0]) * 3 + sine_near(sine_tab, mph[1]) * 5) >> 3
                                   : (sine_near(sine_tab, mph[0]) + sine_near(sine_tab, mph[1])) >> 1;  // Ace L:H 0.6:1.0
                    mph[0] += msteps[0] << 1; mph[1] += msteps[1] << 1;
                } else {
                    sq += (mph[0] & 0x80000000u) ? 9000 : -9000; mph[0] += msteps[0] << 1;
                    sq += (mph[1] & 0x80000000u) ? 9000 : -9000; mph[1] += msteps[1] << 1;
                    sq += (mph[2] & 0x80000000u) ? 9000 : -9000; mph[2] += msteps[2] << 1;
                    sq += (mph[3] & 0x80000000u) ? 9000 : -9000; mph[3] += msteps[3] << 1;
                }
                metal_hp_lp += ((sq - metal_hp_lp) * metal_hp_a) >> 15;
                metal_hp_lp2 += ((metal_hp_lp - metal_hp_lp2) * metal_hp_a) >> 15;
                metal_lp += (((sq - metal_hp_lp2) - metal_lp) * metal_lp_a) >> 15;
                metal_lp2 += ((metal_lp - metal_lp2) * metal_lp_a) >> 15;
                held_metal = (((metal_lp2 * 3) >> 2) * (mg_acc >> 15)) >> 15;   // makeup for the metal lowpass
            }
            held_mix += held_metal;
        }
        mix += held_mix;
        if (__builtin_expect(thump!=0,0)) { mix += thump; thump = pulse_on ? (thump * (int)xwidth) >> 15 : thump - (thump >> 4); }  // kick pulse / rim tick
        if (__builtin_expect(dust_on,0)) {                                    // age: crackle, hiss, gated by the hit
            int crackle = (((rng >> 8) & 255u) < (u32)(dust_amt >> 2)) ? (white >> 1) : 0;  // v14.3: trigger bits apart from white -- crackle was 100% negative polarity, a DC thump under the dust
            mix += ((crackle >> (9 - (dust_amt >> 4))) * dust_env) >> 13;
            mix += ((white >> (14 - (dust_amt >> 4))) * dust_env) >> 13;
        }
        int driven = drive_eval(drive_tab, clamp16(mix + drive_bias), gain_q8) - drive_bias_out;  // v12: interpolated, all voices
        tone_lp += ((driven - tone_lp) * tone_a) >> 15;
        tone_lp2 += ((tone_lp - tone_lp2) * tone_a) >> 15;
        int dry = (tone_lp2 * (master_acc >> 9)) >> 13;
        if (__builtin_expect(crush_shift!=0,1)) {
            // v14.3: the two samples are averaged before the hold.
            // Unfiltered sample-and-hold switched in at crush 32 and
            // hats got BRIGHTER in one age unit (Maestro open HF>14k
            // 0.1% -> 13.2%) -- the space decimation bug at a smaller
            // dose. Hold 1 (every anchor) is exact.
            dry = (dry >> crush_shift) << crush_shift;
        }
        // v14.2 space. The old wet ran at an eighth rate (one
        // unfiltered delay sample every 8, linearly ramped) and its
        // output restarted from 0 every 64-sample block: the
        // block-rate chop put a fixed 689 Hz harmonic series on every
        // kit (93% of the CR-78 clave's wet energy), and decimating
        // hats/metal with no anti-alias filter folded the 4-11 kHz
        // cluster down to fixed 177/437/1088 Hz rings -- Alex's
        // "nasty ringing in the higher registers", a bug, not voicing.
        // Full-rate wet was measured first and broke the budget
        // (strict MP-7 peak 41,119/40,000), so the taps run at half
        // rate, 22.05 kHz: above everything the tone poles let the
        // dry contain in any amount, so nothing folds into the wet
        // band, and the output is interpolated and carried across
        // blocks in the voice state, never chopped. Echo through a
        // ~2.3 kHz pole (the old 9000 at an eighth rate had collapsed
        // to ~280 Hz), the 39 ms room tap through ~2.9 kHz so it
        // stays a dark slap, feedback from the filtered echo so each
        // repeat darkens. The line is written even when space is
        // shut, so turning space up mid-tail echoes this hit, not
        // stale samples from a previous voice.
        if (__builtin_expect(wet_live,1)) {
            if (!(k & 1u)) {
                int ech = echo_on ? dl[(dl_at - (u32)tap) & (u32)(DL_LINE - 1)] : 0;
                int room = dl[(dl_at - 1733u) & (u32)(DL_LINE - 1)];
                echo_lp += ((ech - echo_lp) * 15800) >> 15;
                room_lp += ((room - room_lp) * 18400) >> 15;
                int wt = (echo_lp * echo_wet + room_lp * room_wet) >> 15;
                int wa = wt < 0 ? -wt : wt; if (wa > wet_peak) wet_peak = wa;
                wet_inc = (wt - wet) >> 1;
                fb_sig = (echo_lp * echo_fb) >> 15;
                if (choking) fb_sig = (fb_sig * choke_gain) >> 15;  // v14.3: feedback fades with the choke
            }
            wet += wet_inc;
        }
        // v14.3: choke/CUT fade the WET too, on the same ramp (a
        // closed hat used to leave the open hat's echo at full level,
        // knob choke did not choke the space, CUT deleted it hard)
        int mono = dry + (choking ? (wet * ((choke_acc += choke_inc) >> 9)) >> 15 : wet);  // soft limit: extremes saturate, never clip
        if (__builtin_expect(mono > 26000,0)) mono = 26000 + ((mono - 26000) >> 2);
        if (__builtin_expect(mono < -26000,0)) mono = -26000 + ((mono + 26000) >> 2);
        mono = clamp16(mono);
        int ol = (mono * pan_gl) >> 15;
        int orr = (mono * pan_gr) >> 15;
        // 44.1 kHz DSP to the unit's 88.2 kHz: linear interpolation
        *op++ = ((prev_l + ol) >> 1) << 16;
        *op++ = ((prev_r + orr) >> 1) << 16;
        *op++ = ol << 16;
        *op++ = orr << 16;
        prev_l = ol; prev_r = orr;
    }
    }
    v->rng = rng; v->dl_at = dl_at; v->scrape = scrape;
    v->body_phase = body_phase;
    v->metal_phase[0] = mph[0]; v->metal_phase[1] = mph[1];
    v->metal_phase[2] = mph[2]; v->metal_phase[3] = mph[3];
    v->tone_lp = tone_lp; v->tone_lp2 = tone_lp2; v->echo_lp = echo_lp; v->room_lp = room_lp; v->wet_out = wet_on ? wet : 0;
    v->noise_lp = noise_lp; v->noise_hp_lp = noise_hp_lp; v->metal_hp_lp = metal_hp_lp;
    v->noise_lp2 = noise_lp2; v->noise_hp_lp2 = noise_hp_lp2; v->metal_hp_lp2 = metal_hp_lp2;
    v->metal_lp = metal_lp; v->metal_lp2 = metal_lp2;
    v->thump = thump; v->coil_lp = coil_lp;
    v->crush_hold = crush_hold; v->crush_count = crush_count; v->master_prev = master2; v->choke_prev = choke_gain; v->wet_peak = wet_peak;
    v->prev_l = prev_l; v->prev_r = prev_r;
    last_env = bg_acc >> 15;
    if ((ng_acc >> 15) > last_env) last_env = ng_acc >> 15;
    if ((mg_acc >> 15) > last_env) last_env = mg_acc >> 15;
    v->age = age + (u32)DSP;
    tympan_act_stamp += 1u;
    if ((u32)last_env > tympan_act_env || v->age < 4410u)
        tympan_act_env = (u32)clampi(last_env, 0, 32767);
    return v->sounding && v->age <= v->max_age ? 1 : 0;
}

extern "C" void tympan_reset(unsigned slot, unsigned voice, void* state) OP1F_NAMED("tympan_reset");
extern "C" void tympan_reset(unsigned slot, unsigned voice, void* state) {
    if (state == 0) return;
    u32* words = (u32*)state;
    for (u32 i = 0; i < (u32)VOICE_BYTES / 4u; ++i) words[i] = 0;
    // v14.3: FRESH is not guaranteed after a reset, and rng 0 made
    // every voice's first hit identical (same jitter, metal phases
    // and noise on every boot/load). Seed here, per slot and voice.
    TympanState* v = (TympanState*)state;
    v->rng = 0x9e3779b9u + voice * 2654435761u + (slot & 7u) * 2246822519u;
    v->choke_gain = v->choke_prev = 32767; v->kit_idx = 24;
}
