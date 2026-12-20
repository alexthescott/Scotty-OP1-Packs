// Middle Finger core: pure data operations on a FINGER sequencer object
// image (OS 1.7.3 layout, from the project's research notes:
// emulator/research/knowledge/os/other.md, seqbank precedent).
// No firmware addresses, no I/O, no division: this header compiles on the
// host for tests and freestanding on the unit unchanged.
//
// Object layout (0x754 bytes):
//   +0x00  class word 0x8490c110
//   +0x10  14 patterns x 64 cells, 128 bytes each: {note, velocity} bytes,
//          note 0xff = empty (empty velocity 127). Cell index = step*2+hand.
//   +0x710 14 length words (1..32)
//   +0x748 swing word, +0x74c play-mode word (0..2), +0x750 synth byte

#ifndef MF_CORE_H
#define MF_CORE_H

typedef unsigned int mf_u32;
typedef unsigned short mf_u16;
typedef unsigned char mf_u8;

enum {
    MF_OBJECT_BYTES = 0x754,
    MF_CLASS_WORD = 0x8490c110u,
    MF_SLOTS = 14,
    MF_CELLS = 64,                 // 32 steps x 2 hands
    MF_SLOT_BYTES = 128,
    MF_CELLS_AT = 0x10,
    MF_LENGTHS_AT = 0x710,
    MF_SWING_AT = 0x748,
    MF_PLAYMODE_AT = 0x74c,
    MF_SYNTH_AT = 0x750,
    MF_EMPTY = 0xff,
    MF_UNDO_DEPTH = 16,            // power of two: ring by mask
    MF_REDO_DEPTH = 16,               // = undo: redo never skips a state undo reached
    MF_BANKS = 8,
    // v6 black layer: 10 slots, same 128-byte cells + a length byte each.
    // Image = 10*128 cells then 10 lengths, padded to a word multiple.
    MF_BLK_SLOTS = 10,
    MF_BLK_LENGTHS_AT = 1280,
    MF_BLK_IMAGE = 1296,
    MF_SNAP_BYTES = 0x754 + 1296,   // object image + black image: one undo timeline
    MF_BLK_MAGIC = 0x4c42464du,     // "MFBL"
    MF_BLK_VERSION = 1,
    MF_BLK_MOST = 1952
};

static inline mf_u32 mf_word(const mf_u8* o, mf_u32 at) {
    return (mf_u32)o[at] | ((mf_u32)o[at + 1] << 8) | ((mf_u32)o[at + 2] << 16) | ((mf_u32)o[at + 3] << 24);
}
static inline void mf_put_word(mf_u8* o, mf_u32 at, mf_u32 v) {
    o[at] = (mf_u8)v; o[at + 1] = (mf_u8)(v >> 8); o[at + 2] = (mf_u8)(v >> 16); o[at + 3] = (mf_u8)(v >> 24);
}
static inline void mf_copy(mf_u8* to, const mf_u8* from, mf_u32 n) {
    for (mf_u32 i = 0; i < n; ++i) to[i] = from[i];
}
static inline int mf_equal(const mf_u8* a, const mf_u8* b, mf_u32 n) {
    for (mf_u32 i = 0; i < n; ++i) if (a[i] != b[i]) return 0;
    return 1;
}
// FNV-1a over the parts that carry musical state (cells, lengths, swing,
// play mode): the change detector's hash. Class word and synth byte are
// identity, not state, and stay out.
static inline mf_u32 mf_state_hash(const mf_u8* o) {
    mf_u32 h = 2166136261u;
    for (mf_u32 i = MF_CELLS_AT; i < MF_SYNTH_AT; ++i) { h ^= o[i]; h *= 16777619u; }
    return h;
}
// CRC-32 (IEEE, reflected) bitwise: 64 bytes of getter code, once.
static inline mf_u32 mf_crc32(const mf_u8* p, mf_u32 n) {
    mf_u32 crc = 0xffffffffu;
    for (mf_u32 i = 0; i < n; ++i) {
        crc ^= p[i];
        for (int b = 0; b < 8; ++b) crc = (crc >> 1) ^ (0xedb88320u & (mf_u32)-(int)(crc & 1u));
    }
    return crc ^ 0xffffffffu;
}
static inline int mf_object_sane(const mf_u8* o) {
    if (mf_word(o, 0) != (mf_u32)MF_CLASS_WORD) return 0;
    for (mf_u32 s = 0; s < (mf_u32)MF_SLOTS; ++s) {
        mf_u32 len = mf_word(o, MF_LENGTHS_AT + s * 4);
        if (len < 1 || len > 32) return 0;
    }
    if (mf_word(o, MF_PLAYMODE_AT) > 2) return 0;
    return 1;
}

