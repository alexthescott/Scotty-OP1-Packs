// Middle Finger v6.5 CANDIDATE (not shipped): v6.4 plus the HELP CRC
// gate. The frame's interface check is published to the input as one
// word (in_checked); plain HELP on FINGER is taken only when it passed.
// Before the first frame, and forever on a mismatch, HELP goes on to
// later packs and stock instead of being eaten silently by an inert
// pack. The check itself stays in the frame: no CRC, logging or firmware
// call is added to the input (audio/key thread rules). HELP's up is
// eaten only when its down was taken here (in_help_taken), so a down
// yielded to stock/seqbank never leaves an up for us to swallow. The
// rest of the input was already inert-safe: turns, ops and pattern keys
// hang off in_finger/in_gate/in_help, which a refused frame never sets,
// and shift is only SEEN (watched, passed on).
//
// MF_SEQBANK_PASSTHROUGH (default 0; the separate prototype build sets
// it): when seqbank is detected -- weak import of op1f_seqbank_browse,
// address tested only, never called -- blue click while HELP is held
// arms a hand-off (footer names it, click again or any op cancels);
// releasing HELP closes this overlay, waits for the plain FINGER screen
// with borrows restored, then posts one synthetic HELP tap that this
// input is told to ignore, so seqbank, next in filename order, opens
// its own FINGER bank. While another pack's page is up the gate is
// closed and nothing is painted. See the candidate README for what the
// emulator did and did not prove.
//
// v6.4: 24 held FINGER pattern keys, any two at once, in the
// stock sequencer itself (OS 1.7.3, base 76+). No patch site, no own clock,
// no own player.
//
// Black keys are patterns exactly like white keys. On a black key down the
// pack borrows an unheld white slot (empty preferred), saves its cells and
// length, writes the black pattern in inside op1f_mask, and posts that white
// key to the firmware key queue (public endless-midi precedent). Stock FINGER
// then does clock, swing, JOIN/REPLACE/FILL-IN, restart-on-first-key, tape
// sync, count-in, note-offs and the monkeys. Measured limits, stock's own:
// the player plays TWO patterns total (a third key evicts one, white or
// black alike), and the page play mode governs black keys too -- in FILL-IN
// a black key plays one loop and must be re-pressed, as stock. On release
// the white key-up is posted and the slot restored byte-identical a few
// frames later. The saver's dirty byte is taken over while any slot is
// borrowed (cleared each frame, remembered, re-marked after the last
// restore) so a pending autosave cannot persist a borrowed slot; the
// residual race is a knob turn saved inside one frame, bounded to a power
// cut in that window (loom has the same class).
//
// Where blacks play: wherever stock finger keys play. The gate is the
// firmware's own words (public base interfaces): current instrument's
// sequencer type == FINGER and its on-byte set, not changing, no disk mode,
// and the side has been seen on the finger screen this boot (turning FINGER
// on shows that screen, so this costs nothing and means the getter is never
// the first caller off-screen -- the save-registry race stays avoided).
// Proven in the emulator on finger, synth, mixer and tape screens, including
// a black-key-first REC take that records and plays back (probe/).
//
// Operations live only under HELP (finger screen), same ten keys and order
// as v5.1: down previews with the target named, release acts, releasing
// HELP first cancels. Keys already down when HELP goes down stay musical.
// Mutating ops first release any borrowed slots (held black keys do not
// retrigger until re-pressed), so no op ever writes a swapped object.
// Selection is the last pattern key touched, white or black, per side.
// Shift edits the selected slot: white selected passes through to stock
// untouched; black selected, shift+note inserts at the cursor (exact key
// pitch from the firmware's note record, octave included; free hand, then
// the second hand; cursor advances, wrapping at the length), shift+blue
// moves the cursor (2 detents a step, as measured stock), shift+blue click
// erases the cursor step, plain grey sets the black length. While a slot is
// borrowed, stock shift-insert and the grey knob are refused for a white
// selection (stock's selected slot may be the borrowed one).
//
// Storage: white files unchanged (page{side}{n}.mfb, state.mfs, live set in
// user/op1.json). Blacks are companions black{side}{n}.mfb (MFBL, CRC
// trailer, mf_core.h), write-through debounced ~1 s from the frame thread
// (deferred while tape records or disk mode is open), and saved with the
// white page as a pair on a page switch. Banks are per side now
// (bank/bbank{side}{n}.mfb; an old bank{n}.mfb loads white-only). Seeding
// is per layer: on pages 2-4 an absent-or-noteless white or black layer
// seeds factory independently, one note makes that layer the player's, an
// invalid file loads empty and is never seeded over. Page 1 blacks are
// empty and the player's; pages 5-8 user. Hold RESTORE under HELP resets
// both layers of a factory page, one undo point. Undo is one timeline of
// object+black snapshots (16/16 a side); the change detector sees the
// LOGICAL object (borrowed slots masked back to their saved cells), so a
// swap is never an edit. Page unknown (invalid state.mfs): blacks inert,
// switches refused, as v5.1.
//
// Visual: v5.1 edge rulers, a dot edit strip while shift is held with a
// black slot selected, and the HELP overlay (SVG text in the firmware's
// letters) naming ops, black patterns and stock basics. The highlighted
// pattern is stock's own keyboard highlight, black keys included (v6.3
// below); the monkeys and grid stay stock's, showing the borrowed slot
// the pattern is sounding in.
//
// v6.1, the borrowed-key release window: a physical white press on a
// borrowed slot used to be refused and dropped, so releasing a black key
// and pressing that white inside the restore window (measured silent at
// 20/40/70 ms gaps, clear by 120 ms) swallowed the press for as long as
// the key was held. The press is now owed, with its velocity and side, and
// replayed as a synthetic key in the frame the slot is restored (before
// any black can re-borrow it) -- only if the key is still physically held:
// a tap that already ended fires nothing, and its up is swallowed too, so
// it cannot stop the black pattern still sounding in that slot. A white
// pressed before the synthetic up has been seen -- while the black is
// still held, or in the first frame or so after it -- is NOT replayed.
// The base sends an up where its down went, so taking that press means
// the synthetic up is told to this pack and never reaches stock: stock
// carries the key through the restore itself, the physical up (which
// this pack is then never told) stops it, and a duplicate synthetic down
// kills the pattern being carried, all measured. Such a slot is marked
// carried and borrowed again only as a last resort, since its release
// is invisible here; pressing the key again clears the mark. Only a
// press after the synthetic up was seen, which stock has definitely
// stopped, is owed. A replayed key's physical up likewise comes only to
// this pack, so it is always converted to a synthetic up in the same
// queue (measured stuck without it, and stuck again if that up is
// expected back: with no watcher and no owner, the pack is never told
// it). in_up_told tracks exactly that -- whether the base will call this
// pack on a white key's next up -- so a synthetic up is expected only
// when it will be told; when it will not (a tap on the borrowed key
// cleared the watch), the up goes straight to stock and is marked seen
// at posting instead of leaving the restore to the slow fallback.
// Restore timing itself is
// unchanged: the safety margins stay, the replayed press just arrives at
// restore instead of never.
//
// v6.2, the adversarial-battery escapes (battery-2026-12-19):
//
// Guests. A borrowed white key pressed second was dead (35 of 211 keys in
// a factory soak): stock already had that slot down. The black now keeps
// its slot and phase and the white pattern, from the borrow's saved
// cells, guests in another free slot as the key just pressed, chains
// included, so any two of 24 sound in any order under stock's own mode
// (JOIN two at once; REPLACE/FILL-IN take over, as stock). Slot choice
// avoids held, borrowed, carried and possibly-HOLD-latched slots, in
// that order of last resort; no slot at all (every slot borrowed, held
// or latched) suppresses the key until re-press. Ownership: a taken
// physical white's up comes only here, so synthetic downs for its slot
// are followed by a taken recapture down and synthetic ups are posted
// twice (first consumed here, second stock's), all in queue order. A
// guest leaves stock's selected slot pointing at the guest slot, so
// stock shift/grey edits are refused while selection diverges and one
// blanked tap of the selected slot resyncs it when fully idle (never
// while recording).
//
// HOLD works, and stays stock's. Plain orange turn / orange click on the
// finger screen are observed, never taken. A black or guest let go under
// HOLD is kept in its slot: stock latches, evicts and un-latches it on
// re-tap exactly as a white, and the entry stays until HOLD goes off
// (which stops stock's player, held keys included, measured; held keys
// are suppressed until re-pressed). Mutating HELP ops are refused while
// HOLD is on and a slot is borrowed ("HOLD OFF FIRST"; COPY still
// works), because stock may have that slot latched and a down meant to
// stop it could start an evicted pattern. Kept slots are journalled
// (held<side>0.mfj) and put back next boot, since stock autosaves its
// object with the swap in it; a power cut mid-hold, not latched, keeps
// v6.1's stated risk. Normal whites stock may have latched are avoided
// as borrow slots unless nothing else is free.
//
// Shift can never be raced: synthetic downs are pending until shift and
// HELP are clear, posted in press order, and a down dispatch still finds
// under shift is swallowed by the input and re-posted, so no phantom
// insert lands in any pattern. A tap that begins and ends under shift
// may stay silent; a key still held when shift clears sounds then.
//
// Data: a legacy white-only bank, or a missing black companion, keeps
// the live black layer exactly; redo depth equals undo (16); a coalesced
// edit clears redo and an edit after undo/redo gets its own undo point;
// swing is clamped to the knob's 20..80 on read; an unreadable white
// file is preserved byte-for-byte on switch-away, like black, until a
// real edit replaces it. With seqbank also installed, this pack's HELP
// wins on the FINGER screen, so seqbank's HELP genres are unreachable
// there (documented, not fixable from one side).
//
// v6.3, the stock keyboard highlight (Alex, hardware: "why reinvent the
// indicator ... we should do what is already done for the white keys").
// The v6.2 tick row is gone, and with it the glance at which blacks are
// empty, which are sounding together, and whether a black edit is still
// unsaved. In its place exactly one pattern is highlighted in stock's
// language: a white key's pill filled bone, a black key's own ellipse
// recoloured bone, and stock's half dot on the side the key is on. Stock
// was measured first, stock-only: one pill lit always, the last key down
// wins, held and released pixel-identical, no blink, an empty key lights,
// releasing the lit key while another is held reverts to the other, and
// the keyboard is otherwise static (synth and drum pixel-identical, rail
// constant in every state shot). So the pack does not need to know which
// pill stock lit -- borrowed, guest, latched, boot or reverted, it cannot
// always know -- it repaints the dynamic pixels every finger frame from
// templates measured off stock screenshots (mf_stock_keys.h): all seven
// pills, the other dot place black, then the one ellipse if black and
// the one dot. Pills and dots are stock pixels verbatim; the ellipse is
// stock's geometry and anti-aliased fringe recoloured, so a fringe pixel
// may sit one 565 step from the firmware rasteriser's own bone ellipse.
// Painting only while the gate is open on the finger screen leaves the
// seq-off notice, popups and an unknown page stock's exactly.
//
// Display key, per side, in the input: the last pattern key down, and on
// releasing it the most recent key still held, if any -- stock's rule for
// the one or two keys stock actually plays. The selection is that key,
// because stock's is: measured stock-only, a shift insert after a
// release-revert lands in the reverted slot, not the last key touched, so
// a highlight that reverted while the shift/op target stayed behind would
// lie about what an edit hits. That is the one behaviour change from
// v6.2 (selection was last-touched); the player, borrows, guests, HOLD,
// files and every op are untouched, and a white selection stock's own
// last down no longer names simply takes the guest divergence path --
// edits refused while keys are held, one blanked tap resyncs when idle.
// Stated deviations from stock: with three or more keys held, releasing
// the last reverts to the most recent remaining, where stock skips the
// evicted joiner and reverts to the first key; re-tapping a HOLD-latched
// key to stop it highlights (and selects) that key, where stock keeps the
// previous highlight; a carried white (v6.1's invisible release) is not
// in the held set, so releasing a later key does not revert to it. VARY,
// the one op that moves the
// selection without a key, moves the highlight with it. Boot highlights
// the first white a side, stock's measured boot key; the first key down
// takes over. A black highlighted on one side does not follow to the
// other: each side keeps its own key, as it keeps its own selection.
//
// v6.4, both held keys lit (Alex, on seeing v6.3's both-held shot:
// "Light both held keys"). Selection is v6.3's exactly -- last down,
// release-revert, edit/op target untouched -- and at rest it is the one
// key lit, as stock. While patterns are engaged the lit set is stock's
// player, measured in the emulator before building (held-keys/
// probe_modes.txt), not a clock scrape: JOIN is primary + latest joiner
// (a third key evicts the joiner, the evicted key does not return on
// release, releasing the primary promotes the joiner); REPLACE is the
// last key down alone (releasing it is silence, no return); FILL-IN is
// primary + the fill key while it is held (lit = engaged: the fill
// sounds one loop and the pack does not know the loop boundary, so it
// stays lit until released). HOLD latches that set -- re-tap un-latches
// (joiner promoted), HOLD off clears it, a FILL-IN joiner is never
// latched past its release, measured. Empty whites engage stock's
// player and count; an empty black is never posted to stock, so it
// lights while held without evicting anything. A carried white (release
// invisible) cannot enter the set; alone it still lights as selection.
// The stock keyboard folds two halves onto seven pills / five ellipses,
// so a cross-half pair lights both positions and BOTH stock half dots:
// exact when the positions coincide, and when they differ it says both
// halves and both positions but not which key is in which half. No new
// glyph, no colour but stock bone; held and selected are not told apart
// while playing. Mode is the object's own play-mode word, published by
// the frame; changing mode or page mid-hold, ops that stop borrows, and
// a key stock never got (slot exhaustion) can leave the set describing
// the keys as pressed until they are released.
//
// Recovery: Help-key safe start and delete the pack; white patterns live in
// the unit's own op1.json, black files are orphans stock ignores.

