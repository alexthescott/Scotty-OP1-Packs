// Tympan self-seeding drum kits (v16.1, 2026-12-19; battery fixes E1/E3/E4).
//
// Open-field has no drum analogue of synth bundled presets through
// base 82 (docs/level-9.md is synth-only; drum-engine.md: a drum row
// "has no preset list underneath it"; op1f_write / op1f_sound_* reach
// only the pack's own user/pf folder). So this does what the base
// itself does for synth presets (module/build_r6d_engines.cpp,
// sounds_frame/write_sound/weigh_room), for the drum library: it calls
// the firmware's own file functions by address -- the route
// docs/methods.md and docs/firmware-interfaces.md document for packs,
// and the route Middle Finger already uses for direct firmware calls.
// Every address is OS 1.7.3; a pack header carries the target
// firmware ID (first 4 bytes of the stock file's SHA-256) and the
// loader leaves the pack out on any other firmware, and 1.7.3+1's
// os.ldr is byte-identical to 1.7.3's (docs/guide.md). No patch
// sites, no firmware bytes, nothing hooked.
//
// What it writes, once per seed version, from the frame function
// (display thread, never audio, never while disk mode is open):
//   user/drum_presets/tympan/<kit>.json        (unit-written snapshot
//                                               template, op1f_engine
//                                               + 10 more values)
//   user/audio/preset_drum/tympan/<kit>.raw   (1 s silence, the kit
//                                               underneath; Tympan
//                                               synthesizes everything)
// i.e. exactly the internal pair a stock snapshot writes and the
// shift+1-8 browser lists (tympan-slots/EMU.md proved that pair).
// It does NOT pick itself, claim a slot, or touch drum_slots: the
// 32oz/drumchop failure shape is avoided by construction. A slot
// changes only when the owner browses onto a kit, as stock.
//
// Safety, mirroring the base's synth rules where they translate:
//  - never overwrites: every file is checked absent before and again
//    just before the rename; writes go to tmp/tympan_seed.part first,
//    so power loss leaves no half JSON in the library;
//  - all-or-nothing room check with the firmware's own user-sound
//    count: missing kits are written only if they still leave 20 of
//    the 500 (100 classic) free; otherwise none, a log line, and a
//    recheck next boot. A limit-raising pack (more sounds) is not
//    consulted, so this stays conservative under it;
//  - waits until the firmware has finished counting presets (its
//    count stops the unit before the first count -- the base's own
//    guard, copied);
//  - v16.1 (adversarial battery 2026-12-19): the marker is written
//    ONLY after a spread-out recount finds all 30 kits valid and
//    the boot had zero failures (E1: v16 marked success after 1-2
//    kit failures and hard-coded "30 in", so kits stayed silently
//    missing; now any failure leaves no marker and the next boot
//    retries, and logs say the real count). A present kit is
//    validated minimally (E4: JSON 512..8192 B read back, braces
//    and drum_version; raw at least 1 KiB) and only a corrupt or
//    truncated file is repaired -- a valid user-tweaked kit, and
//    any file too large to be ours, is never touched. With the
//    marker present, missing kits stay deleted but a present
//    corrupt kit is still repaired. Writes are chunked 8 KiB a
//    frame, one kit examined / one step a frame (E3: v16 wrote a
//    whole 88,200 B raw in one frame, 672 ms worst frame in the
//    strict model), and a thin line along the bottom of the screen
//    fills while kits are actually being written and vanishes
//    when seeding settles -- the completion signal.
//  - three failures stop it for the boot, no marker;
//  - the folder appears in the browser after the NEXT reboot, the
//    same as base-written synth presets: the firmware walks the
//    sound folders at start. (Emulator-checked; see PROOF.md.)

#include "tympan_seed_data.inc"