// ---- snapshot stacks -------------------------------------------------------
// One side's (synth or drum) editing history. A snapshot is the stock
// object image followed by the black layer image (MF_SNAP_BYTES), so one
// timeline undoes whichever colour was touched last. `seen` is the last object
// state the pack observed; when the live object diverges from it through a
// stock edit, `seen` becomes an undo point. Middle Finger's own edits push
// explicitly before writing. Undo/redo swap whole object images, so a
// restore is byte-identical to the state it returns to.
struct MfHistory {
    mf_u8 undo[MF_UNDO_DEPTH][MF_SNAP_BYTES];
    mf_u8 redo[MF_REDO_DEPTH][MF_SNAP_BYTES];
    mf_u8 seen[MF_SNAP_BYTES];
    mf_u8 baseline[MF_SNAP_BYTES];   // state when the finger screen was entered
    mf_u32 undo_head;                  // next write slot in the ring
    mf_u32 undo_count;
    mf_u32 redo_count;                 // stack: redo[redo_count-1] is next
    mf_u32 have_seen;
    mf_u32 have_baseline;
    mf_u32 vary_seed;
};

static inline void mf_history_reset(MfHistory* h) {
    h->undo_head = 0; h->undo_count = 0; h->redo_count = 0;
    h->have_seen = 0; h->have_baseline = 0; h->vary_seed = 0x2545f491u;
}
// Page switch: history does not cross pages (undo would restore another
// page's set into this one). Seen/baseline are re-seeded by the caller.
static inline void mf_history_clear(MfHistory* h) {
    h->undo_head = 0; h->undo_count = 0; h->redo_count = 0;
}
// Push a state as an undo point; a fresh edit invalidates redo.
static inline void mf_push_undo(MfHistory* h, const mf_u8* state) {
    mf_copy(h->undo[h->undo_head], state, MF_SNAP_BYTES);
    h->undo_head = (h->undo_head + 1) & (MF_UNDO_DEPTH - 1);
    if (h->undo_count < (mf_u32)MF_UNDO_DEPTH) ++h->undo_count;
    h->redo_count = 0;
}
// Undo: current state goes to redo, newest undo point comes back in `out`.
// Returns 1 when a state was restored.
static inline int mf_undo(MfHistory* h, const mf_u8* current, mf_u8* out) {
    if (!h->undo_count) return 0;
    if (h->redo_count < (mf_u32)MF_REDO_DEPTH) {
        mf_copy(h->redo[h->redo_count], current, MF_SNAP_BYTES);
        ++h->redo_count;
    }
    h->undo_head = (h->undo_head + MF_UNDO_DEPTH - 1) & (MF_UNDO_DEPTH - 1);
    --h->undo_count;
    mf_copy(out, h->undo[h->undo_head], MF_SNAP_BYTES);
    return 1;
}
static inline int mf_redo(MfHistory* h, const mf_u8* current, mf_u8* out) {
    if (!h->redo_count) return 0;
    mf_copy(h->undo[h->undo_head], current, MF_SNAP_BYTES);
    h->undo_head = (h->undo_head + 1) & (MF_UNDO_DEPTH - 1);
    if (h->undo_count < (mf_u32)MF_UNDO_DEPTH) ++h->undo_count;
    --h->redo_count;
    mf_copy(out, h->redo[h->redo_count], MF_SNAP_BYTES);
    return 1;
}

// ---- slot operations -------------------------------------------------------
static inline mf_u8* mf_slot(mf_u8* o, mf_u32 slot) { return o + MF_CELLS_AT + slot * MF_SLOT_BYTES; }
static inline const mf_u8* mf_slot_c(const mf_u8* o, mf_u32 slot) { return o + MF_CELLS_AT + slot * MF_SLOT_BYTES; }

