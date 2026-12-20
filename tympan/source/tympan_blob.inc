// The centre object: a 1-bit Bayer-dithered blob whose shading is
// 3D simplex lattice noise (the OpenSimplex family; the literal
// OpenSimplex BCC lattice was not used -- simplex gives the same
// gradient-noise look at a fraction of the fixed-point cost, and
// the frame budget is the binding constraint). Still at idle: the
// mask is cached and only blitted. A hit advances the noise's time
// axis and the blob settles over the next frames; a knob change
// re-forms it in place. Noise is evaluated on an 8 px grid and
// bilinearly interpolated to pixels, then thresholded against a
// 4x4 Bayer matrix -- 1-bit, no gradients, one palette ink.
// Fixed point throughout (Q12 coordinates), no division by a
// variable in the pixel loop, nothing allocated.
//
// Macro map: body = blob size and feature scale, age = fractional
// octaves (2, then the 3rd and 4th faded in) and roughness,
// transient = edge contrast and the hit
// impulse, decay = how far time travels per hit and how long the
// settle takes, kit = reseed (coordinate offset), metal = finer
// features, space = softer/wider falloff, human = per-hit jitter.

enum { BLOB_X = 136, BLOB_Y = 46, BLOB_W = 208, BLOB_H = 152,
       BLOB_CX = 240, BLOB_CY = 122, BLOB_CELL = 8,
       BLOB_GW = BLOB_W / BLOB_CELL + 1, BLOB_GH = BLOB_H / BLOB_CELL + 1 };

static const unsigned char BLOB_PERM[256] = {
18,15,127,71,47,248,7,130,136,144,67,241,254,145,68,59,54,57,61,38,163,154,56,215,250,83,84,216,75,23,188,155,237,224,111,135,196,27,89,65,173,33,206,217,151,156,17,142,12,234,240,226,121,131,102,251,40,182,64,4,253,232,108,210,159,118,78,37,199,139,55,194,212,80,66,189,140,134,207,20,105,115,245,157,29,73,46,30,195,219,255,114,42,94,53,125,81,181,100,193,76,200,19,221,101,70,148,190,124,146,77,223,177,10,227,203,149,202,25,28,82,41,109,187,252,147,198,69,128,45,43,0,138,126,122,213,229,239,123,120,204,183,220,50,167,39,48,174,228,186,26,185,90,9,62,225,218,168,85,24,236,243,63,137,31,162,133,175,6,107,191,208,93,119,14,233,96,211,197,158,74,214,178,192,86,87,170,35,184,246,60,164,117,242,150,36,209,152,230,153,72,113,231,3,92,172,112,180,132,166,201,2,104,11,97,235,205,143,98,16,1,49,116,165,34,247,88,8,160,244,103,22,222,51,176,44,110,52,169,129,21,141,95,13,179,106,58,161,91,5,249,238,171,79,99,32 };
// 12 edge gradients plus 4 repeats, so the hash is a mask, not a modulo
static const signed char BLOB_GRAD[16][3] = {
    {1,1,0},{-1,1,0},{1,-1,0},{-1,-1,0},{1,0,1},{-1,0,1},{1,0,-1},{-1,0,-1},
    {0,1,1},{0,-1,1},{0,1,-1},{0,-1,-1},{1,1,0},{0,-1,1},{-1,1,0},{0,-1,-1} };

