// Host regression for mf_core.h: snapshot/undo/redo, copy, vary, restore,
// bank round-trip and rejection, CRC32 known vector, golden hashes.
// Build: g++ -std=c++11 -Wall -Wextra -o host_test host_test.cpp && ./host_test
#include <cstdio>
#include <cstring>
#include "../mf_core.h"
#include "../mf_factory.h"
#include "../mf_factory_black.h"

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static void make_object(mf_u8* o, mf_u32 seed) {
    std::memset(o, 0, MF_OBJECT_BYTES);
    mf_put_word(o, 0, MF_CLASS_WORD);
    for (mf_u32 s = 0; s < (mf_u32)MF_SLOTS; ++s) {
        mf_u8* c = mf_slot(o, s);
        for (mf_u32 i = 0; i < (mf_u32)MF_CELLS; ++i) { c[i * 2] = MF_EMPTY; c[i * 2 + 1] = 127; }
        mf_put_word(o, MF_LENGTHS_AT + s * 4, 16);
    }
    mf_put_word(o, MF_SWING_AT, 50);
    mf_put_word(o, MF_PLAYMODE_AT, 0);
    o[MF_SYNTH_AT] = 0;
    // slot 0: four on the floor (steps 0,4,8,12, hand 0, note 53 = kick key)
    mf_u8* c0 = mf_slot(o, 0);
    for (mf_u32 step = 0; step < 16; step += 4) { c0[(step * 2) * 2] = 53; c0[(step * 2) * 2 + 1] = 110; }
    // slot 1: a seeded scatter
    mf_u32 s = seed;
    mf_u8* c1 = mf_slot(o, 1);
    for (mf_u32 i = 0; i < 40; ++i) {
        mf_u32 cell = mf_rand(&s) & 31u;   // within length 16
        c1[cell * 2] = (mf_u8)(53 + (mf_rand(&s) & 23u));
        c1[cell * 2 + 1] = (mf_u8)(40 + (mf_rand(&s) & 80u));
    }
}