static inline void mf_copy_slot(mf_u8* o, mf_u32 from, mf_u32 to) {
    if (from == to) return;
    mf_copy(mf_slot(o, to), mf_slot_c(o, from), MF_SLOT_BYTES);
    mf_put_word(o, MF_LENGTHS_AT + to * 4, mf_word(o, MF_LENGTHS_AT + from * 4));
}
// Restore one slot (cells + length) from a snapshot image.
static inline void mf_restore_slot(mf_u8* o, const mf_u8* image, mf_u32 slot) {
    mf_copy(mf_slot(o, slot), mf_slot_c(image, slot), MF_SLOT_BYTES);
    mf_put_word(o, MF_LENGTHS_AT + slot * 4, mf_word(image, MF_LENGTHS_AT + slot * 4));
}
static inline mf_u32 mf_slot_notes(const mf_u8* o, mf_u32 slot) {
    const mf_u8* c = mf_slot_c(o, slot);
    mf_u32 n = 0;
    for (mf_u32 i = 0; i < (mf_u32)MF_CELLS; ++i) if (c[i * 2] != MF_EMPTY) ++n;
    return n;
}

// Duplicate-and-vary, in place on one slot: a deterministic musical
// mutation seeded per call. Rotates the pattern by a few steps, drops
// about one note in eight, ghosts a few existing pitches into empty
// steps at low velocity, and jitters velocities. Length is kept.
// Returns 1 when the slot changed (an empty slot is left alone).
static inline mf_u32 mf_rand(mf_u32* s) {
    mf_u32 x = *s;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}
static inline mf_u32 mf_cells_notes(const mf_u8* c) {
    mf_u32 n = 0;
    for (mf_u32 i = 0; i < (mf_u32)MF_CELLS; ++i) if (c[i * 2] != MF_EMPTY) ++n;
    return n;
}
static inline int mf_vary_cells(mf_u8* cells, mf_u32 len, mf_u32* seed) {
    if (len < 2 || len > 32) return 0;
    if (!mf_cells_notes(cells)) return 0;
    mf_u8 before[MF_SLOT_BYTES];
    mf_u8 work[MF_SLOT_BYTES];
    mf_copy(before, cells, MF_SLOT_BYTES);
    for (mf_u32 i = 0; i < (mf_u32)MF_SLOT_BYTES; ++i) work[i] = MF_EMPTY;
    for (mf_u32 i = 1; i < (mf_u32)MF_SLOT_BYTES; i += 2) work[i] = 127;
    // rotate by 1..len-1 steps (both hands move together)
    mf_u32 rot = 1 + (mf_rand(seed) & 31u);
    while (rot >= len) rot -= len;              // rot < len, no division
    if (!rot) rot = 1;
    for (mf_u32 step = 0; step < len; ++step) {
        mf_u32 to = step + rot;
        if (to >= len) to -= len;
        for (mf_u32 hand = 0; hand < 2; ++hand) {
            const mf_u8* c = before + (step * 2 + hand) * 2;
            if (c[0] == MF_EMPTY) continue;
            if ((mf_rand(seed) & 7u) == 0) continue;    // drop ~1 in 8
            mf_u8* d = work + (to * 2 + hand) * 2;
            d[0] = c[0];
            int v = (int)c[1] + (int)(mf_rand(seed) & 15u) - 8;
            d[1] = (mf_u8)(v < 1 ? 1 : v > 127 ? 127 : v);
        }
    }
    // ghost notes: existing pitches into a few empty steps, quiet
    mf_u8 pitches[MF_CELLS];
    mf_u32 np = 0;
    for (mf_u32 i = 0; i < (mf_u32)MF_CELLS; ++i)
        if (before[i * 2] != MF_EMPTY && np < (mf_u32)MF_CELLS) pitches[np++] = before[i * 2];
    mf_u32 ghosts = 1 + (mf_rand(seed) & 3u);
    for (mf_u32 g = 0; g < ghosts && np; ++g) {
        mf_u32 step = mf_rand(seed) & 31u;
        while (step >= len) step -= len;
        mf_u8* d = work + (step * 2) * 2;
        if (d[0] != MF_EMPTY) continue;
        mf_u32 pick = mf_rand(seed) & 63u;
        while (pick >= np) pick -= np;
        d[0] = pitches[pick];
        d[1] = (mf_u8)(24 + (mf_rand(seed) & 31u));
    }
    // cells past the length keep whatever the slot held (stock does the same)
    for (mf_u32 step = len; step < 32; ++step)
        for (mf_u32 hand = 0; hand < 2; ++hand) {
            mf_u32 at = (step * 2 + hand) * 2;
            work[at] = before[at]; work[at + 1] = before[at + 1];
        }
    if (mf_equal(work, before, MF_SLOT_BYTES)) return 0;
    mf_copy(cells, work, MF_SLOT_BYTES);
    return 1;
}
static inline int mf_vary_slot(mf_u8* o, mf_u32 slot, mf_u32* seed) {
    return mf_vary_cells(mf_slot(o, slot), mf_word(o, MF_LENGTHS_AT + slot * 4), seed);
}