// 3D simplex, Q12 in and out, roughly -4096..4096
static int blob_simplex(int x, int y, int z) {
    int a = x + y + z;
    // F3 = 1/3, split so it cannot overflow: (a * 1365) wraps int
    // for a > 1573248, and the kit seed times an octave crosses
    // that -- kits 20+ at f=4, kits 10+ at f=8, and any kit once
    // hit time has grown enough. Wrapped, the lattice coordinates
    // were garbage and the density saturated grid point to grid
    // point: TV static, not a blob (hardware, 2026-12-18, age
    // 30..40). The last term also repairs the constant itself:
    // 1365/4096 is 1/3 - 1/12288, an error that grows with the
    // coordinates (about 400 Q12 at a high kit's top octave,
    // whole lattice units after a long session's hit time, where
    // the blob fell apart again even with the overflow fixed).
    // Corrected, the skew is within a few Q12 of a/3 at any
    // coordinate the page can reach. This shifts the noise a
    // fraction of a feature against v12 -- the price of the
    // lattice being where the maths says it is.
    int q = a >> 12;
    int s = q * 1365 + (((a & 4095) * 1365) >> 12) + ((q * 1365) >> 12);
    int i = (x + s) >> 12, j = (y + s) >> 12, k = (z + s) >> 12;
    int m = i + j + k;
    int t = m * 683 - ((m * 1365) >> 12);   // G3 = 1/6, same correction (683 is 4096/6 + 1/3)
    int x0 = x - (i * 4096 - t), y0 = y - (j * 4096 - t), z0 = z - (k * 4096 - t);
    int i1, j1, k1, i2, j2, k2;
    if (x0 >= y0) {
        if (y0 >= z0)      { i1=1;j1=0;k1=0; i2=1;j2=1;k2=0; }
        else if (x0 >= z0) { i1=1;j1=0;k1=0; i2=1;j2=0;k2=1; }
        else               { i1=0;j1=0;k1=1; i2=1;j2=0;k2=1; }
    } else {
        if (y0 < z0)       { i1=0;j1=0;k1=1; i2=0;j2=1;k2=1; }
        else if (x0 < z0)  { i1=0;j1=1;k1=0; i2=0;j2=1;k2=1; }
        else               { i1=0;j1=1;k1=0; i2=1;j2=1;k2=0; }
    }
    int n = 0;
    for (int c = 0; c < 4; ++c) {
        int ci = c == 0 ? 0 : c == 1 ? i1 : c == 2 ? i2 : 1;
        int cj = c == 0 ? 0 : c == 1 ? j1 : c == 2 ? j2 : 1;
        int ck = c == 0 ? 0 : c == 1 ? k1 : c == 2 ? k2 : 1;
        int g = (ci + cj + ck) * 683;
        int dx = x0 - ci * 4096 + g, dy = y0 - cj * 4096 + g, dz = z0 - ck * 4096 + g;
        int t0 = 2458 - ((dx * dx + dy * dy + dz * dz) >> 12);   // 0.6 - r^2
        if (t0 <= 0) continue;
        int h = BLOB_PERM[(i + ci + BLOB_PERM[(j + cj + BLOB_PERM[(k + ck) & 255]) & 255]) & 255] & 15;
        int dot = BLOB_GRAD[h][0] * dx + BLOB_GRAD[h][1] * dy + BLOB_GRAD[h][2] * dz;
        int t2 = (t0 * t0) >> 12;
        n += (((t2 * t2) >> 12) * dot) >> 7;             // 32x, folded into the shift
    }
    return n;
}

struct BlobParams { int trans, decay, body, age, kit, metal, space, impulse, engine; };

