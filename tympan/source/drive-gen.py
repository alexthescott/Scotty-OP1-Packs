import pathlib,shutil,json,math,re
H=pathlib.Path.home(); SRC=H/"workspace/op1f-packs/tympan-v14.3-perf/code/candidate/source"
P=H/"workspace/op1f-packs/tympan-drive/prototype"
def fresh(name):
 d=P/name/"source"; shutil.rmtree(P/name,ignore_errors=True); d.mkdir(parents=True)
 for f in SRC.iterdir(): shutil.copy(f,d/f.name)
 return d
def sub(p,a,b,n=1):
 t=p.read_text(); assert t.count(a)>=n,(p,a[:80],t.count(a)); p.write_text(t.replace(a,b,n) if n>0 else t.replace(a,b))
def suball(p,a,b,expect):
 t=p.read_text(); assert t.count(a)==expect,(p,a[:80],t.count(a)); p.write_text(t.replace(a,b))
# A trim only
d=fresh("A-trim")
sub(d/"tympan.cpp","enum { DRUM_TRIM_NUM = 5, DRUM_TRIM_SHIFT = 3 };",
"enum { DRUM_TRIM_NUM = 7, DRUM_TRIM_SHIFT = 3 };  // PROTOTYPE A: 7/8, +2.92 dB vs v14.4 (LEVEL.md), space kept")
# control for bit-exact test (host only): v14.4 at 13/16
d=fresh("control-1316")
sub(d/"tympan.cpp","enum { DRUM_TRIM_NUM = 5, DRUM_TRIM_SHIFT = 3 };","enum { DRUM_TRIM_NUM = 13, DRUM_TRIM_SHIFT = 4 };")
# B drive
d=fresh("B-drive")
mult=[round(256*10**(9*x/100/20)) for x in range(101)]
mk=[round(256*10**(1.5*x/100/20)) for x in range(101)]
bias=[round(3600*(x/100)**1.5) for x in range(101)]
assert mult[0]==256 and mk[0]==256 and bias[0]==0
def tab(n,a): return f"static const short {n}[101] = {{\n    "+",".join(str(x) for x in a)+"};\n"
c=d/"tympan.cpp"
sub(c,"enum { DRUM_TRIM_NUM = 5, DRUM_TRIM_SHIFT = 3 };",
"""enum { DRUM_TRIM_NUM = 13, DRUM_TRIM_SHIFT = 4 };  // PROTOTYPE B: 13/16, +2.28 dB vs v14.4
// PROTOTYPE B DRIVE (PORTA-AGE.md): +9 dB exponential into the EXISTING tanh,
// DRIVE_COMP stays indexed by age only (uncompensated = level+grit), +1.5 dB
// makeup, pre-shaper bias 3600*(d/100)^1.5 with its DC subtracted post-shaper
// (evens), tone -6 idx max above 50, total gain_q8 cap 1020 (table-safe, no per-sample clamp; 1280+clamp measured +2,075 strict MP-7 peak, rejected), lock <=20.
// d=0: mult/makeup unity, bias 0 -> trim-matched dry bit-exact. Space DSP
// forced 0 (code/voice_bytes NOT yet excised: prototype, see PROTOTYPE.md).
"""+tab("DRIVE_MULT_Q8",mult)+tab("DRIVE_MAKEUP_Q8",mk)+tab("DRIVE_BIAS",bias))
sub(c,"    // x is clamped16 and gain_q8 <= 848, so u stays inside the table.",
"    // x is clamped16 and gain_q8 <= 1020 (B cap, proved: u in 512..261628), so u stays inside the table, no per-sample clamp.")
sub(c,'static const int FALLBACK[P_MORE] = {38,36,44,20,24,10,2,24,0};  // WALTZ-ish starts\n    if (!val || more_count < (unsigned)P_MORE) val = FALLBACK;',
'static const int FALLBACK[P_MORE] = {38,36,44,20,24,10,2,24,0,20};  // WALTZ-ish starts + drive\n    if (!val || more_count < 9u) { val = FALLBACK; more_count = (unsigned)P_MORE; }  // B: 9-value old sound must not fall back whole')
sub(c,"""    int drive_amt = clampi((int)kit.drive + dage, 0, 99);
    int gain_q8 = TYMPAN_DRIVE_GAIN[drive_amt];""",
"""    int drive_amt = clampi((int)kit.drive + dage, 0, 99);
    int drv = clampi(more_count > 9u ? val[P_DRIVE] : 20, 0, locked ? 20 : 100);
    int gain_q8 = (TYMPAN_DRIVE_GAIN[drive_amt] * DRIVE_MULT_Q8[drv]) >> 8;
    if (gain_q8 > 1020) gain_q8 = 1020;""")