#include "build_r6e_card.h"
#include "mf_core.h"
#include "mf_factory.h"
#include "mf_factory_black.h"
#include "mf_stock_keys.h"

typedef unsigned int u32;
typedef unsigned char u8;

enum { SCREEN_FINGER = 54, FOLDER = 0, FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36 };
enum { COALESCE_MS = 700, FLASH_MS = 600, PERIOD_FRAMES = 256, HOLD_MS = 900, WRITE_QUIET_MS = 1000 };

static const u8 WHITE_KEYS[14] = { 39, 40, 41, 42, 28, 29, 30, 31, 48, 49, 50, 51, 52, 53 };
static const u8 BLACK_KEYS[10] = { 13, 14, 15, 32, 22, 23, 24, 25, 26, 27 };
// The 24 piano keys in chromatic order F..E (index = semitones above 53).
static const u8 CHROM_KEYS[24] = { 39,13,40,14,41,15,42,28,32,29,22,30,31,23,48,24,49,25,50,51,26,52,27,53 };
static const char* const SLOT_NAMES[24] = {
    "F","G","A","B","C","D","E","F2","G2","A2","B2","C2","D2","E2",
    "F#","G#","A#","C#","D#","F#2","G#2","A#2","C#2","D#2" };
enum { ACT_NONE = 0, ACT_UNDO, ACT_REDO, ACT_COPY, ACT_PASTE, ACT_VARY,
       ACT_RESTORE, ACT_PAGE_PREV, ACT_PAGE_NEXT, ACT_BANK_SAVE, ACT_BANK_LOAD };

// Firmware interfaces (OS 1.7.3 only; public open-field research / base).
// Getter, key queue and wake are CRC-gated before first use; the type/on/
// instrument words are the base's own documented reads.
typedef void* (*GetterFn)(void);
typedef void (*MarkFn)(void*);
typedef void (*PostFn)(const u32*);
typedef void (*WakeFn)();
struct NoteRecord { u32 note, velocity, third, fourth; };
typedef NoteRecord (*NoteRecordFn)(int, int);
enum { GETTER_AT = 0x8fc9bed8u, MARK_AT = 0x8fca1ed2u, GETTER_CRC = 0xf2cc27bau,
       POST_AT = 0x8c0b2794u, WAKE_AT = 0x8c0b2530u,
       POST_CRC = 0xf633d81bu, WAKE_CRC = 0xe633864fu,
       NOTE_RECORD_AT = 0x8f007d68u };
enum : u32 { W_INSTRUMENT = 0x84d21088u, W_TYPES = 0x84d1ccccu, W_CHANGING = 0x84d1ccd4u,
             W_ON_DRUM = 0x84d1ccc8u, W_ON_SYNTH = 0x84d1ccc9u, W_REC = 0x848ce528u };
enum { TYPE_FINGER = 3, KEY_HELP = 0, KEY_SHIFT = 38, KEY_BLUE_CLICK = 54 };

#ifndef MF_SEQBANK_PASSTHROUGH
#define MF_SEQBANK_PASSTHROUGH 0
#endif
#if MF_SEQBANK_PASSTHROUGH
// seqbank's published offer to other packs. Address only: the signature
// is unpublished and this pack never calls it. 0 when seqbank is absent.
extern "C" const unsigned op1f_seqbank_browse OP1F_NAMED("op1f_seqbank_browse") __attribute__((weak));
#endif

static const char LOG_FILE[] = "op1f/middlefinger.cpp";
static const unsigned INK = OP1F_COLOUR(0xcd, 0xd0, 0xc2);
static const unsigned DIM = OP1F_COLOUR(0x37, 0x3d, 0x42);
static const unsigned RED = OP1F_COLOUR(0xe5, 0x28, 0x17);
static const unsigned OCHRE = OP1F_COLOUR(0xad, 0x89, 0x59);
static const unsigned BLACK = OP1F_COLOUR(0, 0, 0);

extern "C" const Op1fCard op1f_card_middle_finger OP1F_NAMED("op1f_card_middle_finger");

// Written by input, read by frame (and the gate words the other way):
// single words only, plus one small insert ring.
static volatile u32 in_gate, in_gate_side, in_finger, in_black_sel;
static volatile u32 in_help, in_preview;          // preview = action 1..10 under HELP
static volatile u32 in_checked, in_help_taken;    // frame CRC verdict (1 pass 2 refused) / HELP down was ours
#if MF_SEQBANK_PASSTHROUGH
static volatile u32 in_seqbank, in_sb_armed, in_sb_pending, in_ignore_help, in_sb_ignored;
#endif
static volatile u32 in_action;                    // released op + sequence in high bits
static volatile u32 in_black_held, in_white_phys, in_borrowed, in_releasing;
static volatile u32 in_white_taken, in_white_home;  // physical white down ours / home has a guest or replay
static volatile u32 in_black_vel[10];
static volatile u32 in_select;                    // slot 0..23 +1, last pattern key touched
static volatile u32 in_restore_held, in_restore_downs, in_restore_fired;
static volatile u32 in_synth_up_seen, in_collisions, in_shift_refused, in_seen;
static volatile u8 in_expect_down[14], in_expect_up[14], in_expect_recapture[14];
static volatile u32 in_white_owed, in_owed_synth;  // press in the restore window, still held; side bit = synth
static volatile u32 in_white_vel[14];
static volatile u32 in_up_told, in_carried;        // base will call us on this white's up / stock-carried key
static volatile u32 in_shift_held, in_down_swallowed, in_sel_diverged;
static volatile u32 in_hold_mask;                  // stock HOLD, a bit a side, observed never intercepted
static volatile u32 in_hold_maybe[2];              // white slots stock may have latched under HOLD
static volatile u32 in_stock_sel[2];               // last white slot+1 stock was actually given, a side
static volatile int in_cursor_turn, in_grey_turn;
static volatile u32 in_erase;
static volatile u32 in_ins_ring[32], in_ins_head, in_ins_tail;  // chrom | vel<<8
static volatile u32 in_disp[2];                   // highlighted pattern 0..23 a side; boot = first white
static volatile u32 in_disp_held, in_disp_ctr;    // pattern keys physically held (24 bits) / press order
static volatile u32 in_disp_seq[24];              // press order | side<<31
static volatile u32 in_pair[2];                   // engaged patterns: primary+1 | (joiner+1)<<8
static volatile u32 in_playmode[2] = { 1, 1 };    // object's play-mode word (0 replace 1 join 2 fill)
static volatile u32 in_blk_empty[2];              // empty blacks a side: never posted to stock

static int white_of(u32 key) { for (int i = 0; i < 14; ++i) if (key == WHITE_KEYS[i]) return i; return -1; }
static int black_of(u32 key) { for (int i = 0; i < 10; ++i) if (key == BLACK_KEYS[i]) return i; return -1; }
static int chrom_of(u32 key) { for (int i = 0; i < 24; ++i) if (key == CHROM_KEYS[i]) return i; return -1; }

// The highlighted key (v6.3, display only): last pattern key down wins;
// releasing it reverts to the most recent key still held on that side,
// stock's measured rule for the keys stock plays. A carried white is
// down but untracked -- its release is invisible here (v6.1), so it must
// not sit in the held set reverting later keys to a key long let go.
static void pair_remove(u32 side, u32 slot) {
    u32 pr = in_pair[side] & 0xffu, jo = (in_pair[side] >> 8) & 0xffu;
    if (pr == slot + 1) { pr = jo; jo = 0; }        // joiner promoted, measured
    else if (jo == slot + 1) jo = 0;
    in_pair[side] = pr | (jo << 8);
}
static void disp_down(u32 slot, u32 tracked) {
    u32 side = in_gate_side;
    u32 was_held = (in_disp_held >> slot) & 1u;
    in_disp_ctr = (in_disp_ctr + 1) & 0x3fffffffu;
    if (!in_disp_ctr) in_disp_ctr = 1;
    in_disp_seq[slot] = in_disp_ctr | (side << 31);
    in_disp[side] = slot;
    if (tracked) in_disp_held |= 1u << slot; else in_disp_held &= ~(1u << slot);
    // The engaged set (v6.4 head). A carried white's release is invisible
    // and an empty black never reaches stock: neither may enter it.
    if (!tracked) return;
    if (slot >= 14 && ((in_blk_empty[side] >> (slot - 14)) & 1u)) return;
    u32 pr = in_pair[side] & 0xffu, jo = (in_pair[side] >> 8) & 0xffu;
    if (((in_hold_mask >> side) & 1u) && !was_held && (pr == slot + 1 || jo == slot + 1)) {
        pair_remove(side, slot);                    // HOLD re-tap un-latches, at the down
        return;
    }
    if (in_playmode[side] == 0) in_pair[side] = slot + 1;          // REPLACE: last down alone
    else if (!pr) in_pair[side] = slot + 1;                        // primary
    else if (pr != slot + 1) in_pair[side] = pr | ((slot + 1) << 8);  // joiner/fill, third evicts
}
static void disp_up(u32 slot) {
    if (!((in_disp_held >> slot) & 1u)) return;   // shift insert, op, synthetic: not a pattern key
    in_disp_held &= ~(1u << slot);
    u32 side = in_disp_seq[slot] >> 31;
    // HOLD keeps the set latched, except a FILL-IN joiner, which stock
    // never latches past its release (measured). An evicted key is not
    // in the set, so its release changes nothing and it never returns.
    if ((in_hold_mask >> side) & 1u) {
        if (in_playmode[side] == 2 && ((in_pair[side] >> 8) & 0xffu) == slot + 1)
            in_pair[side] &= 0xffu;
    } else pair_remove(side, slot);
    if (in_disp[side] != slot) return;
    u32 best = 24, best_seq = 0;
    for (u32 i = 0; i < 24; ++i) {
        u32 q = in_disp_seq[i];
        if (((in_disp_held >> i) & 1u) && (q >> 31) == side && (q & 0x7fffffffu) > best_seq) {
            best = i; best_seq = q & 0x7fffffffu;
        }
    }
    if (best < 24) in_disp[side] = best;          // else the released key stays lit, as stock
}
extern "C" int middlefinger_input(const Op1fInput* e) OP1F_NAMED("middlefinger_input");
extern "C" int middlefinger_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2) return 0;
    if (e->what == (u32)OP1F_UP) {
        if (e->key == (u32)KEY_SHIFT) { in_shift_held = 0; return 0; }
        if (e->key == (u32)KEY_HELP) {
            if (!in_help_taken) return 0;   // yielded down (inert, pass-through): not our up
            in_help_taken = 0; in_help = 0; in_preview = 0; in_restore_held = 0;
#if MF_SEQBANK_PASSTHROUGH
            if (in_sb_armed) { in_sb_armed = 0; in_sb_pending = 1; }   // release acts, as the ops do
#endif
            return 1;
        }
        int b = black_of(e->key);
        if (b >= 0) {
            if (in_help && in_preview == (u32)(b + 1)) {
                in_preview = 0;
                if (b + 1 == ACT_RESTORE) in_restore_held = 0;
                if (!(b + 1 == ACT_RESTORE && in_restore_fired)) {
                    u32 seq = (in_action >> 8) + 1;
                    in_action = (seq << 8) | (u32)(b + 1);   // release acts
                }
                return 1;
            }
            if (b + 1 == ACT_RESTORE) in_restore_held = 0;
            in_black_held &= ~(1u << b);
            disp_up(14 + (u32)b);
            return 0;
        }
        int w = white_of(e->key);
        if (w >= 0) {
            // An expected synthetic up is consumed first. A taken physical
            // up only clears the held bit: the frame, which knows whether
            // a guest, replay or debt is behind it, posts whatever up
            // stock is owed. That is what makes a fast re-press inside a
            // frame continuous instead of a stop and a restart.
            in_up_told &= ~(1u << w);
            if (in_expect_up[w]) { in_expect_up[w]--; in_synth_up_seen |= 1u << w; }
            else if ((in_white_taken >> w) & 1u) {
                in_white_taken &= ~(1u << w);
                in_white_owed &= ~(1u << w);
                disp_up((u32)w);
                return 1;   // press never reached stock as itself
            } else { in_white_phys &= ~(1u << w); in_carried &= ~(1u << w); disp_up((u32)w); }
        }
        return 0;   // other ups go on to stock
    }
    if (e->what == (u32)OP1F_TURN) {
        // Stock HOLD, observed: plain orange turn on the finger screen,
        // clockwise on, anticlockwise off (measured; shift+orange is the
        // play mode). Never taken, so stock's latch, indicator and
        // eviction stay stock's exactly.
        if (in_finger && e->key == 3 && !e->shift && e->turn) {
            if (e->turn > 0) in_hold_mask |= 1u << in_gate_side;
            else { in_hold_mask &= ~(1u << in_gate_side); in_pair[in_gate_side] = 0; }  // HOLD off stops all
        }
        if (!in_finger || in_help) return 0;
        if (in_black_sel && e->key == 0 && e->shift) { in_cursor_turn += e->turn; return 1; }
        if (e->key == 2 && !e->shift && (in_black_sel || in_borrowed || in_sel_diverged)) {
            if (in_black_sel) in_grey_turn += e->turn;   // white+borrowed/diverged: refused, see head
            return 1;
        }
        if (in_sel_diverged && !in_black_sel && e->key == 0 && e->shift) return 1;
        return 0;
    }
    if (e->what != (u32)OP1F_DOWN && e->what != (u32)OP1F_DOWN_SHIFT) return 0;
    int shifted = e->what == (u32)OP1F_DOWN_SHIFT;
    if (!shifted && e->key == (u32)KEY_SHIFT) { in_shift_held = 1; return OP1F_SEEN; }   // watched, or its up never comes here
    if (!shifted && e->key == 57 && in_finger) {  // orange click toggles HOLD
        in_hold_mask ^= 1u << in_gate_side;
        if (!((in_hold_mask >> in_gate_side) & 1u)) in_pair[in_gate_side] = 0;
    }