// density grid (0..256) then the dithered mask (0 or 255 a pixel)
// One horizontal band a call (y0..y1, multiples of the cell): the
// page builds a new mask over two frames, so no frame pays the
// whole noise cost.
static void blob_build(const BlobParams& q, int time_q12, unsigned char* mask, int y0, int y1) {
    static short grid[BLOB_GH][BLOB_GW];
    // v14.3: body size no longer saturates at 39 (every anchor was
    // already capped; above it the blob measured SHRINKING and hits
    // could not grow it). 56 at body 0, ~72 at anchors, 93 at 100,
    // impulse on top; mask half-width 104, edge pixels re-checked.
    int rx = 56 + ((q.body * 24) >> 6) + (q.impulse >> 5);
    if (rx > 88) rx = 88;  // all-max edge pixels measured 0
    int ry = (rx * 46) >> 6;
    // Age fades the upper octaves in instead of switching them:
    // the 3rd (f=4) gains one weight unit an age step, 0 at age 0
    // to its old 64 at 64; the 4th (f=8) half a unit a step from
    // 36, reaching its old 32 exactly at 100. Endpoints are the
    // intended ones -- age 0 two octaves at 256/128, age 100
    // four at 256/128/64/32 -- with no step anywhere between larger than one weight unit
    // plus the roughness slope. The integer switches at 35 and 71
    // were the visible pops even where nothing overflowed. Cost:
    // a faded octave is still evaluated, so age 38+ pays the
    // four-octave slice age 100 always paid, and age 1..37 three
    // octaves; the worst slice is unchanged (see age-visual).
    // q.age arrives clamped 0..100 by the page.
    int amp[4];
    amp[0] = 256; amp[1] = 128;
    amp[2] = q.age < 64 ? q.age : 64;
    amp[3] = q.age <= 36 ? 0 : (q.age - 36) >> 1;
    int octaves = amp[3] ? 4 : amp[2] ? 3 : 2;
    // noise coordinate a pixel, Q12: finer with metal, broader with body
    int step = 34 + (q.metal >> 2) - (q.body >> 3);
    static const signed char STEP_OFF[5] = {0,-5,-9,-8,-2};  // earlier = broader
    step += STEP_OFF[q.engine < 5 && q.engine > 0 ? q.engine : 0];
    if (step < 18) step = 18;
    int rough = 200 + q.age;                                     // noise weight /256
    int contrast = 158 + q.trans + (q.impulse >> 2) + q.space;  // B drive: harder edge, denser core
    int seedx = q.kit * 17311, seedy = q.kit * 2917;
    int inv_rx = sdiv(1048576, rx), inv_ry = sdiv(1048576, ry);            // once a build, not a pixel
    int gy1 = (y1 - 1) / BLOB_CELL + 2; if (gy1 > BLOB_GH) gy1 = BLOB_GH;  // incl. row blended toward
    for (int gy = y0 / BLOB_CELL; gy < gy1; ++gy) {
        int py = BLOB_Y + gy * BLOB_CELL;
        int dy = ((py - BLOB_CY) * inv_ry) >> 12;                // Q8-ish ellipse coords
        for (int gx = 0; gx < BLOB_GW; ++gx) {
            int px = BLOB_X + gx * BLOB_CELL;
            int dx = ((px - BLOB_CX) * inv_rx) >> 12;
            int d2 = (dx * dx + dy * dy) >> 8;                   // 256 at the rim
            int fall = 256 - d2;  // B: q.space is DRIVE now; no widening
            if (fall < -35) { grid[gy][gx] = 0; continue; }
            int nx = seedx + (px - BLOB_CX) * step;
            int ny = seedy + (py - BLOB_CY) * step;
            int n = 0, f = 1;
            for (int o = 0; o < octaves; ++o, f <<= 1)
                n += (blob_simplex(nx * f, ny * f, time_q12 * f + o * 13107) * amp[o]) >> 8;
            // n ~ +-5000; density: falloff carries the shape, noise the shading
            int dens = (fall * contrast >> 8) + ((n * rough) >> 13) - 18 + ((q.space * 51) >> 8);  // B: core fills in
            grid[gy][gx] = (short)(dens < 0 ? 0 : dens > 256 ? 256 : dens);
        }
    }
    static const unsigned char BAYER[4][4] = {
        {0,128,32,160},{192,64,224,96},{48,176,16,144},{240,112,208,80} };
    // Ace (odd kits): clustered-dot halftone, same 0..240 thresholds and
    // the same pixel loop -- the dot grows from a centre instead of
    // dispersing, a printed organ-panel screen against the 78's Bayer.
    // Cell early-outs stay exact: min threshold 8, max 248, as Bayer.
    static const unsigned char CLUSTER[4][4] = {
        {192,80,96,208},{64,0,16,112},{176,48,32,128},{240,160,144,224} };
    // v10 screens, all 0..240 so early-outs stay exact: Minipops
    // diagonal, coil/brush horizontal rows, RC-ladder coarse checker
    static const unsigned char DIAG[4][4] = {
        {0,80,160,240},{96,176,192,16},{128,208,32,112},{224,48,64,144} };
    static const unsigned char ROWS[4][4] = {
        {0,32,16,48},{128,160,144,176},{64,96,80,112},{192,224,208,240} };
    static const unsigned char CHECK[4][4] = {
        {0,16,128,144},{32,48,160,176},{192,208,64,80},{224,240,96,112} };
    const unsigned char (*mat)[4] = q.engine == 1 ? CLUSTER : q.engine == 2 ? DIAG
                                  : q.engine == 3 ? ROWS : q.engine == 4 ? CHECK : BAYER;
    // Incremental cell walk: vertical blend once a grid column a row
    // (each column shared by two cells), then 8 unrolled pixels with
    // constant fractions and register Bayer thresholds. No per-pixel
    // grid loads, divides, or index math. Cells wholly under the
    // lowest threshold / over the highest are filled directly --
    // most of the mask outside the blob. Density differs from the
    // horizontal-first form by at most 1 of 256 (rounding order).
    for (int y = y0; y < y1; ++y) {
        int gy = y >> 3, fy = y & 7;
        const short* r0 = grid[gy];
        const short* r1 = grid[gy + 1 < BLOB_GH ? gy + 1 : gy];
        unsigned char* out = mask + y * BLOB_W;
        int t0 = mat[y & 3][0] + 8, t1 = mat[y & 3][1] + 8;
        int t2 = mat[y & 3][2] + 8, t3 = mat[y & 3][3] + 8;
        int left = r0[0] + (((r1[0] - r0[0]) * fy) >> 3);
        for (int gx = 0; gx < BLOB_W / 8; ++gx, out += 8) {
            int right = r0[gx + 1] + (((r1[gx + 1] - r0[gx + 1]) * fy) >> 3);
            int d = right - left;
            if (left <= 8 && right <= 8) {
                out[0]=out[1]=out[2]=out[3]=out[4]=out[5]=out[6]=out[7]=0;
            } else if (left > 248 && right > 248) {
                out[0]=out[1]=out[2]=out[3]=out[4]=out[5]=out[6]=out[7]=255;
            } else {
                out[0] = left > t0 ? 255 : 0;
                out[1] = left + (d >> 3) > t1 ? 255 : 0;
                out[2] = left + (d >> 2) > t2 ? 255 : 0;
                out[3] = left + ((d * 3) >> 3) > t3 ? 255 : 0;
                out[4] = left + (d >> 1) > t0 ? 255 : 0;
                out[5] = left + ((d * 5) >> 3) > t1 ? 255 : 0;
                out[6] = left + ((d * 3) >> 2) > t2 ? 255 : 0;
                out[7] = left + ((d * 7) >> 3) > t3 ? 255 : 0;
            }
            left = right;
        }
    }
}