// A page is empty when no slot holds a note in any cell (past-length
// cells included, so anything a player left there counts). Swing,
// lengths and play mode are performance settings, not content.
static inline int mf_page_empty(const mf_u8* o) {
    for (mf_u32 s = 0; s < (mf_u32)MF_SLOTS; ++s)
        if (mf_slot_notes(o, s)) return 0;
    return 1;
}

// An empty page's set: every slot cleared, lengths 16; swing and play
// mode keep the object's current values (they are performance settings,
// not page content the player expects to jump).
static inline void mf_clear_set(mf_u8* o) {
    for (mf_u32 s = 0; s < (mf_u32)MF_SLOTS; ++s) {
        mf_u8* c = mf_slot(o, s);
        for (mf_u32 i = 0; i < (mf_u32)MF_CELLS; ++i) { c[i * 2] = MF_EMPTY; c[i * 2 + 1] = 127; }
        mf_put_word(o, MF_LENGTHS_AT + s * 4, 16);
    }
}

// ---- bank files ------------------------------------------------------------
// Sparse whole-object file: "MFBN", version, play mode, swing, 14 length
// bytes, then per slot a count and that many {cell, note, velocity}.
// Largest: 28 + 14 * (1 + 64*3) = 2726 bytes.
enum { MF_BANK_MAGIC = 0x4e42464du /* "MFBN" */, MF_BANK_VERSION = 1, MF_BANK_MOST = 2730 };

static inline mf_u32 mf_bank_write(const mf_u8* o, mf_u8* out) {
    mf_u32 at = 0;
    mf_put_word(out, at, MF_BANK_MAGIC); at += 4;
    out[at++] = MF_BANK_VERSION;
    out[at++] = (mf_u8)mf_word(o, MF_PLAYMODE_AT);
    out[at++] = 0; out[at++] = 0;
    mf_put_word(out, at, mf_word(o, MF_SWING_AT)); at += 4;
    for (mf_u32 s = 0; s < (mf_u32)MF_SLOTS; ++s) out[at++] = (mf_u8)mf_word(o, MF_LENGTHS_AT + s * 4);
    out[at++] = 0; out[at++] = 0;
    for (mf_u32 s = 0; s < (mf_u32)MF_SLOTS; ++s) {
        const mf_u8* c = mf_slot_c(o, s);
        mf_u32 count_at = at++;
        mf_u32 n = 0;
        for (mf_u32 i = 0; i < (mf_u32)MF_CELLS; ++i) {
            if (c[i * 2] == MF_EMPTY) continue;
            out[at++] = (mf_u8)i; out[at++] = c[i * 2]; out[at++] = c[i * 2 + 1];
            ++n;
        }
        out[count_at] = (mf_u8)n;
    }
    return at;
}
// Read a bank file into an object image (identity bytes untouched).
// Validates everything before writing anything; returns 1 on success.
static inline int mf_bank_read(const mf_u8* in, mf_u32 bytes, mf_u8* o) {
    if (bytes < 28 || bytes > (mf_u32)MF_BANK_MOST) return 0;
    if (mf_word(in, 0) != (mf_u32)MF_BANK_MAGIC || in[4] != MF_BANK_VERSION) return 0;
    if (in[5] > 2) return 0;
    for (mf_u32 s = 0; s < (mf_u32)MF_SLOTS; ++s)
        if (in[12 + s] < 1 || in[12 + s] > 32) return 0;
    mf_u32 at = 28;
    for (mf_u32 s = 0; s < (mf_u32)MF_SLOTS; ++s) {
        if (at >= bytes) return 0;
        mf_u32 n = in[at++];
        if (n > (mf_u32)MF_CELLS || at + n * 3 > bytes) return 0;
        for (mf_u32 i = 0; i < n; ++i) {
            if (in[at + i * 3] >= (mf_u32)MF_CELLS) return 0;
            if (in[at + i * 3 + 1] == MF_EMPTY || in[at + i * 3 + 1] > 127) return 0;
            if (in[at + i * 3 + 2] > 127) return 0;
        }
        at += n * 3;
    }
    if (at != bytes) return 0;
    mf_put_word(o, MF_PLAYMODE_AT, in[5]);
    {   // swing is a knob value, 20..80 on the unit: a file outside it
        // (corrupt or hand-made) is clamped, never a frozen page
        mf_u32 swing = mf_word(in, 8);
        mf_put_word(o, MF_SWING_AT, swing < 20 ? 20 : swing > 80 ? 80 : swing);
    }
    for (mf_u32 s = 0; s < (mf_u32)MF_SLOTS; ++s) {
        mf_put_word(o, MF_LENGTHS_AT + s * 4, in[12 + s]);
        mf_u8* c = mf_slot(o, s);
        for (mf_u32 i = 0; i < (mf_u32)MF_CELLS; ++i) { c[i * 2] = MF_EMPTY; c[i * 2 + 1] = 127; }
    }
    at = 28;
    for (mf_u32 s = 0; s < (mf_u32)MF_SLOTS; ++s) {
        mf_u32 n = in[at++];
        mf_u8* c = mf_slot(o, s);
        for (mf_u32 i = 0; i < n; ++i) {
            mf_u32 cell = in[at++];
            c[cell * 2] = in[at++];
            c[cell * 2 + 1] = in[at++];
        }
    }
    return 1;
}