#if MF_SEQBANK_PASSTHROUGH
    if (!shifted && e->key == (u32)KEY_HELP && in_ignore_help) {
        in_ignore_help = 0; ++in_sb_ignored; return 0;   // our synthetic tap: seqbank's, next in order
    }
#endif
    if (!shifted && e->key == (u32)KEY_HELP && in_checked == 1
        && (e->screen == (u32)SCREEN_FINGER || e->mine)) {
        in_help = 1; in_help_taken = 1; return 1;   // plain help on finger: overlay. Shift+help stays TE's guide.
        // in_checked != 1 (not yet checked, or refused): HELP is not
        // ours to take. An inert pack must leave stock/seqbank whole.
    }
#if MF_SEQBANK_PASSTHROUGH
    if (!shifted && e->key == (u32)KEY_BLUE_CLICK && in_help && in_finger && in_seqbank) {
        in_sb_armed ^= 1u; in_preview = 0; return 1;   // arm/disarm; blue is seqbank's own knob too
    }
#endif
    if (shifted) {
        // Our own synthetic keys first, on any screen: a synthetic down
        // that dispatch finds under shift must never become an editor
        // insert. The frame defers posting while shift is held, so this
        // is only the queue-backlog race; it is swallowed and re-posted
        // when shift clears. A recapture down is taken either way.
        int sw0 = white_of(e->key);
        if (sw0 >= 0 && in_expect_recapture[sw0]) {
            in_expect_recapture[sw0]--; in_up_told |= 1u << sw0; return 1;
        }
        if (sw0 >= 0 && in_expect_down[sw0]) {
            in_expect_down[sw0]--; in_down_swallowed |= 1u << sw0; in_up_told |= 1u << sw0; return 1;
        }
        if (!in_finger || in_help) return 0;
        if (e->key == (u32)KEY_BLUE_CLICK && (in_black_sel || in_sel_diverged)) {
            if (in_black_sel) ++in_erase;
            return 1;
        }
        int c = chrom_of(e->key);
        if (c < 0) return 0;
        int sw = white_of(e->key);
        if (sw >= 0 && (in_black_sel || in_borrowed || in_sel_diverged)) in_up_told |= 1u << sw;   // taken below
        if (in_black_sel) {
            u32 h = in_ins_head;
            if (h - in_ins_tail < 32) {
                u32 vel = e->record ? e->record[1] : 127;
                if (!vel || vel > 127) vel = 127;
                in_ins_ring[h & 31] = (u32)c | (vel << 8);
                in_ins_head = h + 1;
            }
            return 1;
        }
        if (in_borrowed || in_sel_diverged) { ++in_shift_refused; return 1; }  // no stock insert into a swapped or wrong slot
        return 0;   // white selected: stock editing, untouched
    }
    // Plain downs.
    int w0 = white_of(e->key);
    if (w0 >= 0 && in_expect_recapture[w0]) {   // ownership only: stock never sees it
        in_expect_recapture[w0]--; in_up_told |= 1u << w0; return 1;
    }
    if (w0 >= 0 && in_expect_down[w0]) {   // our synthetic white (borrow, guest, replay, sync)
        in_expect_down[w0]--;
        in_up_told |= 1u << w0;   // watched: told its up, unless a taken down owns it first
        in_stock_sel[in_gate_side] = (u32)(w0 + 1);
        return OP1F_SEEN;
    }
    int b = black_of(e->key);
    if (b >= 0 && in_help && in_finger) {          // ops only under HELP
#if MF_SEQBANK_PASSTHROUGH
        in_sb_armed = 0;                            // an op cancels the hand-off
#endif
        in_preview = (u32)(b + 1);
        if (b + 1 == ACT_RESTORE) { in_restore_held = 1; in_restore_fired = 0; ++in_restore_downs; }
        return 1;
    }
    if (!in_gate) return 0;                        // FINGER not selected+on here: stock's keys
    ++in_seen;
    int w = white_of(e->key);
    if (w >= 0) {
        in_carried &= ~(1u << w);
        in_up_told |= 1u << w;       // taken or watched below, either way told the up
        u32 vel = e->record ? e->record[1] : 127;
        in_white_vel[w] = (!vel || vel > 127) ? 127 : vel;
        if (((in_borrowed | in_white_home) >> w) & 1u) {
            ++in_collisions;
            if (((in_releasing >> w) & 1u) && !((in_white_home >> w) & 1u)) {
                if (!((in_synth_up_seen >> w) & 1u)) {
                    // The borrow is already on its way out and its up has
                    // not been seen: stock carries this key through the
                    // restore itself (v6.1, measured). Not taken-held:
                    // its physical up goes to stock, never here.
                    in_carried |= 1u << w;
                    disp_down((u32)w, 0);   // release invisible: lit, never reverted to
                    in_select = (u32)(w + 1);
                    return 1;
                }
                // Stock has stopped; the press is owed at restore.
                if (in_gate_side) in_owed_synth |= 1u << w; else in_owed_synth &= ~(1u << w);
                in_white_owed |= 1u << w;
            }
            in_white_taken |= 1u << w;   // guest, debt, or a kept guest/replay re-pressed
            disp_down((u32)w, 1);
            in_select = (u32)(w + 1);
            return 1;
        }
        in_white_phys |= 1u << w;
        disp_down((u32)w, 1);
        in_stock_sel[in_gate_side] = (u32)(w + 1);
        if ((in_hold_mask >> in_gate_side) & 1u) in_hold_maybe[in_gate_side] |= 1u << w;
        in_select = (u32)(w + 1);
        return OP1F_SEEN;
    }
    if (b >= 0) {
        u32 vel = e->record ? e->record[1] : 127;
        in_black_vel[b] = (!vel || vel > 127) ? 127 : vel;
        in_black_held |= 1u << b;
        disp_down(14 + (u32)b, 1);
        in_select = (u32)(14 + b + 1);
        return 1;
    }
    return 0;
}

struct Borrow {
    u32 active, releasing, kept, journaled, stock_down, down_pending, slot, side;
    u32 restore_frame, posted_frame, vel, seq;
    u8* object; u8 saved[MF_SLOT_BYTES]; u32 saved_len;
};
struct Replay { u32 active, stock_down, down_pending, side, vel, seq; };
static struct {
    u32 checked;                    // CRCs verified (1) or refused (2)
    u32 on_screen, side, frame_no;
    u32 slot[2];                    // selection 0..23 a side (14+ = black)
    u32 cursor[2];
    u32 page[2], page_known;
    u32 action_seen, pending;       // pending = op waiting for borrows/disk
    u32 last_change_ms, last_black_edit_ms, flash_until_ms, flash_action;
    u32 edits, undos, redos, copies, pastes, varies, restores, bank_ops, pages, refused, seeded;
    u32 starts, borrow_restores, black_writes, replays, guests, syncs, hold_keeps;
    u32 down_seq, frame_shift, frame_disk, prev_side, have_prev_side, hold_seen[2], white_invalid[2];
    u32 journal_dirty[2], journal_checked[2];
    Replay replay[14];
    u32 sync_active, sync_slot, sync_side, sync_frame, sync_len; u8* sync_object; u8 sync_saved[MF_SLOT_BYTES];
    MfHistory hist[2];
    u8 black[2][MF_BLK_IMAGE];
    u32 black_loaded[2], black_dirty[2], black_dirty_ms[2], black_invalid[2];
    Borrow bor[10]; Borrow wbor[14];
    u32 suppressed, white_suppressed, dirty_owed[2];
    u8 clip[MF_SLOT_BYTES];
    u32 clip_length, have_clip;
    u8 image[MF_OBJECT_BYTES];      // working object copy
    u8 logical[MF_OBJECT_BYTES];    // object with borrows masked back
    u8 snap[MF_SNAP_BYTES];
    u8 blk_scratch[MF_BLK_IMAGE];
    u8 bank_buf[MF_BANK_MOST];
    u8 blk_buf[MF_BLK_MOST];
    int countdown;
    void* picture; u32 picture_tried, overlay, overlay_retry, overlay_grace, preview_shown;
    u32 state_key, line_key;
    char notice[56]; u32 notice_on;
    u32 live_checked[2];
    u32 restore_since, restore_timing, restore_seen;
    u32 erase_seen;
    int cursor_acc, grey_acc;
#if MF_SEQBANK_PASSTHROUGH
    u32 sb_stage, sb_frames, sb_posts, sb_drops;   // 1 wait for plain finger, 2 tap down, up due
#endif
} state;

static int interfaces_ok() {
    if (state.checked == 1) return 1;
    if (state.checked == 2) return 0;
    u32 g = mf_crc32((const u8*)(u32)GETTER_AT, 64);
    u32 p = mf_crc32((const u8*)(u32)POST_AT, 32);
    u32 w = mf_crc32((const u8*)(u32)WAKE_AT, 32);
    state.checked = (g == (u32)GETTER_CRC && p == (u32)POST_CRC && w == (u32)WAKE_CRC) ? 1 : 2;
    in_checked = state.checked;   // one word to the input, before any key can be judged
    op1f_log(state.checked == 1 ? 3 : 2, LOG_FILE, 1,
             "middle finger v6.5: interface check %s (getter %08x queue %08x wake %08x); %s",
             state.checked == 1 ? "passed" : "FAILED", g, p, w,
             state.checked == 1 ? "24 keys live" : "pack inert, nothing will be written");
    return state.checked == 1;
}
static void post_key(u32 key, u32 value) {
    u32 ev[4] = { key, value, 0, 0 };
    ((PostFn)(u32)POST_AT)(ev);
    ((WakeFn)(u32)WAKE_AT)();
}
static void say(const char* s) {
    u32 i = 0; for (; s[i] && i < 55; ++i) state.notice[i] = s[i];
    state.notice[i] = 0; state.notice_on = 1; state.line_key = 0xffffffffu;
}

// The logical object: live bytes with every borrowed slot put back to its
// saved cells and length. Change detection, snapshots, copy and page saves
// all read this, never the swap.
static Borrow* entry_at(u32 i);
static u32 recording();
static u8* logical_of(u8* object) {
    mf_copy(state.logical, object, MF_OBJECT_BYTES);
    for (u32 i = 0; i < 24; ++i) {
        Borrow* B = entry_at(i);
        if (!B->active || B->object != object) continue;
        mf_copy(mf_slot(state.logical, B->slot), B->saved, MF_SLOT_BYTES);
        mf_put_word(state.logical, MF_LENGTHS_AT + B->slot * 4, B->saved_len);
    }
    if (state.sync_active && state.sync_object == object) {
        mf_copy(mf_slot(state.logical, state.sync_slot), state.sync_saved, MF_SLOT_BYTES);
        mf_put_word(state.logical, MF_LENGTHS_AT + state.sync_slot * 4, state.sync_len);
    }
    return state.logical;
}
static void make_snap(u8* object, u8* out) {
    mf_copy(out, logical_of(object), MF_OBJECT_BYTES);
    mf_copy(out + MF_OBJECT_BYTES, state.black[state.side], MF_BLK_IMAGE);
}
static void seen_now(u8* object) {
    MfHistory* h = &state.hist[state.side];
    make_snap(object, h->seen);
    h->have_seen = 1;
}
static void black_touch(u32 now_ms) {
    state.black_dirty[state.side] = 1;
    state.black_invalid[state.side] = 0;   // a real edit replaces unreadable bytes
    state.black_dirty_ms[state.side] = now_ms;
}
// Write an edited object image back (identity and the saver's byte are the
// unit's), mark for saving. Callers guarantee no slot is borrowed, except
// live seeding before any borrow can exist.
static void commit_object(u8* object, const u8* image) {
    state.white_invalid[state.side] = 0;
    for (u32 i = MF_CELLS_AT; i < (u32)MF_SYNTH_AT; ++i) object[i] = image[i];
    ((MarkFn)(u32)MARK_AT)(object);
}
static void apply_snap(u8* object, const u8* snap, u32 now_ms) {
    state.last_change_ms = 0; state.last_black_edit_ms = 0;   // next edit is its own undo point
    commit_object(object, snap);
    mf_copy(state.black[state.side], snap + MF_OBJECT_BYTES, MF_BLK_IMAGE);
    black_touch(now_ms);
    seen_now(object);
}
static void push_undo_now(u8* object) {
    make_snap(object, state.snap);
    mf_push_undo(&state.hist[state.side], state.snap);
}