sub(c,"    int tone_a = TYMPAN_LP[clampi(tone_idx, 8, 99)];",
"    if (drv > 50) tone_idx -= (drv - 50) >> 3;  // B: max -6, fizz manners not voicing\n    int tone_a = TYMPAN_LP[clampi(tone_idx, 8, 99)];")
# bias after slew: anchor on warm_q15 line
sub(c,"    int warm_q15 = 32768 - age_abs * 90;",
"    int drive_bias = DRIVE_BIAS[drv];\n    int drive_bias_out = drive_eval(TYMPAN_DRIVE, drive_bias, gain_q8);  // slewed gain, no DC step\n    int warm_q15 = 32768 - age_abs * 90;")
sub(c,"    int space_amt = clampi(val[P_SPACE], 0, locked ? 25 : 100);",
"    int space_amt = 0;  // B: SPACE replaced by DRIVE; stored slot 6 ignored in DSP, kept for v14.4 revert")
sub(c,"    master = (master * DRUM_TRIM_NUM) >> DRUM_TRIM_SHIFT;  // v14 -4.08 dB, see top",
"    master = (master * DRUM_TRIM_NUM) >> DRUM_TRIM_SHIFT;\n    master = (master * DRIVE_MAKEUP_Q8[drv]) >> 8;  // B makeup, unity at 0")
suball(c,"int driven = drive_eval(drive_tab, clamp16(mix), gain_q8);",
"int driven = drive_eval(drive_tab, clamp16(mix + drive_bias), gain_q8) - drive_bias_out;",5)
sub(c,"    int wet_on = space_amt > 0 || v->wet_out != 0;","    int wet_on = 0;  // B: no wet, compiler can see it")
suball(c,"        dl[dl_at] = (short)clamp16(((dry * wet_send) >> 15) + fb_sig);\n        dl_at = (dl_at + 1u) & (u32)(DL_LINE - 1);\n","",5)  # B: delay line never written/read (audio identical, wet was 0)
h=d/"tympan.h"
sub(h,"P_LOCK = 8, P_MORE = 9 };  // v14: more values 0..8, append-only order",
"""P_LOCK = 8, P_DRIVE = 9, P_MORE = 10 };  // B: drive APPENDED 9, space 6 kept dead (append-only)
inline int tympan_drive_anchor(int kit) {  // PORTA-AGE: clean 20, aged 12, TEMPLE 16
    return kit == 29 ? 16 : (kit==5||kit==10||kit==17||kit==28) ? 12 : 20;
}""")
p=d/"tympan_page.cpp"
sub(p,"static unsigned place_of(u32 slot)",
"static int store_of(int param) { return param == P_SPACE ? P_DRIVE : param; }  // B: UI slot 6 = DRIVE, stored 9\nstatic unsigned place_of(u32 slot)")
# anchor_of + navigate space anchor -> drive (both occurrences identical lines in different funcs? kit vs target context)
sub(p,"""    int space = (int)k.echo_amt + ((int)k.room >> 1); if (space > 100) space = 100;
    const int a[P_COUNT] = {k.trans0, k.decay0, k.body0, k.age0, kit, k.metal_amt, space, 24};""",
"""    const int a[P_COUNT] = {k.trans0, k.decay0, k.body0, k.age0, kit, k.metal_amt, tympan_drive_anchor(kit), 24};""")
sub(p,"""    int space = (int)k.echo_amt + ((int)k.room >> 1); if (space > 100) space = 100;
    const int anchors[P_COUNT] = {k.trans0, k.decay0, k.body0, k.age0, target, k.metal_amt, space, 24};
    for (int i = 0; i < P_COUNT; ++i)
        if (i != P_KIT) op1f_more_set(&op1f_card_tympan, ASK, place_of(slot), i, anchors[i]);""",
"""    int space = (int)k.echo_amt + ((int)k.room >> 1); if (space > 100) space = 100;
    const int anchors[P_COUNT] = {k.trans0, k.decay0, k.body0, k.age0, target, k.metal_amt, tympan_drive_anchor(target), 24};
    for (int i = 0; i < P_COUNT; ++i)
        if (i != P_KIT) op1f_more_set(&op1f_card_tympan, ASK, place_of(slot), store_of(i), anchors[i]);
    op1f_more_set(&op1f_card_tympan, ASK, place_of(slot), P_SPACE, space);  // dead slot kept coherent for v14.4""")
sub(p,"if (op1f_more_get(&op1f_card_tympan, ASK, place_of(slot), param, &cur) != 0) continue;",
"if (op1f_more_get(&op1f_card_tympan, ASK, place_of(slot), store_of(param), &cur) != 0) continue;")
sub(p,"if (want != cur) op1f_more_set(&op1f_card_tympan, ASK, place_of(slot), param, want);",
"if (want != cur) op1f_more_set(&op1f_card_tympan, ASK, place_of(slot), store_of(param), want);")
sub(p,"if (op1f_more_get(&op1f_card_tympan, ASK, place_of(fslot), i, &x) != 0) x = pv[i];",
"if (op1f_more_get(&op1f_card_tympan, ASK, place_of(fslot), store_of((int)i), &x) != 0) x = pv[i];")
sub(p,"if (op1f_more_get(&op1f_card_tympan, ASK, place_of(where), i, &v) != 0) v = 0;",
"if (op1f_more_get(&op1f_card_tympan, ASK, place_of(where), store_of((int)i), &v) != 0) v = 0;")
sub(p,'"KIT", "METAL", "SPACE", "HUMAN"','"KIT", "METAL", "DRIVE", "HUMAN"')
b=d/"tympan_blob.inc"
sub(b,"            int fall = 256 - d2 + (q.space >> 1);",
"            int fall = 256 - d2;  // B: q.space is DRIVE now; no widening")
sub(b,"    int contrast = 158 + q.trans + (q.impulse >> 2);",
"    int contrast = 158 + q.trans + (q.impulse >> 2) + q.space;  // B drive: harder edge, denser core")
sub(b,"            int dens = (fall * contrast >> 8) + ((n * rough) >> 13) - 18;",
"            int dens = (fall * contrast >> 8) + ((n * rough) >> 13) - 18 + ((q.space * 51) >> 8);  // B: core fills in")
r=json.load(open(d/"recipe.json")); r["card"]["asks"][0]["more"].append({"name":"drive","low":0,"high":100,"start":20})
r["about"]="PROTOTYPE B (not shipped): Tympan with DRIVE replacing SPACE UI, drive appended as value 9, trim +2.28 dB. "+r["about"]
json.dump(r,open(d/"recipe.json","w"),indent=1)
print("gen ok",mult[20],mult[50],mult[100],mk[100],bias[20],bias[100])