typedef int (*SeedFileSizeFn)(const char* path);
typedef int (*SeedIsFolderFn)(const char* path);
typedef int (*SeedMakeFoldersFn)(const char* path);
typedef int (*SeedOpenFn)(const char* path, const char* mode);
typedef int (*SeedWriteFn)(const void* data, u32 size, u32 count, int handle);
typedef void (*SeedCloseFn)(int handle);
typedef int (*SeedReadFn)(void* buffer, u32 size, u32 count, int handle);
typedef int (*SeedRenameFn)(const char* from, const char* to);
typedef int (*SeedCountFn)();
typedef u32 (*SeedClassicFn)();
// docs/firmware-interfaces.md, "Files on the unit's disk" (OS 1.7.3);
// the count/classic pair and the totals below are build_r6d_engines.cpp's.
#define SEED_FILE_SIZE   ((SeedFileSizeFn)0x8c051f9cu)
#define SEED_IS_FOLDER   ((SeedIsFolderFn)0x8c052054u)
#define SEED_MAKE_FOLDERS ((SeedMakeFoldersFn)0x8c05206cu)
#define SEED_OPEN        ((SeedOpenFn)0x8fcba988u)
#define SEED_WRITE       ((SeedWriteFn)0x8fcba8c0u)
#define SEED_READ        ((SeedReadFn)0x8fcba954u)   // firmware-interfaces.md, second file family
#define SEED_CLOSE       ((SeedCloseFn)0x8fcba8acu)
#define SEED_RENAME      ((SeedRenameFn)0x8c051f88u)
#define SEED_USER_SOUNDS ((SeedCountFn)0x8d4fee88u)
#define SEED_CLASSIC     ((SeedClassicFn)0x8fca2220u)
enum : u32 {
    SEED_SYNTH_TOTAL = 0x08023a84u, SEED_DRUM_TOTAL = 0x08023a88u,
    SEED_SYNTH_COUNTING = 0x08023aacu, SEED_DRUM_COUNTING = 0x08023ac4u
};
enum { SEED_KITS = 30, SEED_RAW_BYTES = 88200, SEED_FREE = 20,
       SEED_MOST = 500, SEED_CLASSIC_MOST = 100 };
static const char SEED_MARKER[] = "user/pf/.tympan-kits-1";
static const char SEED_TEMP[] = "tmp/tympan_seed.part";
static const char SEED_WRITE_MODE[] = "w+b";

static struct {
    u32 state;      // 0 weighing, 1 scanning/writing, 2 settled, 3 recounting
    u32 index, written, repaired, failures, marker, no_new, wrote_any;
    u32 job, phase, done, need_raw, need_json, json_was_missing, valid, recount;
    int handle;
    char text[8192];
    u8 zeros[1024];
} seed;