static const char* name2(const char* stem, u32 a, u32 b, char* out) {
    u32 i = 0; for (; stem[i]; ++i) out[i] = stem[i];
    out[i] = 0;
    for (u32 j = 0; j < i; ++j) {
        if (out[j] == '0' && out[j + 1] == '0') { out[j] = (char)('0' + a); out[j + 1] = (char)('0' + b); break; }
    }
    return out;
}
static const char* page_name(u32 s, u32 p, char* o) { return name2("page00.mfb", s, p, o); }
static const char* black_name(u32 s, u32 p, char* o) { return name2("black00.mfb", s, p, o); }
static const char* bank_name(u32 s, u32 p, char* o) { return name2("bank00.mfb", s, p, o); }
static const char* bbank_name(u32 s, u32 p, char* o) { return name2("bbank00.mfb", s, p, o); }

static void page_state_load() {
    u8 buf[16];
    int got = op1f_read(&op1f_card_middle_finger, FOLDER, "state.mfs", buf, sizeof buf);
    if (got == OP1F_NO_FILE) {
        state.page_known = 1;
        op1f_log(3, LOG_FILE, 9, "middle finger: no page state yet; both sides page 1 (stock)");
        return;
    }
    if (got > 0 && mf_state_read(buf, (u32)got, state.page)) {
        state.page_known = 1;
        op1f_log(3, LOG_FILE, 10, "middle finger: page state drum %u synth %u", state.page[0], state.page[1]);
        return;
    }
    state.page_known = 2;
    op1f_log(2, LOG_FILE, 11, "middle finger: state.mfs invalid (%d bytes); switches refused, blacks inert", got);
}
static int page_state_save(u32 side, u32 to) {
    u32 pages[2] = { state.page[0], state.page[1] };
    pages[side] = to;
    u8 buf[MF_STATE_BYTES];
    mf_state_write(pages[0], pages[1], buf);
    int answer = op1f_write(&op1f_card_middle_finger, FOLDER, "state.mfs", buf, sizeof buf);
    if (answer == OP1F_NOT_NOW) return -1;
    return answer == (int)sizeof buf ? 1 : 0;
}

// One black layer from disk, per-layer factory rule. 1 seeded, 2 invalid.
static u32 load_black(u32 side, u32 page, u8* out) {
    char name[16];
    int got = op1f_read(&op1f_card_middle_finger, FOLDER, black_name(side, page, name),
                        state.blk_buf, sizeof state.blk_buf);
    const MfFactoryBlackPage* f = mf_factory_black(side, page);
    int valid = got >= 0 && mf_blk_read(state.blk_buf, (u32)got, out);
    if (f && (got == OP1F_NO_FILE || (valid && mf_blk_empty(out)))) {
        if (mf_blk_read(f->bytes, f->count, out)) return 1;
        mf_blk_clear(out); ++state.refused; return 0;
    }
    if (!valid) { mf_blk_clear(out); return got >= 0 ? 2 : 0; }  // invalid: empty, preserved
    return 0;
}
// Write the live black layer. 1 written, 0 failed, -1 not now.
static int save_black(u32 side, u32 page) {
    if (state.black_invalid[side]) { state.black_dirty[side] = 0; return 1; }  // never save over invalid
    char name[16];
    u32 bytes = mf_blk_write(state.black[side], state.blk_buf);
    int a = op1f_write(&op1f_card_middle_finger, FOLDER, black_name(side, page, name), state.blk_buf, bytes);
    if (a == OP1F_NOT_NOW) return -1;
    if (a == (int)bytes) { state.black_dirty[side] = 0; ++state.black_writes; return 1; }
    return 0;
}

// ---- slot-swap player --------------------------------------------------------
// One entry kind for both colours: a black pattern in a borrowed white
// slot, or a white pattern whose home slot is borrowed, guesting in
// another. `kept` means stock may have the slot latched under HOLD, so
// its cells stay until HOLD goes off; stock decides sounding, eviction
// and re-taps, exactly as it does for a white key. Synthetic downs are
// pending until shift and HELP are clear, then posted in press order.
static Borrow* entry_at(u32 i) { return i < 10 ? &state.bor[i] : &state.wbor[i - 10]; }
static u32 hold_on(u32 side) { return (in_hold_mask >> side) & 1u; }
// A kept (HOLD-latched) borrow leaves black/guest cells in stock's
// object for as long as HOLD is on, and stock autosaves that object:
// power off then would make the swap permanent. So every kept entry's
// saved white slot is journalled (held<side>0.mfj, checksummed) and put
// back on the next boot before anything reads the page. Held-key borrows
// are not journalled: power off mid-hold keeps v6.1's risk, stated.
static void journal_write(u32 side) {
    u8* buf = state.blk_buf;   // 14 slots most: 1916 of MF_BLK_MOST
    u32 n = 0; buf[n++]='M'; buf[n++]='F'; buf[n++]='H'; buf[n++]='J';
    buf[n++] = 1; buf[n++] = (u8)side; buf[n++] = (u8)state.page[side];
    u32 at = n++; u32 count = 0;
    for (u32 i = 0; i < 24; ++i) {
        Borrow* B = entry_at(i);
        if (!B->active || !B->journaled || B->side != side) continue;
        buf[n++] = (u8)B->slot; buf[n++] = 0; buf[n++] = 0; buf[n++] = 0;
        mf_put_word(buf, n, B->saved_len); n += 4;
        mf_copy(buf + n, B->saved, MF_SLOT_BYTES); n += MF_SLOT_BYTES; ++count;
    }
    buf[at] = (u8)count;
    u32 sum = 0; for (u32 i = 0; i < n; ++i) sum = sum * 131u + buf[i];
    mf_put_word(buf, n, sum); n += 4;
    char name[16];
    if (op1f_write(&op1f_card_middle_finger, FOLDER, name2("held00.mfj", side, 0, name), buf, n) == (int)n)
        state.journal_dirty[side] = 0;
}
static void journal_restore(u8* object) {
    u32 side = state.side;
    state.journal_checked[side] = 1;
    u8* buf = state.blk_buf;   // 14 slots most: 1916 of MF_BLK_MOST
    char name[16];
    int got = op1f_read(&op1f_card_middle_finger, FOLDER, name2("held00.mfj", side, 0, name), buf, MF_BLK_MOST);
    if (got < 12 || buf[0]!='M' || buf[1]!='F' || buf[2]!='H' || buf[3]!='J' || buf[4] != 1
        || buf[5] != side || buf[7] > 14) return;
    u32 n = 8 + (u32)buf[7] * (8 + MF_SLOT_BYTES);
    if (got != (int)(n + 4)) return;
    u32 sum = 0; for (u32 i = 0; i < n; ++i) sum = sum * 131u + buf[i];
    if (sum != mf_word(buf, n)) return;
    if (buf[6] == state.page[side] && buf[7]) {
        u32 was = op1f_mask();
        for (u32 i = 0, at = 8; i < buf[7]; ++i, at += 8 + MF_SLOT_BYTES) {
            if (buf[at] >= 14) continue;
            mf_copy(mf_slot(object, buf[at]), buf + at + 8, MF_SLOT_BYTES);
            mf_put_word(object, MF_LENGTHS_AT + buf[at] * 4, mf_word(buf, at + 4));
        }
        op1f_unmask(was);
        ((MarkFn)(u32)MARK_AT)(object);
        op1f_log(2, LOG_FILE, 24, "middle finger: %u HOLD-borrowed slot(s) put back from the journal, side %u", buf[7], side);
    }
    state.journal_dirty[side] = 1;   // cleared on the next flush
}
static void refresh_masks() {
    u32 borrowed = 0, releasing = 0, home = 0;
    for (u32 i = 0; i < 24; ++i) {
        Borrow* B = entry_at(i);
        if (!B->active) continue;
        borrowed |= 1u << B->slot;
        if (B->releasing) releasing |= 1u << B->slot;
        if (i >= 10) home |= 1u << (i - 10);
    }
    for (u32 w = 0; w < 14; ++w) if (state.replay[w].active) home |= 1u << w;
    in_borrowed = borrowed; in_releasing = releasing; in_white_home = home;
}
static int pick_slot(u8* object) {
    // Empty first, then any unheld; a slot stock may have latched under
    // HOLD, and a carried key, only as last resorts in that order.
    for (int pass = 0; pass < 4; ++pass)
        for (u32 s = 0; s < 14; ++s) {
            if (((in_white_phys | in_borrowed) >> s) & 1u) continue;
            if (pass < 3 && ((in_carried >> s) & 1u)) continue;
            if (pass < 2 && ((in_hold_maybe[state.side] >> s) & 1u)) continue;
            if (pass == 0 && mf_slot_notes(object, s)) continue;
            return (int)s;
        }
    return -1;
}
static void entry_start(Borrow* B, u8* object, u32 slot, const u8* cells, u32 len, u32 vel) {
    B->object = object; B->slot = slot; B->side = state.side;
    B->releasing = 0; B->kept = 0; B->stock_down = 0; B->down_pending = 1;
    B->restore_frame = 0; B->vel = vel; B->seq = ++state.down_seq;
    mf_copy(B->saved, mf_slot_c(object, slot), MF_SLOT_BYTES);
    B->saved_len = mf_word(object, MF_LENGTHS_AT + slot * 4);
    if (object[4]) state.dirty_owed[state.side] = 1;
    u32 was = op1f_mask();
    object[4] = 0;
    mf_copy(mf_slot(object, slot), cells, MF_SLOT_BYTES);
    mf_put_word(object, MF_LENGTHS_AT + slot * 4, len);
    op1f_unmask(was);
    B->active = 1;
    in_carried &= ~(1u << slot);
    refresh_masks();
}
// The synthetic up stock is owed. When the slot's own white key is
// physically held and ours, the base sends the first up to this pack
// only (an up goes where its down went), so a second up is the one
// stock hears, and a taken recapture down behind it makes the physical
// up come back here. All three ride the same queue in order.
static void slot_up(u32 slot) {
    u32 taken = (in_white_taken >> slot) & 1u;
    if ((in_up_told >> slot) & 1u) in_expect_up[slot]++;
    else in_synth_up_seen |= 1u << slot;   // untold: straight to stock, seen at posting
    post_key(WHITE_KEYS[slot], 0);
    if (taken) {
        post_key(WHITE_KEYS[slot], 0);
        in_expect_recapture[slot]++;
        post_key(WHITE_KEYS[slot], 127);
    }
}
static void entry_release(Borrow* B) {
    if (!B->active || B->releasing) return;
    B->releasing = 1; B->posted_frame = state.frame_no; B->restore_frame = 0;
    B->down_pending = 0;
    if (B->stock_down) { B->stock_down = 0; slot_up(B->slot); }
    else if (B->kept) B->restore_frame = state.frame_no + 3;  // HOLD/seq just stopped it
    else B->restore_frame = state.frame_no;                   // never sounded
    B->kept = 0;
    refresh_masks();
}
static void entry_finish(Borrow* B) {
    u8* o = B->object;
    u32 was = op1f_mask();
    mf_copy(mf_slot(o, B->slot), B->saved, MF_SLOT_BYTES);
    mf_put_word(o, MF_LENGTHS_AT + B->slot * 4, B->saved_len);
    op1f_unmask(was);
    if (B->journaled) { B->journaled = 0; state.journal_dirty[B->side] = 1; }
    B->active = 0; B->releasing = 0;
    ++state.borrow_restores;
    refresh_masks();
    if (!in_borrowed && state.dirty_owed[B->side]) {
        ((MarkFn)(u32)MARK_AT)(o);
        state.dirty_owed[B->side] = 0;
    }
}
static void borrows_progress() {
    for (u32 i = 0; i < 24; ++i) {
        Borrow* B = entry_at(i);
        if (!B->active || !B->releasing) continue;
        if (!B->restore_frame && ((in_synth_up_seen >> B->slot) & 1u)) B->restore_frame = state.frame_no + 3;
        if ((B->restore_frame && state.frame_no >= B->restore_frame) || state.frame_no - B->posted_frame > 12)
            entry_finish(B);
    }
    if (state.sync_active && state.frame_no >= state.sync_frame) {
        u32 was = op1f_mask();
        mf_copy(mf_slot(state.sync_object, state.sync_slot), state.sync_saved, MF_SLOT_BYTES);
        mf_put_word(state.sync_object, MF_LENGTHS_AT + state.sync_slot * 4, state.sync_len);
        op1f_unmask(was);
        state.sync_active = 0;
        if (!in_borrowed && state.dirty_owed[state.sync_side]) {
            ((MarkFn)(u32)MARK_AT)(state.sync_object);
            state.dirty_owed[state.sync_side] = 0;
        }
    }
}
// A held key let go: under HOLD stock latches the slot and the entry is
// kept; otherwise it is released and restored. A re-tap that never got
// posted (shift held throughout) leaves a kept entry kept.
static void entry_let_go(Borrow* B) {
    if (B->stock_down) {
        if (hold_on(B->side)) { B->stock_down = 0; slot_up(B->slot); B->kept = 1; B->journaled = 1; state.journal_dirty[B->side] = 1; ++state.hold_keeps; }
        else entry_release(B);
    } else if (B->down_pending) {
        if (B->kept) B->down_pending = 0;
        else entry_release(B);
    } else if (!B->kept) entry_release(B);
}
static void entry_repress(Borrow* B, u32 vel) {
    if (B->stock_down || B->down_pending) return;
    B->down_pending = 1; B->vel = vel; B->seq = ++state.down_seq;
}
static void borrow_start(u32 b, u8* object) {
    u8* layer = state.black[state.side];
    if (!mf_cells_notes(mf_blk_slot_c(layer, b))) return;   // empty: selects silently
    if (!mf_blk_sane(layer)) { ++state.refused; return; }
    int pick = pick_slot(object);
    if (pick < 0) { ++state.refused; state.suppressed |= 1u << b; return; }
    entry_start(&state.bor[b], object, (u32)pick, mf_blk_slot_c(layer, b),
                layer[MF_BLK_LENGTHS_AT + b], in_black_vel[b]);
    ++state.starts;
    op1f_log(3, LOG_FILE, 20, "middle finger: black %u sounding in slot %u side %u page %u",
             b, (u32)pick, state.side, state.page[state.side]);
}
static void guest_start(u32 w, u8* object) {
    Borrow* home = 0;
    for (u32 i = 0; i < 24; ++i)
        if (entry_at(i)->active && entry_at(i)->slot == w) home = entry_at(i);
    if (!home) return;
    int pick = pick_slot(object);
    if (pick < 0) { ++state.refused; state.white_suppressed |= 1u << w; return; }
    // The white pattern itself, from the borrow's saved cells: the black
    // keeps its slot and its phase, the white joins as the key just pressed.
    entry_start(&state.wbor[w], object, (u32)pick, home->saved, home->saved_len, in_white_vel[w]);
    ++state.guests;
    op1f_log(3, LOG_FILE, 23, "middle finger: white %u guesting in slot %u side %u",
             w, (u32)pick, state.side);
}
static void replay_start(u32 w) {
    Replay* R = &state.replay[w];
    R->active = 1; R->stock_down = 0; R->down_pending = 1; R->side = state.side;
    R->vel = in_white_vel[w]; R->seq = ++state.down_seq;
    in_white_phys |= 1u << w;   // held for real: its slot is unborrowable
    ++state.replays;
    refresh_masks();
    op1f_log(3, LOG_FILE, 22, "middle finger: white %u replayed at restore, side %u vel %u",
             w, state.side, R->vel);
}
static void whites_frame(u8* object) {
    for (u32 w = 0; w < 14; ++w) {
        u32 taken = (in_white_taken >> w) & 1u;
        if (!taken) state.white_suppressed &= ~(1u << w);
        Replay* R = &state.replay[w];
        if (R->active && !taken) {
            if (R->stock_down) {   // physical up cleared ownership: this up is stock's
                post_key(WHITE_KEYS[w], 0);
                if (hold_on(R->side)) in_hold_maybe[R->side] |= 1u << w;
            }
            R->active = 0; R->stock_down = 0; R->down_pending = 0;
            in_white_phys &= ~(1u << w);
            refresh_masks();
        }
        Borrow* B = &state.wbor[w];
        if (B->active) {
            if (B->releasing) continue;
            if (taken && !((state.white_suppressed >> w) & 1u)) entry_repress(B, in_white_vel[w]);
            else if (!taken) entry_let_go(B);
            continue;
        }
        if (!taken || R->active || ((state.white_suppressed >> w) & 1u)) continue;
        if ((in_white_owed >> w) & 1u) {
            if (((in_borrowed >> w) & 1u) || ((in_owed_synth >> w) & 1u) != state.side) continue;
            in_white_owed &= ~(1u << w);
            replay_start(w);
        } else if ((in_borrowed >> w) & 1u) {
            if (!((in_releasing >> w) & 1u)) guest_start(w, object);
            // releasing: wait the few frames, then the home is free below
        } else replay_start(w);   // home came free while the key stayed down
    }
}
static void blacks_frame(u8* object) {
    if (in_borrowed && object[4]) { state.dirty_owed[state.side] = 1; object[4] = 0; }
    for (u32 b = 0; b < 10; ++b) {
        u32 held = (in_black_held >> b) & 1u;
        if (!held) state.suppressed &= ~(1u << b);
        Borrow* B = &state.bor[b];
        if (B->active) {
            if (B->releasing || B->side != state.side) continue;
            if (held && !((state.suppressed >> b) & 1u)) entry_repress(B, in_black_vel[b]);
            else if (!held) entry_let_go(B);
        } else if (held && !((state.suppressed >> b) & 1u)) borrow_start(b, object);
    }
}
// Synthetic downs, posted only with shift and HELP clear, in press
// order. A down dispatch nevertheless found under shift was swallowed
// by the input; its ownership is cleared with an up and it is pending
// again, so it can never land as an insert and never leave the key ours.
static void swallowed_progress() {
    for (u32 s = 0; s < 14; ++s) {
        if (!((in_down_swallowed >> s) & 1u)) continue;
        in_down_swallowed &= ~(1u << s);
        if (state.sync_active && state.sync_slot == s) continue;   // its own up already cleared it
        in_expect_up[s]++;               // ours: clears the taken ownership
        post_key(WHITE_KEYS[s], 0);
        for (u32 i = 0; i < 24; ++i) {
            Borrow* B = entry_at(i);
            if (B->active && B->slot == s && B->stock_down) { B->stock_down = 0; B->down_pending = 1; }
        }
        if (state.replay[s].active && state.replay[s].stock_down) {
            state.replay[s].stock_down = 0; state.replay[s].down_pending = 1;
        }
    }
}
static void downs_progress() {
    if (in_shift_held || state.frame_shift || in_help) return;
    for (;;) {
        Borrow* best = 0; Replay* best_r = 0; u32 best_w = 0, seq = 0xffffffffu;
        for (u32 i = 0; i < 24; ++i) {
            Borrow* B = entry_at(i);
            if (B->active && B->down_pending && !B->releasing && B->seq < seq) { seq = B->seq; best = B; best_r = 0; }
        }
        for (u32 w = 0; w < 14; ++w)
            if (state.replay[w].active && state.replay[w].down_pending && state.replay[w].seq < seq) {
                seq = state.replay[w].seq; best_r = &state.replay[w]; best = 0; best_w = w;
            }
        if (!best && !best_r) return;
        u32 slot = best ? best->slot : best_w;
        u32 vel = best ? best->vel : best_r->vel;
        if (best) { best->down_pending = 0; best->stock_down = 1; }
        else { best_r->down_pending = 0; best_r->stock_down = 1; }
        in_synth_up_seen &= ~(1u << slot);
        in_expect_down[slot]++;
        post_key(WHITE_KEYS[slot], vel);
        if ((in_white_taken >> slot) & 1u) {   // physical up must come back here, not stop the slot
            in_expect_recapture[slot]++;
            post_key(WHITE_KEYS[slot], 127);
        }
    }
}
// Stock's selected slot is the last white down it was given, so a guest
// leaves it pointing at the guest slot. While that diverges from the
// selected white, stock shift/grey edits are refused (input); when
// nothing is held, borrowed or latched, one blanked tap of the selected
// slot puts stock's selection back, cells restored a few frames later.
static void sync_frame(u8* object) {
    u32 sel = state.slot[state.side];
    in_sel_diverged = in_stock_sel[state.side] && sel < 14 && in_stock_sel[state.side] - 1 != sel;
    if (!in_sel_diverged || state.sync_active || in_borrowed || in_white_phys || in_white_taken
        || in_black_held || hold_on(state.side) || in_shift_held || state.frame_shift || in_help
        || state.pending || !in_gate || recording()) return;
    state.sync_slot = sel; state.sync_side = state.side; state.sync_object = object;
    mf_copy(state.sync_saved, mf_slot_c(object, sel), MF_SLOT_BYTES);
    state.sync_len = mf_word(object, MF_LENGTHS_AT + sel * 4);
    if (object[4]) state.dirty_owed[state.side] = 1;
    u32 was = op1f_mask();
    object[4] = 0;
    u8* c = mf_slot(object, sel);
    for (u32 i = 0; i < (u32)MF_CELLS; ++i) { c[i * 2] = MF_EMPTY; c[i * 2 + 1] = 127; }
    op1f_unmask(was);
    state.sync_active = 1; state.sync_frame = state.frame_no + 4;
    ++state.syncs;
    in_expect_down[sel]++; in_expect_up[sel]++;
    post_key(WHITE_KEYS[sel], 127);
    post_key(WHITE_KEYS[sel], 0);
}
// HOLD going off stops stock's player, held keys included (measured):
// kept entries are restored, held ones suppressed until re-pressed.
static void hold_frame() {
    for (u32 side = 0; side < 2; ++side) {
        u32 on = hold_on(side);
        if (on && side == state.side) in_hold_maybe[side] |= in_white_phys;
        if (state.hold_seen[side] && !on) {
            in_hold_maybe[side] = 0;
            for (u32 i = 0; i < 24; ++i) {
                Borrow* B = entry_at(i);
                if (!B->active || B->side != side) continue;
                if (i < 10 && ((in_black_held >> i) & 1u)) state.suppressed |= 1u << i;
                if (i >= 10 && ((in_white_taken >> (i - 10)) & 1u)) state.white_suppressed |= 1u << (i - 10);
                entry_release(B);
            }
        }
        state.hold_seen[side] = on;
    }
}
static void player_frame(u8* object, u32 on_finger) {
    swallowed_progress();
    if (state.sync_active) return;   // a few frames: held keys start right after
    whites_frame(object);
    blacks_frame(object);
    downs_progress();
    if (on_finger) sync_frame(object);
    else {
        u32 sel = state.slot[state.side];
        in_sel_diverged = in_stock_sel[state.side] && sel < 14 && in_stock_sel[state.side] - 1 != sel;
    }
}
static void borrows_stop_all() {
    for (u32 i = 0; i < 24; ++i) {
        Borrow* B = entry_at(i);
        if (!B->active) continue;
        if (i < 10) state.suppressed |= 1u << i;
        else if ((in_white_taken >> (i - 10)) & 1u) state.white_suppressed |= 1u << (i - 10);
        entry_release(B);
    }
}
// A live black edit lands in the sounding slot too.
static void borrow_sync(u32 b) {
    Borrow* B = &state.bor[b];
    if (!B->active || B->releasing) return;
    u8* layer = state.black[B->side];
    u32 was = op1f_mask();
    mf_copy(mf_slot(B->object, B->slot), mf_blk_slot_c(layer, b), MF_SLOT_BYTES);
    mf_put_word(B->object, MF_LENGTHS_AT + B->slot * 4, layer[MF_BLK_LENGTHS_AT + b]);
    op1f_unmask(was);
}