int main() {
    // CRC32 known vector: "123456789" -> 0xcbf43926
    CHECK(mf_crc32((const mf_u8*)"123456789", 9) == 0xcbf43926u);

    static mf_u8 obj[MF_SNAP_BYTES], before[MF_SNAP_BYTES], out[MF_SNAP_BYTES]; // v6 snapshots
    make_object(obj, 12345);
    CHECK(mf_object_sane(obj));
    CHECK(mf_slot_notes(obj, 0) == 4);
    mf_u32 golden0 = mf_state_hash(obj);
    std::printf("golden initial state hash %08x\n", golden0);

    // undo/redo round trip, byte-identical
    static MfHistory h;
    mf_history_reset(&h);
    mf_copy(before, obj, MF_OBJECT_BYTES);
    mf_push_undo(&h, obj);
    mf_slot(obj, 0)[0] = MF_EMPTY;                    // an edit
    CHECK(mf_state_hash(obj) != golden0);
    CHECK(mf_undo(&h, obj, out) == 1);
    CHECK(std::memcmp(out, before, MF_OBJECT_BYTES) == 0);
    mf_copy(obj, out, MF_OBJECT_BYTES);
    CHECK(mf_redo(&h, obj, out) == 1);
    CHECK(mf_slot_c(out, 0)[0] == MF_EMPTY);
    CHECK(mf_undo(&h, out, obj) == 1);
    CHECK(mf_state_hash(obj) == golden0);
    CHECK(mf_undo(&h, obj, out) == 0);               // exhausted

    // ring wraps at depth: 20 pushes keep the newest 16
    mf_history_reset(&h);
    for (mf_u32 i = 0; i < 20; ++i) {
        mf_put_word(obj, MF_SWING_AT, 50 + i);
        mf_push_undo(&h, obj);
    }
    CHECK(h.undo_count == MF_UNDO_DEPTH);
    CHECK(mf_undo(&h, obj, out) == 1 && mf_word(out, MF_SWING_AT) == 69);
    mf_u32 undone = 1;
    while (mf_undo(&h, out, out)) ++undone;
    CHECK(undone == MF_UNDO_DEPTH);
    CHECK(mf_word(out, MF_SWING_AT) == 54);          // oldest kept = push #5 (50+4)

    // copy slot + length; restore slot from baseline
    make_object(obj, 999);
    mf_put_word(obj, MF_LENGTHS_AT + 0, 32);
    mf_copy_slot(obj, 0, 5);
    CHECK(mf_slot_notes(obj, 5) == 4);
    CHECK(mf_word(obj, MF_LENGTHS_AT + 5 * 4) == 32);
    mf_copy(before, obj, MF_OBJECT_BYTES);
    mf_slot(obj, 5)[0] = MF_EMPTY;
    mf_restore_slot(obj, before, 5);
    CHECK(mf_slot_notes(obj, 5) == 4);

    // vary: deterministic per seed, changes nonempty, leaves empty, keeps length
    make_object(obj, 4242);
    static mf_u8 obj2[MF_OBJECT_BYTES];
    mf_copy(obj2, obj, MF_OBJECT_BYTES);
    mf_u32 seed1 = 777, seed2 = 777;
    CHECK(mf_vary_slot(obj, 1, &seed1) == 1);
    CHECK(mf_vary_slot(obj2, 1, &seed2) == 1);
    CHECK(std::memcmp(obj, obj2, MF_OBJECT_BYTES) == 0);
    CHECK(mf_word(obj, MF_LENGTHS_AT + 4) == 16);
    std::printf("golden varied slot1 state hash %08x notes %u\n", mf_state_hash(obj), mf_slot_notes(obj, 1));
    CHECK(mf_vary_slot(obj, 7, &seed1) == 0);        // empty slot untouched
    // vary never writes a note past the length
    mf_u8* c1 = mf_slot(obj, 1);
    for (mf_u32 step = 16; step < 32; ++step)
        CHECK(c1[(step * 2) * 2] == MF_EMPTY && c1[(step * 2 + 1) * 2] == MF_EMPTY);

    // bank round trip: state hash preserved, identity bytes untouched
    make_object(obj, 31337);
    mf_put_word(obj, MF_SWING_AT, 62);
    mf_put_word(obj, MF_PLAYMODE_AT, 2);
    static mf_u8 bank[MF_BANK_MOST];
    mf_u32 n = mf_bank_write(obj, bank);
    std::printf("golden bank bytes %u crc %08x\n", n, mf_crc32(bank, n));
    static mf_u8 obj3[MF_OBJECT_BYTES];
    make_object(obj3, 1);
    obj3[MF_SYNTH_AT] = 1;
    CHECK(mf_bank_read(bank, n, obj3) == 1);
    CHECK(mf_state_hash(obj3) == mf_state_hash(obj));
    CHECK(obj3[MF_SYNTH_AT] == 1);
    // rejections: truncated, bad magic, bad length, bad cell, trailing junk
    CHECK(mf_bank_read(bank, n - 1, obj3) == 0);
    bank[0] ^= 1; CHECK(mf_bank_read(bank, n, obj3) == 0); bank[0] ^= 1;
    mf_u8 save = bank[12]; bank[12] = 33; CHECK(mf_bank_read(bank, n, obj3) == 0); bank[12] = save;
    CHECK(mf_bank_read(bank, n + 1, obj3) == 0);
    CHECK(mf_state_hash(obj3) == mf_state_hash(obj));   // failed reads wrote nothing

    // empty page set: slots cleared, lengths 16, swing/play mode kept
    make_object(obj, 777);
    mf_put_word(obj, MF_SWING_AT, 62);
    mf_put_word(obj, MF_PLAYMODE_AT, 1);
    mf_clear_set(obj);
    for (mf_u32 s = 0; s < (mf_u32)MF_SLOTS; ++s) {
        CHECK(mf_slot_notes(obj, s) == 0);
        CHECK(mf_word(obj, MF_LENGTHS_AT + s * 4) == 16);
    }
    CHECK(mf_word(obj, MF_SWING_AT) == 62 && mf_word(obj, MF_PLAYMODE_AT) == 1);
    CHECK(mf_object_sane(obj) == 1);
    // page switch clears history, keeps the vary seed
    mf_history_reset(&h);
    make_object(obj, 5);
    mf_push_undo(&h, obj);
    mf_u32 seed_before = h.vary_seed;
    mf_history_clear(&h);
    CHECK(h.undo_count == 0 && h.redo_count == 0 && h.vary_seed == seed_before);
    CHECK(mf_undo(&h, obj, out) == 0);

    // ---- factory pages: every blob validates, round-trips byte-identical,
    // fills all 14 slots inside the format rules; page 1 / 5-8 have none.
    for (mf_u32 side = 0; side < 2; ++side) {
        CHECK(mf_factory(side, 0) == 0);
        for (mf_u32 page = 4; page < 8; ++page) CHECK(mf_factory(side, page) == 0);
        for (mf_u32 page = 1; page <= 3; ++page) {
            const MfFactoryPage* f = mf_factory(side, page);
            CHECK(f != 0);
            make_object(obj, 11);
            obj[MF_SYNTH_AT] = (mf_u8)side;
            CHECK(mf_bank_read(f->bytes, f->count, obj) == 1);
            CHECK(obj[MF_SYNTH_AT] == side);              // identity untouched
            CHECK(mf_object_sane(obj));
            CHECK(mf_word(obj, MF_PLAYMODE_AT) == 1);   // JOIN: REPLACE (0) does not layer, measured
            mf_u32 swing = mf_word(obj, MF_SWING_AT);
            CHECK(swing >= 50 && swing <= 62);
            mf_u32 cells = 0;
            for (mf_u32 sl = 0; sl < (mf_u32)MF_SLOTS; ++sl) {
                mf_u32 len = mf_word(obj, MF_LENGTHS_AT + sl * 4);
                CHECK(mf_slot_notes(obj, sl) > 0);        // no empty factory slot
                cells += mf_slot_notes(obj, sl);
                const mf_u8* c = mf_slot_c(obj, sl);
                for (mf_u32 i = 0; i < (mf_u32)MF_CELLS; ++i) {
                    if (i >= len * 2) CHECK(c[i * 2] == MF_EMPTY);   // past length empty
                    if (c[i * 2] == MF_EMPTY) continue;
                    CHECK(c[i * 2 + 1] >= 1 && c[i * 2 + 1] <= 127);
                    if (side == 0) CHECK(c[i * 2] >= 53 && c[i * 2] <= 76);
                    else CHECK(c[i * 2] >= 36 && c[i * 2] <= 84);
                }
            }
            static mf_u8 again[MF_BANK_MOST];
            mf_u32 n2 = mf_bank_write(obj, again);
            CHECK(n2 == f->count && std::memcmp(again, f->bytes, n2) == 0);
            std::printf("golden factory side %u page %u bytes %u cells %u swing %u hash %08x crc %08x\n",
                        side, page + 1, f->count, cells, swing, mf_state_hash(obj), mf_crc32(f->bytes, f->count));
            // an edited factory page is a valid page file that is not the blob
            // (edits win), and a cleared one is a valid empty file (stays cleared)
            mf_slot(obj, 0)[0] = MF_EMPTY;
            n2 = mf_bank_write(obj, again);
            make_object(obj3, 3);
            CHECK(mf_bank_read(again, n2, obj3) == 1 && mf_slot_c(obj3, 0)[0] == MF_EMPTY);
            mf_clear_set(obj);
            n2 = mf_bank_write(obj, again);
            CHECK(mf_bank_read(again, n2, obj3) == 1);
            for (mf_u32 sl = 0; sl < (mf_u32)MF_SLOTS; ++sl) CHECK(mf_slot_notes(obj3, sl) == 0);
        }
    }
    CHECK(mf_factory(2, 1) == 0);

    // ---- current-page state: round trip every pair, reject everything else
    for (mf_u32 a = 0; a < 8; ++a) for (mf_u32 b = 0; b < 8; ++b) {
        mf_u8 st[MF_STATE_BYTES]; mf_u32 pages[2] = { 99, 99 };
        mf_state_write(a, b, st);
        CHECK(mf_state_read(st, MF_STATE_BYTES, pages) == 1 && pages[0] == a && pages[1] == b);
    }
    {
        mf_u8 st[MF_STATE_BYTES]; mf_u32 pages[2] = { 5, 6 };
        mf_state_write(4, 2, st);
        CHECK(mf_state_read(st, 0, pages) == 0);
        CHECK(mf_state_read(st, MF_STATE_BYTES - 1, pages) == 0);
        CHECK(mf_state_read(st, MF_STATE_BYTES + 1, pages) == 0);
        for (mf_u32 i = 0; i < (mf_u32)MF_STATE_BYTES; ++i) {   // any flipped byte
            mf_u8 bad[MF_STATE_BYTES]; std::memcpy(bad, st, MF_STATE_BYTES);
            bad[i] ^= 0x40;
            CHECK(mf_state_read(bad, MF_STATE_BYTES, pages) == 0);
        }
        mf_u8 bad[MF_STATE_BYTES]; std::memcpy(bad, st, MF_STATE_BYTES);
        bad[5] = 8; bad[7] = mf_state_check(bad);              // out of range, check fixed
        CHECK(mf_state_read(bad, MF_STATE_BYTES, pages) == 0);
        std::memcpy(bad, st, MF_STATE_BYTES);
        bad[4] = 2; bad[7] = mf_state_check(bad);              // future version
        CHECK(mf_state_read(bad, MF_STATE_BYTES, pages) == 0);
        CHECK(pages[0] == 5 && pages[1] == 6);                 // failures wrote nothing
    }

    // v6 black layers: every factory blob validates, round-trips byte-identical,
    // a flipped byte is refused whole, undo carries both colours.
    {
        static mf_u8 b[MF_BLK_IMAGE], b2[MF_BLK_IMAGE], buf[MF_BLK_MOST];
        for (mf_u32 side = 0; side < 2; ++side) for (mf_u32 pg = 1; pg <= 3; ++pg) {
            const MfFactoryBlackPage* f = mf_factory_black(side, pg);
            CHECK(f && mf_blk_read(f->bytes, f->count, b) && mf_blk_sane(b) && !mf_blk_empty(b));
            mf_u32 n = mf_blk_write(b, buf);
            CHECK(n == f->count && std::memcmp(buf, f->bytes, n) == 0);
            buf[20] ^= 1; CHECK(mf_blk_read(buf, n, b2) == 0);
        }
        CHECK(!mf_factory_black(0, 0) && !mf_factory_black(1, 4));
        static MfHistory h2; mf_history_reset(&h2);
        static mf_u8 snap[MF_SNAP_BYTES], snap2[MF_SNAP_BYTES], so[MF_SNAP_BYTES];
        std::memset(snap, 0, sizeof snap); std::memset(snap2, 0, sizeof snap2);
        snap[MF_OBJECT_BYTES] = 60; snap2[MF_OBJECT_BYTES] = 72; snap2[16] = 53;
        mf_push_undo(&h2, snap);
        CHECK(mf_undo(&h2, snap2, so) == 1 && so[MF_OBJECT_BYTES] == 60 && so[16] == 0);
        CHECK(mf_redo(&h2, so, snap) == 1 && snap[MF_OBJECT_BYTES] == 72 && snap[16] == 53);
    }

    // v6.2: redo depth = undo depth (12 undos, redo walks every state),
    // swing outside the knob's 20..80 is clamped on read.
    {
        static MfHistory h3; mf_history_reset(&h3);
        static mf_u8 cur[MF_SNAP_BYTES], o[MF_SNAP_BYTES];
        for (mf_u32 i = 0; i < 16; ++i) { std::memset(cur, 0, sizeof cur); cur[16] = (mf_u8)i; mf_push_undo(&h3, cur); }
        std::memset(cur, 0, sizeof cur); cur[16] = 16;
        for (int i = 15; i >= 0; --i) { CHECK(mf_undo(&h3, cur, o) == 1 && o[16] == (mf_u8)i); std::memcpy(cur, o, sizeof cur); }
        for (mf_u32 i = 1; i <= 16; ++i) { CHECK(mf_redo(&h3, cur, o) == 1 && o[16] == (mf_u8)i); std::memcpy(cur, o, sizeof cur); }
        make_object(obj, 7);
        static mf_u8 buf2[MF_BANK_MOST];
        mf_put_word(obj, MF_SWING_AT, 100000);
        mf_u32 n = mf_bank_write(obj, buf2);
        static mf_u8 obj4[MF_OBJECT_BYTES]; make_object(obj4, 7);
        CHECK(mf_bank_read(buf2, n, obj4) == 1 && mf_word(obj4, MF_SWING_AT) == 80);
        mf_put_word(obj, MF_SWING_AT, 0);
        n = mf_bank_write(obj, buf2);
        CHECK(mf_bank_read(buf2, n, obj4) == 1 && mf_word(obj4, MF_SWING_AT) == 20);
    }

    if (failures) { std::printf("%d FAILURES\n", failures); return 1; }
    std::printf("all host tests pass\n");
    return 0;
}