// ---- current-page state ----------------------------------------------------
// Which page each side's live set is. Without this the pack assumed page 1
// at every boot, so leaving the unit on another page and power cycling made
// the next page switch autosave that page's set over page 1's file. Eight
// bytes in the pack folder (state.mfs): "MFPS", version, drum page, synth
// page, and a check byte. Written (atomically, by the base) on every page
// switch before the target set is committed, so a switch whose state cannot
// be written is refused rather than half-done; read once at the first finger
// screen of a boot. Absent = a fresh install, both sides page 1, which is
// what the live stock sets are. Present but invalid is NOT page 1: the
// caller refuses page switches until the file is dealt with, since guessing
// is the bug this file exists to fix.
enum { MF_STATE_BYTES = 8, MF_STATE_VERSION = 1 };

static inline mf_u8 mf_state_check(const mf_u8* in) {
    mf_u32 s = 0x5a;
    for (mf_u32 i = 0; i < 7; ++i) s = (s * 31u) ^ in[i];
    return (mf_u8)s;
}
static inline void mf_state_write(mf_u32 drum, mf_u32 synth, mf_u8* out) {
    out[0] = 'M'; out[1] = 'F'; out[2] = 'P'; out[3] = 'S';
    out[4] = MF_STATE_VERSION;
    out[5] = (mf_u8)(drum & (MF_BANKS - 1));
    out[6] = (mf_u8)(synth & (MF_BANKS - 1));
    out[7] = mf_state_check(out);
}
// 1 when the file is exactly a state this pack wrote; pages[] untouched else.
static inline int mf_state_read(const mf_u8* in, mf_u32 bytes, mf_u32* pages) {
    if (bytes != (mf_u32)MF_STATE_BYTES) return 0;
    if (in[0] != 'M' || in[1] != 'F' || in[2] != 'P' || in[3] != 'S') return 0;
    if (in[4] != MF_STATE_VERSION) return 0;
    if (in[5] >= MF_BANKS || in[6] >= MF_BANKS) return 0;
    if (in[7] != mf_state_check(in)) return 0;
    pages[0] = in[5];
    pages[1] = in[6];
    return 1;
}