// ---- pages, factory, operations (all with no slot borrowed) ----------------
static void page_switch(u32 to, u32 action, u8* object, u32 disk, u32 now_ms) {
    (void)now_ms;
    if (state.page_known != 1) { ++state.refused; say("SWITCH REFUSED - STATE UNKNOWN"); return; }
    if (disk) { state.pending = action; return; }
    char name[16];
    if (!state.white_invalid[state.side]) {   // unreadable white file: preserved, like black
        u32 bytes = mf_bank_write(logical_of(object), state.bank_buf);
        int answer = op1f_write(&op1f_card_middle_finger, FOLDER,
                                page_name(state.side, state.page[state.side], name), state.bank_buf, bytes);
        if (answer == OP1F_NOT_NOW) { state.pending = action; return; }
        if (answer != (int)bytes) { ++state.refused; say("SWITCH REFUSED - SAVE FAILED"); return; }
    }
    int bk = save_black(state.side, state.page[state.side]);
    if (bk < 0) { state.pending = action; return; }
    if (!bk) { ++state.refused; say("SWITCH REFUSED - SAVE FAILED"); return; }
    mf_copy(state.image, object, MF_OBJECT_BYTES);
    int got = op1f_read(&op1f_card_middle_finger, FOLDER, page_name(state.side, to, name),
                        state.bank_buf, sizeof state.bank_buf);
    const MfFactoryPage* factory = mf_factory(state.side, to);
    u32 seeded = 0;
    int valid = got >= 0 && mf_bank_read(state.bank_buf, (u32)got, state.image);
    if (factory && (got == OP1F_NO_FILE || (valid && mf_page_empty(state.image)))) {
        if (mf_bank_read(factory->bytes, factory->count, state.image)) seeded = 1;
        else { mf_clear_set(state.image); ++state.refused; }
    } else if (!valid) mf_clear_set(state.image);
    u32 lb = load_black(state.side, to, state.blk_scratch);
    seeded += lb == 1;
    int kept = page_state_save(state.side, to);
    if (kept < 0) { state.pending = action; return; }
    if (!kept) { ++state.refused; say("SWITCH REFUSED - SAVE FAILED"); return; }
    state.page[state.side] = to;
    state.seeded += seeded;
    state.black_dirty[state.side] = 0;
    state.black_invalid[state.side] = lb == 2;
    mf_copy(state.black[state.side], state.blk_scratch, MF_BLK_IMAGE);
    MfHistory* h = &state.hist[state.side];
    mf_history_clear(h);
    commit_object(object, state.image);
    state.white_invalid[state.side] = got >= 0 && !valid;
    make_snap(object, h->baseline);
    h->have_baseline = 1;
    seen_now(object);
    state.cursor[state.side] = 0;
    ++state.pages;
    op1f_log(3, LOG_FILE, 7, "middle finger: page %u side %u (%d white bytes%s)",
             to, state.side, got, seeded ? ", factory seeded" : "");
}

static void factory_reset(u8* object, u32 now_ms) {
    const MfFactoryPage* f = mf_factory(state.side, state.page[state.side]);
    const MfFactoryBlackPage* fb = mf_factory_black(state.side, state.page[state.side]);
    if (!f || !fb) { ++state.refused; say("NO FACTORY HERE"); return; }
    mf_copy(state.image, object, MF_OBJECT_BYTES);
    if (!mf_bank_read(f->bytes, f->count, state.image)) { ++state.refused; return; }
    if (!mf_blk_read(fb->bytes, fb->count, state.blk_scratch)) { ++state.refused; return; }
    push_undo_now(object);
    commit_object(object, state.image);
    mf_copy(state.black[state.side], state.blk_scratch, MF_BLK_IMAGE);
    black_touch(now_ms);
    seen_now(object);
    ++state.seeded;
    say("FACTORY PAGE - UNDO RETURNS IT");
    op1f_log(3, LOG_FILE, 13, "middle finger: page %u side %u reset to factory, both layers",
             state.page[state.side], state.side);
}