static u32 seed_put(char* out, u32 at, const char* s) {
    while (*s) out[at++] = *s++;
    out[at] = 0;
    return at;
}
static u32 seed_path(char* out, u32 kit, int raw) {
    u32 at = seed_put(out, 0, raw ? "user/audio/preset_drum/tympan/"
                                  : "user/drum_presets/tympan/");
    at = seed_put(out, at, SEED_NAMES[kit]);
    return seed_put(out, at, raw ? ".raw" : ".json");
}
// The firmware's user-sound count, the base's guard verbatim in shape:
// 0 while it counts or before it first counted.
static int seed_user_sounds(u32* count, u32* most) {
    u32 got = 0; int n = 0;
    u32 was = op1f_mask();
    if (*(volatile u8*)SEED_SYNTH_COUNTING == 0 && *(volatile u8*)SEED_DRUM_COUNTING == 0 &&
        *(volatile u32*)SEED_SYNTH_TOTAL != 0 && *(volatile u32*)SEED_DRUM_TOTAL != 0) {
        n = SEED_USER_SOUNDS();
        got = 1;
    }
    op1f_unmask(was);
    if (!got) return 0;
    *count = n < 0 ? 0u : (u32)n;
    *most = SEED_CLASSIC() != 0 ? (u32)SEED_CLASSIC_MOST : (u32)SEED_MOST;
    return 1;
}
static u32 seed_json(u32 kit) {
    char vals[48]; u32 v = 0;
    for (u32 i = 0; i < 10u; ++i) {
        u32 n = SEED_VALUES[kit][i];
        if (i) vals[v++] = ',';
        u32 tens = 0, hundred = 0; while (n >= 10u) { n -= 10u; ++tens; }  // 0..100, no divide helper
        if (tens >= 10u) { hundred = 1; tens -= 10u; vals[v++] = '1'; }
        if (tens || hundred) vals[v++] = (char)('0' + tens);
        vals[v++] = (char)('0' + n);
    }
    vals[v] = 0;
    u32 at = seed_put(seed.text, 0, SEED_JSON_0);
    at = seed_put(seed.text, at, SEED_FIRST_IS_NAME ? SEED_NAMES[kit] : vals);
    at = seed_put(seed.text, at, SEED_JSON_1);
    at = seed_put(seed.text, at, SEED_FIRST_IS_NAME ? vals : SEED_NAMES[kit]);
    return seed_put(seed.text, at, SEED_JSON_2);
}
// Minimal validity (E4). JSON: absent 0, valid 1, corrupt 2. A file
// larger than anything we or the unit write for a kit is left alone
// (valid): repair must never eat a user file we do not understand.
static int seed_contains(const char* hay, u32 n, const char* needle) {
    u32 m = 0; while (needle[m]) ++m;
    if (m > n) return 0;
    for (u32 i = 0; i + m <= n; ++i) {
        u32 j = 0; while (j < m && hay[i + j] == needle[j]) ++j;
        if (j == m) return 1;
    }
    return 0;
}
static u32 seed_json_state(const char* path) {
    int size = SEED_FILE_SIZE(path);
    if (size < 0) return 0;
    if (SEED_IS_FOLDER(path)) return 2;   // a folder's size lies (emulator-found)
    if (size > 8192) return 1;
    if (size < 512) return 2;
    int h = SEED_OPEN(path, "rb");
    if (h < 0) return 2;
    int got = SEED_READ(seed.text, 1, (u32)size, h);
    SEED_CLOSE(h);
    if (got != size) return 2;
    u32 a = 0, b = (u32)size;
    while (a < b && (seed.text[a] == ' ' || seed.text[a] == '\n' || seed.text[a] == '\r' || seed.text[a] == '\t')) ++a;
    while (b > a && (seed.text[b - 1] == ' ' || seed.text[b - 1] == '\n' || seed.text[b - 1] == '\r' || seed.text[b - 1] == '\t' || seed.text[b - 1] == 0)) --b;
    if (a >= b || seed.text[a] != '{' || seed.text[b - 1] != '}') return 2;
    return seed_contains(seed.text, (u32)size, "\"drum_version\"") ? 1u : 2u;
}
static void seed_fail(const char* path) {
    if (seed.handle >= 0) { SEED_CLOSE(seed.handle); seed.handle = -1; }
    seed.job = 0; seed.phase = 0; ++seed.index;
    if (++seed.failures >= 3u) {
        op1f_log(2, LOG_FILE, 43, "tympan: kit writing stopped this start at %s; no marker, retried next restart", path);
        seed.state = 2;
    }
}
// Rename the finished temp onto path. expect_missing: a file that
// appeared meanwhile is left alone (the recount judges it). A corrupt
// target is replaced in one rename (the file system replaces).
static int seed_land(const char* path, u32 bytes, u32 expect_missing) {
    if (expect_missing && SEED_FILE_SIZE(path) >= 0) return 1;
    if (!SEED_RENAME(SEED_TEMP, path)) return 0;
    return SEED_FILE_SIZE(path) == (int)bytes;
}
static int seed_open_temp() {
    SEED_MAKE_FOLDERS("tmp/");
    seed.handle = SEED_OPEN(SEED_TEMP, SEED_WRITE_MODE);
    seed.done = 0;
    return seed.handle >= 0;
}
// One step a frame: examine one kit, or write one 8 KiB chunk, or one
// rename, or the JSON. Never a whole kit in one frame (E3).
static void seed_step() {
    char path[96], raw[96];
    u32 k = seed.index;
    seed_path(path, k, 0); seed_path(raw, k, 1);
    if (!seed.job) {
        u32 js = seed_json_state(path);
        if (js == 0 && (seed.marker || seed.no_new)) { ++seed.index; return; }  // deleted stays deleted / room refusal
        int rs = SEED_FILE_SIZE(raw);
        seed.need_raw = (rs < 1024 || SEED_IS_FOLDER(raw)) ? 1u : 0u;  // absent/truncated/folder
        seed.need_json = (js != 1u) ? 1u : 0u;
        seed.json_was_missing = (js == 0) ? 1u : 0u;
        if (!seed.need_raw && !seed.need_json) { ++seed.index; return; }
        seed.job = 1; seed.wrote_any = 1;
        seed.phase = seed.need_raw ? 1u : 3u;
        if (!seed_open_temp()) seed_fail(seed.need_raw ? raw : path);
        return;
    }
    if (seed.phase == 1u) {                               // raw, 8 KiB a frame
        u32 want = (u32)SEED_RAW_BYTES - seed.done; if (want > 8192u) want = 8192u;
        u32 put = 0;
        while (put < want) {
            u32 n = want - put > sizeof seed.zeros ? (u32)sizeof seed.zeros : want - put;
            int w = SEED_WRITE(seed.zeros, 1, n, seed.handle);
            if (w <= 0) { seed_fail(raw); return; }
            put += (u32)w;
        }
        seed.done += want;
        if (seed.done >= (u32)SEED_RAW_BYTES) { SEED_CLOSE(seed.handle); seed.handle = -1; seed.phase = 2; }
        return;
    }
    if (seed.phase == 2u) {                               // land the raw
        if (!seed_land(raw, SEED_RAW_BYTES, 0)) { seed_fail(raw); return; }
        if (!seed.need_json) { ++seed.repaired; seed.job = 0; ++seed.index; return; }
        seed.phase = 3;
        if (!seed_open_temp()) seed_fail(path);
        return;
    }
    if (seed.phase == 3u) {                               // the JSON, ~1.7 KiB
        u32 bytes = seed_json(k);
        int w = SEED_WRITE(seed.text, 1, bytes, seed.handle);
        SEED_CLOSE(seed.handle); seed.handle = -1;
        if (w != (int)bytes) { seed_fail(path); return; }
        seed.done = bytes; seed.phase = 4;
        return;
    }
    // phase 4: land the JSON (recording first, so a listed kit has its pair)
    if (!seed_land(path, seed.done, seed.json_was_missing)) { seed_fail(path); return; }
    if (seed.json_was_missing) ++seed.written; else ++seed.repaired;
    seed.job = 0; ++seed.index;
}
static void seed_frame() {
    if (seed.state == 2u) return;
    char path[96];
    if (seed.state == 0u) {
        seed.handle = -1;
        seed.marker = SEED_FILE_SIZE(SEED_MARKER) >= 0 ? 1u : 0u;
        u32 count = 0, most = 0;
        if (!seed.marker && !seed_user_sounds(&count, &most)) return;  // still counting
        u32 missing = 0;
        if (!seed.marker) {
            for (u32 k = 0; k < (u32)SEED_KITS; ++k) {    // sizes only, no reads
                seed_path(path, k, 0);
                if (SEED_FILE_SIZE(path) < 0) ++missing;
            }
            if (missing && count + missing + (u32)SEED_FREE > most) {
                op1f_log(2, LOG_FILE, 41, "tympan: writes no new kits: the unit holds %u user sound(s) of %u, and %u kits would leave fewer than %u free; rechecked next restart",
                         count, most, missing, (u32)SEED_FREE);
                seed.no_new = 1;                          // repairs still run; no marker
            } else if (missing)
                op1f_log(3, LOG_FILE, 42, "tympan: writing %u kit(s) into drum_presets/tympan (%u user sound(s) of %u; the folder shows after the next restart)",
                         missing, count, most);
            SEED_MAKE_FOLDERS("user/drum_presets/tympan/");
            SEED_MAKE_FOLDERS("user/audio/preset_drum/tympan/");
        }
        seed.state = 1;
        return;
    }
    if (seed.state == 1u) {
        if (seed.index < (u32)SEED_KITS) { seed_step(); return; }
        if (seed.marker) {                                // deletions respected; repairs only
            if (seed.repaired || seed.failures)
                op1f_log(3, LOG_FILE, 45, "tympan: %u corrupt kit file(s) repaired, %u failure(s); missing kits stay deleted", seed.repaired, seed.failures);
            seed.state = 2; return;
        }
        seed.state = 3; seed.recount = 0; seed.valid = 0;
        return;
    }
    // Recount, one kit a frame (E1): the marker needs 30 valid, not hope.
    if (seed.recount < (u32)SEED_KITS) {
        char raw[96];
        seed_path(path, seed.recount, 0); seed_path(raw, seed.recount, 1);
        if (seed_json_state(path) == 1u && SEED_FILE_SIZE(raw) >= 1024 && !SEED_IS_FOLDER(raw)) ++seed.valid;
        ++seed.recount;
        return;
    }
    if (seed.failures == 0 && !seed.no_new && seed.valid == (u32)SEED_KITS) {
        SEED_MAKE_FOLDERS("user/pf/");
        // Marker via the temp too; one small write.
        int ok = 0;
        if (seed_open_temp()) {
            const char* m = "tympan kits 1: 30 drum sounds, seed version 1\n";
            int w = SEED_WRITE(m, 1, 46, seed.handle);
            SEED_CLOSE(seed.handle); seed.handle = -1;
            ok = w == 46 && seed_land(SEED_MARKER, 46, 1);
        }
        if (ok)
            op1f_log(3, LOG_FILE, 44, "tympan: %u kit(s) written, %u repaired, %u of 30 valid in drum_presets/tympan; restart to see TYMPAN in shift+1-8",
                     seed.written, seed.repaired, seed.valid);
        else
            op1f_log(2, LOG_FILE, 46, "tympan: 30 of 30 kits valid but the marker could not be written; retried next restart");
    } else
        op1f_log(2, LOG_FILE, 46, "tympan: %u of 30 kits valid (%u written, %u repaired, %u failure(s)); no marker, retried next restart",
                 seed.valid, seed.written, seed.repaired, seed.failures);
    seed.state = 2;
}
// E3 completion signal: while kits are actually being written, a thin
// line along the bottom fills with progress; gone = settled. No text.
static void seed_paint(const Op1fFrame* now) {
    if (!now->canvas || !seed.wrote_any || seed.state == 2u || seed.state == 0u) return;
    u32 at = seed.state == 3u ? 30u : seed.index;
    int w = (int)(at * 16u);                              // 30 kits x 16 = 480
    if (w < 4) w = 4;
    op1f_paint_box(now->canvas, 0, 212, 480, 3, OP1F_COLOUR(0, 0, 0));
    op1f_paint_box(now->canvas, 0, 212, w, 3, GREY_R[1]);
}