// ---- black layer (v6) ------------------------------------------------------
// Image: 10 x 128-byte cells (identical format to a white slot), then 10
// length bytes at MF_BLK_LENGTHS_AT. File: "MFBL", version, slots, 2 spare,
// 10 length bytes, per slot a count and {cell, note, velocity}, CRC-32 LE
// trailer over every preceding byte. No swing / play mode: the stock object
// owns them. This is also the factory blob format (mf_factory_black.h), so
// one validator reads factory and disk alike.
static inline mf_u8* mf_blk_slot(mf_u8* b, mf_u32 s) { return b + s * MF_SLOT_BYTES; }
static inline const mf_u8* mf_blk_slot_c(const mf_u8* b, mf_u32 s) { return b + s * MF_SLOT_BYTES; }
static inline void mf_blk_clear(mf_u8* b) {
    for (mf_u32 s = 0; s < (mf_u32)MF_BLK_SLOTS; ++s) {
        mf_u8* c = mf_blk_slot(b, s);
        for (mf_u32 i = 0; i < (mf_u32)MF_CELLS; ++i) { c[i * 2] = MF_EMPTY; c[i * 2 + 1] = 127; }
        b[MF_BLK_LENGTHS_AT + s] = 16;
    }
    for (mf_u32 i = MF_BLK_LENGTHS_AT + MF_BLK_SLOTS; i < (mf_u32)MF_BLK_IMAGE; ++i) b[i] = 0;
}
static inline int mf_blk_empty(const mf_u8* b) {
    for (mf_u32 s = 0; s < (mf_u32)MF_BLK_SLOTS; ++s)
        if (mf_cells_notes(mf_blk_slot_c(b, s))) return 0;
    return 1;
}
static inline int mf_blk_sane(const mf_u8* b) {
    for (mf_u32 s = 0; s < (mf_u32)MF_BLK_SLOTS; ++s) {
        if (b[MF_BLK_LENGTHS_AT + s] < 1 || b[MF_BLK_LENGTHS_AT + s] > 32) return 0;
        const mf_u8* c = mf_blk_slot_c(b, s);
        for (mf_u32 i = 0; i < (mf_u32)MF_CELLS; ++i)
            if (c[i * 2] != MF_EMPTY && (c[i * 2] > 127 || c[i * 2 + 1] > 127)) return 0;
    }
    return 1;
}
static inline mf_u32 mf_blk_write(const mf_u8* b, mf_u8* out) {
    mf_put_word(out, 0, MF_BLK_MAGIC);
    out[4] = MF_BLK_VERSION; out[5] = MF_BLK_SLOTS; out[6] = 0; out[7] = 0;
    for (mf_u32 s = 0; s < (mf_u32)MF_BLK_SLOTS; ++s) out[8 + s] = b[MF_BLK_LENGTHS_AT + s];
    mf_u32 at = 18;
    for (mf_u32 s = 0; s < (mf_u32)MF_BLK_SLOTS; ++s) {
        const mf_u8* c = mf_blk_slot_c(b, s);
        mf_u32 count_at = at++, n = 0;
        for (mf_u32 i = 0; i < (mf_u32)MF_CELLS; ++i) {
            if (c[i * 2] == MF_EMPTY) continue;
            out[at++] = (mf_u8)i; out[at++] = c[i * 2]; out[at++] = c[i * 2 + 1]; ++n;
        }
        out[count_at] = (mf_u8)n;
    }
    mf_put_word(out, at, mf_crc32(out, at));
    return at + 4;
}
// All-or-nothing: validates everything (CRC included) before writing.
static inline int mf_blk_read(const mf_u8* in, mf_u32 bytes, mf_u8* b) {
    if (bytes < 18 + 10 + 4 || bytes > (mf_u32)MF_BLK_MOST) return 0;
    if (mf_word(in, 0) != (mf_u32)MF_BLK_MAGIC || in[4] != MF_BLK_VERSION || in[5] != MF_BLK_SLOTS) return 0;
    if (mf_crc32(in, bytes - 4) != mf_word(in, bytes - 4)) return 0;
    for (mf_u32 s = 0; s < (mf_u32)MF_BLK_SLOTS; ++s)
        if (in[8 + s] < 1 || in[8 + s] > 32) return 0;
    mf_u32 at = 18;
    for (mf_u32 s = 0; s < (mf_u32)MF_BLK_SLOTS; ++s) {
        if (at >= bytes - 4) return 0;
        mf_u32 n = in[at++];
        if (n > (mf_u32)MF_CELLS || at + n * 3 > bytes - 4) return 0;
        for (mf_u32 i = 0; i < n; ++i) {
            if (in[at + i * 3] >= (mf_u32)MF_CELLS) return 0;
            if (in[at + i * 3 + 1] > 127 || in[at + i * 3 + 2] > 127) return 0;
        }
        at += n * 3;
    }
    if (at != bytes - 4) return 0;
    mf_blk_clear(b);
    for (mf_u32 s = 0; s < (mf_u32)MF_BLK_SLOTS; ++s) b[MF_BLK_LENGTHS_AT + s] = in[8 + s];
    at = 18;
    for (mf_u32 s = 0; s < (mf_u32)MF_BLK_SLOTS; ++s) {
        mf_u32 n = in[at++];
        mf_u8* c = mf_blk_slot(b, s);
        for (mf_u32 i = 0; i < n; ++i) { mf_u32 cell = in[at++]; c[cell * 2] = in[at++]; c[cell * 2 + 1] = in[at++]; }
    }
    return 1;
}

#endif