static void live_seed(u8* object) {
    state.live_checked[state.side] = 1;
    if (state.page_known != 1) return;
    u32 lb = load_black(state.side, state.page[state.side], state.black[state.side]);
    state.seeded += lb == 1;
    state.black_invalid[state.side] = lb == 2;
    state.black_loaded[state.side] = 1;
    const MfFactoryPage* factory = mf_factory(state.side, state.page[state.side]);
    if (!factory || !mf_page_empty(object)) return;
    char name[16];
    int got = op1f_read(&op1f_card_middle_finger, FOLDER,
                        page_name(state.side, state.page[state.side], name),
                        state.bank_buf, sizeof state.bank_buf);
    mf_copy(state.image, object, MF_OBJECT_BYTES);
    if (got >= 0 && !mf_bank_read(state.bank_buf, (u32)got, state.image)) return;
    mf_copy(state.image, object, MF_OBJECT_BYTES);
    if (!mf_bank_read(factory->bytes, factory->count, state.image)) { ++state.refused; return; }
    commit_object(object, state.image);
    ++state.seeded;
    op1f_log(3, LOG_FILE, 14, "middle finger: live page %u side %u was empty; factory seeded",
             state.page[state.side], state.side);
}

// Selected-slot access across colours. Object must be logical/unborrowed.
static u8* sel_cells(u8* object, u32 slot) {
    return slot < 14 ? mf_slot(object, slot) : mf_blk_slot(state.black[state.side], slot - 14);
}
static u32 sel_len(u8* object, u32 slot) {
    return slot < 14 ? mf_word(object, MF_LENGTHS_AT + slot * 4)
                     : state.black[state.side][MF_BLK_LENGTHS_AT + slot - 14];
}
static void sel_put_len(u8* object, u32 slot, u32 len) {
    if (slot < 14) mf_put_word(object, MF_LENGTHS_AT + slot * 4, len);
    else state.black[state.side][MF_BLK_LENGTHS_AT + slot - 14] = (u8)len;
}

static void apply(u32 action, u8* object, u32 disk, u32 now_ms) {
    MfHistory* h = &state.hist[state.side];
    char name[16];
    u32 slot = state.slot[state.side];
    switch (action) {
    case ACT_UNDO: {
        make_snap(object, state.snap);
        static u8 out[MF_SNAP_BYTES];
        if (mf_undo(h, state.snap, out)) { apply_snap(object, out, now_ms); ++state.undos; }
        else say("NOTHING TO UNDO");
        break; }
    case ACT_REDO: {
        make_snap(object, state.snap);
        static u8 out[MF_SNAP_BYTES];
        if (mf_redo(h, state.snap, out)) { apply_snap(object, out, now_ms); ++state.redos; }
        else say("NOTHING TO REDO");
        break; }
    case ACT_COPY:
        mf_copy(state.clip, sel_cells(logical_of(object), slot), MF_SLOT_BYTES);
        state.clip_length = sel_len(state.logical, slot);
        state.have_clip = 1; ++state.copies;
        break;
    case ACT_PASTE:
        if (!state.have_clip) { say("CLIPBOARD EMPTY"); break; }
        push_undo_now(object);
        if (slot < 14) {
            mf_copy(state.image, object, MF_OBJECT_BYTES);
            mf_copy(mf_slot(state.image, slot), state.clip, MF_SLOT_BYTES);
            mf_put_word(state.image, MF_LENGTHS_AT + slot * 4, state.clip_length);
            commit_object(object, state.image);
        } else {
            mf_copy(sel_cells(object, slot), state.clip, MF_SLOT_BYTES);
            sel_put_len(object, slot, state.clip_length);
            black_touch(now_ms);
        }
        seen_now(object); ++state.pastes;
        break;
    case ACT_VARY: {
        u32 lo = slot < 14 ? 0 : 14, hi = slot < 14 ? 14 : 24, target = slot;
        for (u32 s = lo; s < hi; ++s)
            if (s != slot && !mf_cells_notes(sel_cells(object, s))) { target = s; break; }
        static u8 cells[MF_SLOT_BYTES];
        mf_copy(cells, sel_cells(object, slot), MF_SLOT_BYTES);
        u32 len = sel_len(object, slot);
        h->vary_seed ^= state.edits * 2654435761u + target + 1;
        if (!mf_vary_cells(cells, len, &h->vary_seed)) { say("NOTHING TO VARY"); break; }
        push_undo_now(object);
        if (target < 14) {
            mf_copy(state.image, object, MF_OBJECT_BYTES);
            mf_copy(mf_slot(state.image, target), cells, MF_SLOT_BYTES);
            mf_put_word(state.image, MF_LENGTHS_AT + target * 4, len);
            commit_object(object, state.image);
        } else {
            mf_copy(sel_cells(object, target), cells, MF_SLOT_BYTES);
            sel_put_len(object, target, len);
            black_touch(now_ms);
        }
        state.slot[state.side] = target;
        in_disp[state.side] = target;   // the one selection move with no key down
        seen_now(object); ++state.varies;
        break; }
    case ACT_RESTORE:
        if (!h->have_baseline) break;
        push_undo_now(object);
        if (slot < 14) {
            mf_copy(state.image, object, MF_OBJECT_BYTES);
            mf_restore_slot(state.image, h->baseline, slot);
            commit_object(object, state.image);
        } else {
            const u8* bb = h->baseline + MF_OBJECT_BYTES;
            mf_copy(sel_cells(object, slot), mf_blk_slot_c(bb, slot - 14), MF_SLOT_BYTES);
            sel_put_len(object, slot, bb[MF_BLK_LENGTHS_AT + slot - 14]);
            black_touch(now_ms);
        }
        seen_now(object); ++state.restores;
        break;
    case ACT_PAGE_PREV:
    case ACT_PAGE_NEXT: {
        u32 to = action == ACT_PAGE_PREV
            ? (state.page[state.side] + MF_BANKS - 1) & (MF_BANKS - 1)
            : (state.page[state.side] + 1) & (MF_BANKS - 1);
        page_switch(to, action, object, disk, now_ms);
        break; }
    case ACT_BANK_SAVE: {
        if (disk) { state.pending = action; return; }
        u32 bytes = mf_bank_write(logical_of(object), state.bank_buf);
        int a = op1f_write(&op1f_card_middle_finger, FOLDER,
                           bank_name(state.side, state.page[state.side], name), state.bank_buf, bytes);
        if (a == OP1F_NOT_NOW) { state.pending = action; return; }
        if (a != (int)bytes) { ++state.refused; say("BANK SAVE FAILED"); break; }
        u32 bb = mf_blk_write(state.black[state.side], state.blk_buf);
        int c = op1f_write(&op1f_card_middle_finger, FOLDER,
                           bbank_name(state.side, state.page[state.side], name), state.blk_buf, bb);
        if (c == (int)bb) ++state.bank_ops; else { ++state.refused; say("BANK SAVE FAILED"); }
        break; }
    case ACT_BANK_LOAD: {
        int got = op1f_read(&op1f_card_middle_finger, FOLDER,
                            bank_name(state.side, state.page[state.side], name),
                            state.bank_buf, sizeof state.bank_buf);
        u32 legacy = 0;
        if (got == OP1F_NO_FILE) {   // v5.1 shared bank{n}.mfb, white only
            char old[16] = "bank0.mfb";
            old[4] = (char)('0' + state.page[state.side]);
            got = op1f_read(&op1f_card_middle_finger, FOLDER, old, state.bank_buf, sizeof state.bank_buf);
            legacy = 1;
        }
        if (got < 0) { ++state.refused; say("NO BANK HERE"); break; }
        mf_copy(state.image, object, MF_OBJECT_BYTES);
        if (!mf_bank_read(state.bank_buf, (u32)got, state.image)) { ++state.refused; say("BANK INVALID"); break; }
        // A legacy white-only bank, or a missing black companion, keeps
        // the live black layer exactly (invalid file and all): only a
        // black bank that is actually there replaces it.
        u32 have_black = 0;
        if (!legacy) {
            int gb = op1f_read(&op1f_card_middle_finger, FOLDER,
                               bbank_name(state.side, state.page[state.side], name),
                               state.blk_buf, sizeof state.blk_buf);
            if (gb >= 0 && !mf_blk_read(state.blk_buf, (u32)gb, state.blk_scratch)) {
                ++state.refused; say("BANK INVALID"); break;
            }
            have_black = gb >= 0;
        }
        push_undo_now(object);
        commit_object(object, state.image);
        if (have_black) {
            mf_copy(state.black[state.side], state.blk_scratch, MF_BLK_IMAGE);
            black_touch(now_ms);
        }
        seen_now(object); ++state.bank_ops;
        break; }
    default: break;
    }
    state.flash_action = action;
}

// ---- black editor -------------------------------------------------------------
static void black_edit_begin(u8* object, u32 now_ms) {
    if (now_ms - state.last_black_edit_ms > (u32)COALESCE_MS || !state.last_black_edit_ms) {
        push_undo_now(object);
        ++state.edits;
    } else state.hist[state.side].redo_count = 0;   // a coalesced edit is still a new edit
    state.last_black_edit_ms = now_ms;
}
static void editor_frame(u8* object, u32 now_ms) {
    u32 slot = state.slot[state.side];
    // Drain turns first so a cursor move and an insert in one frame agree.
    int ct = in_cursor_turn; in_cursor_turn = 0;
    int gt = in_grey_turn; in_grey_turn = 0;
    if (slot < 14) { in_ins_tail = in_ins_head; state.erase_seen = in_erase; return; }
    u32 b = slot - 14;
    u8* layer = state.black[state.side];
    u32 len = layer[MF_BLK_LENGTHS_AT + b];
    state.cursor_acc += ct;
    while (state.cursor_acc >= 2048) { state.cursor_acc -= 2048; if (state.cursor[state.side] + 1 < len) ++state.cursor[state.side]; }
    while (state.cursor_acc <= -2048) { state.cursor_acc += 2048; if (state.cursor[state.side]) --state.cursor[state.side]; }
    state.grey_acc += gt;
    int dlen = 0;
    while (state.grey_acc >= 1024) { state.grey_acc -= 1024; ++dlen; }
    while (state.grey_acc <= -1024) { state.grey_acc += 1024; --dlen; }
    if (dlen) {
        int nl = (int)len + dlen;
        if (nl < 1) nl = 1;
        if (nl > 32) nl = 32;
        if ((u32)nl != len) {
            black_edit_begin(object, now_ms);
            layer[MF_BLK_LENGTHS_AT + b] = (u8)nl; len = (u32)nl;
            if (state.cursor[state.side] >= len) state.cursor[state.side] = len - 1;
            black_touch(now_ms); borrow_sync(b); seen_now(object);
        }
    }
    if (in_erase != state.erase_seen) {
        state.erase_seen = in_erase;
        black_edit_begin(object, now_ms);
        u8* c = mf_blk_slot(layer, b) + state.cursor[state.side] * 4;
        c[0] = MF_EMPTY; c[1] = 127; c[2] = MF_EMPTY; c[3] = 127;
        black_touch(now_ms); borrow_sync(b); seen_now(object);
    }
    while (in_ins_tail != in_ins_head) {
        u32 ev = in_ins_ring[in_ins_tail & 31];
        in_ins_tail = in_ins_tail + 1;
        // Exact pitch of that piano key now (synth octave included).
        NoteRecord r = ((NoteRecordFn)(u32)NOTE_RECORD_AT)((int)(ev & 0xff), (int)(ev >> 8));
        u32 note = r.note;
        if (note > 127) continue;
        black_edit_begin(object, now_ms);
        u8* c = mf_blk_slot(layer, b) + state.cursor[state.side] * 4;
        u32 hand = c[0] == MF_EMPTY ? 0 : 1;   // free hand, else second (full step: second replaced)
        c[hand * 2] = (u8)note;
        c[hand * 2 + 1] = (u8)(ev >> 8);
        state.cursor[state.side] = state.cursor[state.side] + 1 >= len ? 0 : state.cursor[state.side] + 1;
        black_touch(now_ms); borrow_sync(b); seen_now(object);
        op1f_log(3, LOG_FILE, 21, "middle finger: black %u insert note %u cursor %u len %u",
                 b, note, state.cursor[state.side], len);
    }
}

// ---- visuals ------------------------------------------------------------------
static void paint_rulers(void* canvas, u32 now_ms) {
    MfHistory* h = &state.hist[state.side];
    for (u32 i = 0; i < (u32)MF_UNDO_DEPTH; ++i) {
        int y = 72 + (int)i * 7;
        op1f_paint_line(canvas, 2, y, i < h->undo_count ? 8 : 5, y, 2, i < h->undo_count ? INK : DIM);
    }
    for (u32 i = 0; i < (u32)MF_BANKS; ++i) {
        int y = 88 + (int)i * 12;
        if (i == state.page[state.side]) op1f_paint_box(canvas, 471, y - 3, 7, 7, OCHRE);
        else op1f_paint_line(canvas, 473, y, 476, y, 2, DIM);
    }
    if (now_ms < state.flash_until_ms && state.flash_action)
        op1f_paint_box(canvas, 1, 60, 9, 5, RED);
}
// Stock's keyboard highlight, repainted whole from measured stock pixels
// (mf_stock_keys.h) so the pill stock lit for a borrowed, guest, latched
// or boot slot never has to be known: all seven pills, both dot places
// black, then the engaged keys bone (v6.4: both, or the selection at
// rest) and the half dot(s) (low = right, high = left, as stock). The screen
// is drawn whole each frame, so stock's black ellipses need no restoring.
// ~2,300 pixels in ten blocks at most; the tick row it replaces scanned ten
// patterns a frame.
static void paint_keyboard(void* canvas) {
    u32 side = state.side, mask = 0;
    u32 pr = in_pair[side] & 0xffu, jo = (in_pair[side] >> 8) & 0xffu;
    if (pr && pr <= 24) mask |= 1u << (pr - 1);
    if (jo && jo <= 24) mask |= 1u << (jo - 1);
    for (u32 b = 0; b < 10; ++b)   // a held empty black lights, evicting nothing
        if (((in_disp_held >> (14 + b)) & 1u) && (in_disp_seq[14 + b] >> 31) == side
            && ((in_blk_empty[side] >> b) & 1u)) mask |= 1u << (14 + b);
    if (!mask) { u32 d = in_disp[side]; mask = 1u << (d > 23 ? 0 : d); }  // rest: selection, as stock
    u32 pills = 0, ells = 0, halves = 0;   // halves: bit0 low, bit1 high
    for (u32 d = 0; d < 24; ++d) {
        if (!((mask >> d) & 1u)) continue;
        u32 hi = d < 14 ? d >= 7 : d >= 19;
        halves |= hi ? 2u : 1u;
        if (d < 14) pills |= 1u << (hi ? d - 7 : d);
        else ells |= 1u << (hi ? d - 19 : d - 14);   // no %: no modulo helper to link
    }
    for (u32 i = 0; i < 7; ++i)
        op1f_paint_block(canvas, 189 + (int)i * 15, 191, 11, 25,
                         ((pills >> i) & 1u) ? MF_PILL_LIT : MF_PILL_UNLIT, 11, -1);
    for (u32 e = 0; e < 5; ++e)
        if ((ells >> e) & 1u)
            op1f_paint_block(canvas, 128 + MF_ELL_X[e], 176, 11, 10,
                             MF_ELL_B[e] ? MF_ELL_BONE_B : MF_ELL_A, 11, -1);
    // Both dots when the pair spans the halves: the folded keyboard can
    // say both positions and both halves, no more (v6.4 head).
    op1f_paint_box(canvas, 167, 193, 11, 11, BLACK);
    op1f_paint_box(canvas, 302, 193, 11, 11, BLACK);
    if (halves & 2u) op1f_paint_block(canvas, 167, 193, 11, 11, MF_DOT_LEFT, 11, -1);
    if (halves & 1u) op1f_paint_block(canvas, 302, 193, 11, 11, MF_DOT_RIGHT, 11, -1);
}
static void paint_edit_strip(void* canvas) {
    u32 slot = state.slot[state.side];
    if (slot < 14) return;
    u32 b = slot - 14;
    const u8* layer = state.black[state.side];
    u32 len = layer[MF_BLK_LENGTHS_AT + b];
    const u8* c = mf_blk_slot_c(layer, b);
    op1f_paint_box(canvas, 112, 12, 256, 62, BLACK);
    op1f_paint_line(canvas, 112, 12, 367, 12, 1, DIM);
    op1f_paint_line(canvas, 112, 73, 367, 73, 1, DIM);
    for (u32 s = 0; s < 32; ++s) {
        int x = 122 + (int)s * 7;
        for (u32 hand = 0; hand < 2; ++hand) {
            int y = hand ? 42 : 28;
            u32 note = c[(s * 2 + hand) * 2];
            op1f_paint_box(canvas, x, y, 4, 4, note == MF_EMPTY ? DIM : s < len ? INK : OCHRE);
        }
        if (!(s & 3)) op1f_paint_box(canvas, x + 1, 58, 2, 5, s < len ? OCHRE : DIM);
        if (s == state.cursor[state.side]) {
            op1f_paint_line(canvas, x - 2, 24, x + 5, 24, 1, OCHRE);
            op1f_paint_line(canvas, x - 2, 50, x + 5, 50, 1, OCHRE);
            op1f_paint_line(canvas, x - 2, 24, x - 2, 50, 1, OCHRE);
            op1f_paint_line(canvas, x + 5, 24, x + 5, 50, 1, OCHRE);
        }
    }
}

static const char* const LABELS[10] = { "UNDO", "REDO", "COPY", "PASTE", "VARY",
                                        "RESTORE", "PAGE-", "PAGE+", "SAVE", "LOAD" };
static const char LINE_DEFAULT[] = "BLACK=PATTERNS, ANY TWO, S+HELP GUIDE";
static void set_text(const char* part, const char* text, unsigned align) {
    if (state.picture) op1f_text_set(state.picture, part, text, 0, align);
}
static void show_part(void* part, int on) { if (part) op1f_show(part, on); }
static u32 put_str(char* out, u32 at, const char* s) {
    for (u32 i = 0; s[i] && at < 54; ++i) out[at++] = s[i];
    out[at] = 0; return at;
}

static void overlay_make() {
    state.picture_tried = 1;
    state.picture = op1f_picture(&op1f_card_middle_finger, "middlefinger.svg");
    if (!state.picture) {
        op1f_log(2, LOG_FILE, 8, "middle finger: its help picture could not be made; no overlay");
        return;
    }
    set_text("mfBrand", "MIDDLE FINGER", OP1F_LEFT);
    set_text("mfLo", "LO", OP1F_LEFT);
    set_text("mfHi", "HI", OP1F_LEFT);
    set_text("mfLine1", LINE_DEFAULT, OP1F_LEFT);
    set_text("mfLine2", "ORANGE JOIN/REPLACE/FILL, OCHRE SWING", OP1F_LEFT);
#if MF_SEQBANK_PASSTHROUGH
    set_text("mfLine3", in_seqbank ? "SHIFT+NOTE, GREY LEN, BLUE=SEQBANK"
                                   : "SHIFT+NOTE EDITS, GREY LENGTH", OP1F_LEFT);
#else
    set_text("mfLine3", "SHIFT+NOTE EDITS, GREY LENGTH", OP1F_LEFT);
#endif
    for (u32 i = 0; i < 10; ++i) {
        char lab[9] = "mfLab0", red[10] = "mfLab0r", key[9] = "mfKey0r";
        lab[5] = red[5] = key[5] = (char)('0' + i);
        set_text(lab, LABELS[i], OP1F_CENTRE);
        set_text(red, LABELS[i], OP1F_CENTRE);
        show_part(op1f_text_node(state.picture, red), 0);
        show_part(op1f_node(state.picture, key), 0);
    }
    state.state_key = 0xffffffffu; state.line_key = 0; state.preview_shown = 0;
}
static void overlay_state() {
    u32 key = (state.page[state.side] + 1) | (state.side << 4) | (state.slot[state.side] << 8)
            | (state.hist[state.side].undo_count << 16);
    if (key == state.state_key) return;
    state.state_key = key;
    char line[56]; u32 at = 0;
    at = put_str(line, at, "PAGE ");
    line[at++] = (char)('1' + state.page[state.side]); line[at] = 0;
    at = put_str(line, at, state.side ? " SYNTH " : " DRUM ");
    at = put_str(line, at, SLOT_NAMES[state.slot[state.side]]);
    at = put_str(line, at, "  UNDO ");
    u32 d = state.hist[state.side].undo_count;
    if (d > 9) { line[at++] = '1'; line[at++] = (char)('0' + d - 10); }
    else line[at++] = (char)('0' + d);
    line[at] = 0;
    set_text("mfState", line, OP1F_RIGHT);
}
// Footer line 1: the previewed op with its object named, else a refusal
// notice, else the standing rule. Re-set only on a change.
static void overlay_line(u32 action) {
    u32 key = action | (state.notice_on << 8) | (state.slot[state.side] << 12)
            | (state.page[state.side] << 20) | (state.hist[state.side].undo_count << 24);
    if (!action && state.notice_on) key ^= 0x80000000u ^ (u32)state.notice[0] << 4 ^ (u32)state.notice[1];
#if MF_SEQBANK_PASSTHROUGH
    if (in_sb_armed) key ^= 0x40000000u;
#endif
    if (key == state.line_key) return;
    state.line_key = key;
    char line[56]; u32 at = 0; line[0] = 0;
    const char* sel = SLOT_NAMES[state.slot[state.side]];
#if MF_SEQBANK_PASSTHROUGH
    if (in_sb_armed) {   // the hand-off previewed, in the ops' own words
        set_text("mfLine1", "RELEASE HELP: SEQBANK, BLUE CANCELS", OP1F_LEFT);
        return;
    }
#endif
    if (!action) {
        set_text("mfLine1", state.notice_on ? state.notice : LINE_DEFAULT, OP1F_LEFT);
        return;
    }
    switch (action) {
    case ACT_UNDO: at = put_str(line, at, state.hist[state.side].undo_count ? "RELEASE: UNDO" : "NOTHING TO UNDO"); break;
    case ACT_REDO: at = put_str(line, at, state.hist[state.side].redo_count ? "RELEASE: REDO" : "NOTHING TO REDO"); break;
    case ACT_COPY: at = put_str(line, at, "RELEASE: COPY "); at = put_str(line, at, sel); break;
    case ACT_PASTE: at = put_str(line, at, state.have_clip ? "RELEASE: PASTE TO " : "CLIPBOARD EMPTY");
                    if (state.have_clip) at = put_str(line, at, sel);
                    break;
    case ACT_VARY: at = put_str(line, at, "RELEASE: VARY "); at = put_str(line, at, sel); break;
    case ACT_RESTORE:
        if (mf_factory(state.side, state.page[state.side])) {
            at = put_str(line, at, "RELEASE: RESTORE "); at = put_str(line, at, sel);
            at = put_str(line, at, " - HOLD = FACTORY");
        } else { at = put_str(line, at, "RELEASE: RESTORE "); at = put_str(line, at, sel); at = put_str(line, at, " - NO FACTORY"); }
        break;
    case ACT_PAGE_PREV: case ACT_PAGE_NEXT: {
        u32 to = action == ACT_PAGE_PREV ? (state.page[state.side] + 7) & 7 : (state.page[state.side] + 1) & 7;
        at = put_str(line, at, "RELEASE: PAGE ");
        line[at++] = (char)('1' + state.page[state.side]);
        at = put_str(line, at, " TO ");
        line[at++] = (char)('1' + to); line[at] = 0;
        break; }
    case ACT_BANK_SAVE: at = put_str(line, at, "RELEASE: SAVE BANK "); line[at++] = (char)('1' + state.page[state.side]); line[at] = 0; break;
    case ACT_BANK_LOAD: at = put_str(line, at, "RELEASE: LOAD BANK "); line[at++] = (char)('1' + state.page[state.side]); line[at] = 0; break;
    default: at = put_str(line, at, LINE_DEFAULT); break;
    }
    (void)at;
    set_text("mfLine1", line, OP1F_LEFT);
}
static void overlay_preview(u32 action) {
    if (action == state.preview_shown || !state.picture) return;
    for (u32 i = 0; i < 10; ++i) {
        if (i + 1 != state.preview_shown && i + 1 != action) continue;
        char lab[9] = "mfLab0", red[10] = "mfLab0r", key[9] = "mfKey0r";
        lab[5] = red[5] = key[5] = (char)('0' + i);
        int lit = action == i + 1;
        show_part(op1f_node(state.picture, key), lit);
        show_part(op1f_text_node(state.picture, red), lit);
        show_part(op1f_text_node(state.picture, lab), !lit);
    }
    state.preview_shown = action;
}
static void overlay_close() {
    if (!state.overlay) return;
    state.overlay = 0;
    state.overlay_grace = 12;
    overlay_preview(0);
    state.notice_on = 0; state.line_key = 0xffffffffu;
    op1f_page_close(&op1f_card_middle_finger);
}
#if MF_SEQBANK_PASSTHROUGH
// The hand-off, frame thread only. Physical HELP is already up (its
// release armed this), so the firmware key state is clean: no second
// down on a held key. Wait for the overlay gone and the plain FINGER
// screen back, borrows restored (seqbank snapshots "your pattern" --
// it must never snapshot a swapped slot), shift clear (a synthetic key
// dispatched under shift is a shifted key). Then one synthetic HELP
// tap through the same queue the pattern keys use; the input ignores
// exactly that down, and the ignore is cleared with the up either way,
// so a tap the base never offers us cannot eat a later real HELP.
static void sb_frame(const Op1fFrame* now) {
    if (in_sb_pending && !state.sb_stage) {
        in_sb_pending = 0;
        if (hold_on(state.side) && in_borrowed) {   // as the mutating ops: never under a latched swap
            ++state.sb_drops; say("HOLD OFF FIRST");
            op1f_log(2, LOG_FILE, 31, "middle finger: seqbank hand-off refused, HOLD latched a borrowed slot");
            return;
        }
        if (in_borrowed) borrows_stop_all();
        overlay_close();
        state.sb_stage = 1; state.sb_frames = 0;
    }
    if (state.sb_stage == 1) {
        if (++state.sb_frames > 180) {   // ~3 s: the player moved on; drop it whole
            state.sb_stage = 0; ++state.sb_drops;
            op1f_log(2, LOG_FILE, 32, "middle finger: seqbank hand-off dropped, plain finger never came back (screen %u page %u borrowed %u shift %u)",
                     now->screen, now->page ? 1u : 0u, in_borrowed, in_shift_held);
            return;
        }
        if (now->screen != (u32)SCREEN_FINGER || now->page || now->disk || now->popup
            || in_borrowed || in_white_home || in_shift_held || now->shift || in_help) return;
        in_ignore_help = 1;
        post_key((u32)KEY_HELP, 127);
        ++state.sb_posts;
        state.sb_stage = 2; state.sb_frames = 0;
        op1f_log(3, LOG_FILE, 33, "middle finger: synthetic HELP posted for seqbank (post %u)", state.sb_posts);
    } else if (state.sb_stage == 2 && ++state.sb_frames >= 12) {
        post_key((u32)KEY_HELP, 0);
        u32 offered = !in_ignore_help;
        in_ignore_help = 0;   // never left armed against a real key
        state.sb_stage = 0;
        op1f_log(3, LOG_FILE, 34, "middle finger: synthetic HELP up; its down was %s (ignored %u, screen %u, other page %u)",
                 offered ? "offered here and yielded" : "NEVER offered here", in_sb_ignored,
                 now->screen, now->page && now->page != &op1f_card_middle_finger ? 1u : 0u);
    }
}
#endif
static void overlay_frame() {
    if (!state.picture) return;
    if (in_help) {
        overlay_state();
        overlay_preview(in_preview);
        overlay_line(in_preview);
        if (!state.overlay) {
            if (state.overlay_retry) { --state.overlay_retry; return; }
            if (op1f_page_show(&op1f_card_middle_finger, state.picture, 0)) state.overlay = 1;
            else state.overlay_retry = 30;
        }
    } else if (state.overlay) overlay_close();
}

enum { ACT_FACTORY = 11 };
static u32 recording() {
    u32 r = *(const volatile u32*)W_REC;
    return r == 3 || r == 4 || r == 6;
}
static void flush_black(u32 now_ms, u32 disk) {
    u32 s = state.side;
    if (!state.black_dirty[s] || disk || recording()) return;
    if (now_ms - state.black_dirty_ms[s] < (u32)WRITE_QUIET_MS) return;
    if (save_black(s, state.page[s]) != 1) state.black_dirty_ms[s] = now_ms;  // stay dirty, retry
}
static void queue_op(u32 action, u8* object, u32 disk, u32 now_ms) {
    if (action == ACT_COPY) { apply(action, object, disk, now_ms); return; }
    if (hold_on(state.side) && in_borrowed) {
        // Stock may have a borrowed slot latched; no op may write under
        // it, and posting a down to stop it could start an evicted one.
        ++state.refused; say("HOLD OFF FIRST"); return;
    }
    if (state.sync_active) { state.pending = action; return; }
    if (in_borrowed) { borrows_stop_all(); state.pending = action; return; }
    if (action == ACT_FACTORY) factory_reset(object, now_ms);
    else apply(action, object, disk, now_ms);
}

// Selection is v6.3's key (head): stock's edit target reverts with its
// highlight, measured, so this one does too. v6.4 lights the engaged
// pair around it without moving it.
static void selection_sync(u32 side) {
    u32 d = in_disp[side];
    if (d > 23 || state.slot[side] == d) return;
    state.slot[side] = d;
    if (d >= 14) state.cursor[side] = 0;
    state.cursor_acc = 0; state.grey_acc = 0;
}

// What the input needs of the object and layer, published each frame it
// sees them: the play mode the engaged set follows, and which blacks are
// empty (never posted to stock, so never in that set).
static void disp_frame_state(u8* object) {
    in_playmode[state.side] = mf_word(object, MF_PLAYMODE_AT);
    if (!state.black_loaded[state.side]) return;
    u32 empty = 0;
    for (u32 b = 0; b < 10; ++b) {
        const u8* c = mf_blk_slot_c(state.black[state.side], b);
        u32 i = 0;
        while (i < (u32)MF_CELLS && c[i * 2] == (u8)MF_EMPTY) ++i;   // first note decides
        if (i == (u32)MF_CELLS) empty |= 1u << b;
    }
    in_blk_empty[state.side] = empty;
}

extern "C" void middlefinger_frame(const Op1fFrame* now) OP1F_NAMED("middlefinger_frame");
extern "C" void middlefinger_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    ++state.frame_no;
    state.frame_shift = now->shift; state.frame_disk = now->disk;
#if MF_SEQBANK_PASSTHROUGH
    in_seqbank = &op1f_seqbank_browse != 0;   // address only, never called
#endif
    if (!state.picture_tried) overlay_make();
    if (!interfaces_ok()) { in_gate = 0; return; }
#if MF_SEQBANK_PASSTHROUGH
    sb_frame(now);
    u32 other_page = now->page && now->page != &op1f_card_middle_finger ? 1u : 0u;
#endif
    borrows_progress();

    // The gate: stock's own words. Instrument 0 synth / 1 drum; MF side
    // 1 synth / 0 drum.
    u32 inst = *(const volatile u32*)W_INSTRUMENT;
    u32 side = inst ? 0 : 1;
    u32 type = *(const volatile u32*)(W_TYPES + (inst ? 4 : 0));
    u32 onb = *(const volatile u8*)(inst ? W_ON_DRUM : W_ON_SYNTH);
    u32 changing = *(const volatile u8*)W_CHANGING;
    u32 raw_gate = type == (u32)TYPE_FINGER && onb && !changing && !now->disk && !now->popup;
#if MF_SEQBANK_PASSTHROUGH
    if (other_page) raw_gate = 0;   // seqbank browsing: whites are stock's, no borrow under its loads
#endif

    u32 on = now->screen == (u32)SCREEN_FINGER || now->page == &op1f_card_middle_finger ? 1 : 0;
    if (on) state.overlay_grace = 0;
    else if (state.overlay_grace && state.on_screen) { --state.overlay_grace; on = 1; }
    in_finger = on;
    state.side = side;
    in_gate_side = side;
    in_gate = raw_gate && state.black_loaded[side] && state.page_known == 1;
    // An instrument switch kills stock HOLD (measured); so does the
    // sequencer going off or changing. A popup or disk mode does not.
    if (state.have_prev_side && side != state.prev_side) { in_hold_mask = 0; in_pair[0] = in_pair[1] = 0; }
    if (type != (u32)TYPE_FINGER || !onb || changing) { in_hold_mask &= ~(1u << side); in_pair[side] = 0; }
    state.prev_side = side; state.have_prev_side = 1;
    hold_frame();
    for (u32 i = 0; i < 24; ++i) {
        Borrow* B = entry_at(i);
        if (B->active && (B->side != side || !raw_gate)) {
            if (i < 10) state.suppressed |= 1u << i;
            else if ((in_white_taken >> (i - 10)) & 1u) state.white_suppressed |= 1u << (i - 10);
            entry_release(B);
        }
    }

    for (u32 w = 0; w < 14; ++w)
        if (state.replay[w].active && (state.replay[w].side != side || !raw_gate)) {
            if ((in_white_taken >> w) & 1u) state.white_suppressed |= 1u << w;
            state.replay[w].active = 0; state.replay[w].stock_down = 0; state.replay[w].down_pending = 0;
            in_white_phys &= ~(1u << w); refresh_masks();
        }
    if (!on) {
        if (state.on_screen) { state.on_screen = 0; in_help = 0; in_preview = 0; overlay_close(); }
        state.restore_timing = 0;
        // Off the finger screen blacks still play (tape, sound, mixer):
        // the getter only when a black key needs it, never as first caller
        // (this side was seen on the finger screen or the gate is closed).
        if (in_gate && (in_black_held || in_borrowed || in_white_taken || in_white_home)) {
            u8* object = (u8*)((GetterFn)(u32)GETTER_AT)();
            if (object && mf_object_sane(object) && (object[MF_SYNTH_AT] ? 1u : 0u) == side) {
                u32 sel = in_select; in_select = 0;
                if (sel) state.slot[side] = sel - 1;
                disp_frame_state(object);
                player_frame(object, 0);
            }
        }
        selection_sync(side);
        in_black_sel = state.slot[side] >= 14;
        flush_black(now->ms, now->disk);
        if (!now->disk && !recording())
            for (u32 i = 0; i < 2; ++i) if (state.journal_dirty[i]) journal_write(i);
        return;
    }

    u8* object = (u8*)((GetterFn)(u32)GETTER_AT)();
    if (!object || !mf_object_sane(object)) {
        if (!state.on_screen) {
            state.on_screen = 1; ++state.refused;
            op1f_log(2, LOG_FILE, 4, "middle finger: finger object failed its sanity check; nothing written");
        }
        return;
    }
    state.side = object[MF_SYNTH_AT] ? 1 : 0;
    if (!state.page_known) page_state_load();
    if (state.page_known == 1 && !state.journal_checked[state.side]) journal_restore(object);
    if (!state.live_checked[state.side]) live_seed(object);
    disp_frame_state(object);
    in_gate = raw_gate && state.black_loaded[state.side] && state.page_known == 1;
    MfHistory* h = &state.hist[state.side];
    if (!state.on_screen) {
        state.on_screen = 1;
        make_snap(object, h->baseline);
        h->have_baseline = 1;
        if (!h->have_seen) seen_now(object);
        op1f_log(3, LOG_FILE, 5, "middle finger: finger screen, side %u, page %u, slot %u, undo %u, blacks %u",
                 state.side, state.page[state.side], state.slot[state.side], h->undo_count,
                 state.black_loaded[state.side]);
    }
    u32 sel = in_select; in_select = 0;
    if (sel && sel - 1 != state.slot[state.side]) {
        state.slot[state.side] = sel - 1;
        if (sel - 1 >= 14) state.cursor[state.side] = 0;
        state.cursor_acc = 0; state.grey_acc = 0;
    }
    selection_sync(state.side);
    in_black_sel = state.slot[state.side] >= 14;

    // Change detection on the logical object: a swap is never an edit.
    if (h->have_seen && mf_state_hash(logical_of(object)) != mf_state_hash(h->seen)) {
        if (now->ms - state.last_change_ms > (u32)COALESCE_MS) {
            mf_push_undo(h, h->seen);
            ++state.edits;
        } else h->redo_count = 0;   // a coalesced edit is still a new edit
        state.white_invalid[state.side] = 0;   // a real edit replaces unreadable bytes
        state.last_change_ms = now->ms;
        seen_now(object);
    }

    editor_frame(object, now->ms);

    u32 queued = in_action;
    if ((queued >> 8) != state.action_seen) {
        state.action_seen = queued >> 8;
        state.notice_on = 0;
        queue_op(queued & 0xff, object, now->disk, now->ms);
        state.flash_until_ms = now->ms + FLASH_MS;
    } else if (state.pending && !in_borrowed && !state.sync_active && !now->disk) {
        u32 action = state.pending;
        state.pending = 0;
        if (action == ACT_FACTORY) factory_reset(object, now->ms);
        else apply(action, object, 0, now->ms);
        state.flash_until_ms = now->ms + FLASH_MS;
    }

    // Hold RESTORE under HELP: factory page at the threshold, once.
    if (in_restore_downs != state.restore_seen) {
        state.restore_seen = in_restore_downs;
        state.restore_timing = 1; state.restore_since = now->ms;
    }
    if (state.restore_timing && in_restore_held && in_help) {
        if (!in_restore_fired && now->ms - state.restore_since >= (u32)HOLD_MS) {
            in_restore_fired = 1;
            queue_op(ACT_FACTORY, object, now->disk, now->ms);
            state.flash_action = ACT_RESTORE;
            state.flash_until_ms = now->ms + FLASH_MS;
        }
    } else state.restore_timing = 0;

    if (in_gate && !state.pending) player_frame(object, 1);
    else if (in_borrowed && object[4]) { state.dirty_owed[state.side] = 1; object[4] = 0; }
    flush_black(now->ms, now->disk);
    if (!now->disk && !recording())
        for (u32 i = 0; i < 2; ++i) if (state.journal_dirty[i]) journal_write(i);

    overlay_frame();
#if MF_SEQBANK_PASSTHROUGH
    if (now->canvas && !state.overlay && !other_page) {
#else
    if (now->canvas && !state.overlay) {
#endif
        paint_rulers(now->canvas, now->ms);
        // Only where the keyboard is stock's finger keyboard and the
        // sequencer is on: a popup, the seq-off notice or an unknown
        // page (gate closed) stays stock's pixels exactly.
        if (now->screen == (u32)SCREEN_FINGER && in_gate) paint_keyboard(now->canvas);
        if (now->shift && !in_help) paint_edit_strip(now->canvas);
    }

    if (--state.countdown <= 0) {
        state.countdown = PERIOD_FRAMES;
        op1f_log(3, LOG_FILE, 6,
                 "middle finger: edits %u undos %u redos %u copies %u pastes %u varies %u restores %u page %u bankops %u refused %u seeded %u starts %u borrows-back %u blackwrites %u collisions %u shiftref %u seen %u replays %u guests %u syncs %u holdkeeps %u",
                 state.edits, state.undos, state.redos, state.copies, state.pastes, state.varies,
                 state.restores, state.page[state.side], state.bank_ops, state.refused, state.seeded,
                 state.starts, state.borrow_restores, state.black_writes, in_collisions, in_shift_refused, in_seen, state.replays, state.guests, state.syncs, state.hold_keeps);
    }
}
