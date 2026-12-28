#pragma once
#include "dsp.h"

static const int MAXG = 512, TAIL = 512, TMP = 1040, ROW = 2048, NST = 11;
static float gWin[3][1026];

static float curve(float x, float a, float b, float c) {
    return fabsf(c) < 1e-3f ? a + (b - a) * x : a + (b - a) * (1.f - expf(x * c)) / (1.f - expf(c));
}

static void initWin() {
    for (int i = 0; i < 1026; ++i) {
        float x = i < 1023 ? i / 1023.f : 1.f, y = x * 1.4f;
        gWin[0][i] = x < .15f ? curve(x / .15f, 0, 1, 4) : x < .85f ? 1.f : curve((x - .85f) / .15f, 1, 0, -4);
        gWin[1][i] = x < .01f ? curve(x / .01f, 0, 1, -4) : curve((x - .01f) / .99f, 1, 0, -4);
        gWin[2][i] = y < .25f ? curve(y / .25f, 0, 1, -4) : y < .4f ? curve((y - .25f) / .15f, 1, .65f, -4) : curve(y - .4f, .65f, 0, -4);
    }
}

struct Grain {
    f4 C, S;
    double pos;
    f2 gr, gl;
    float c4, s4, rate, bend, wp, wi;
    int left, dl, win, side;
};

template <int CH, bool FRAC, bool TAB, int SIDE>
static void render(Grain& g, const float* d, float f0, float* o, int n) {
    const f2 gr = g.gr, gl = g.gl;
    const float rate = g.rate, c4 = g.c4, s4 = g.s4, wi = g.wi;
    const float* tb = TAB ? gWin[g.win] : 0;
    float *q = o + g.dl, *o1 = o + ROW, *q1 = q + ROW;
    f4 C = g.C, S = g.S, p = f0 + rate * (f4){0, 1, 2, 3}, wp = g.wp + wi * (f4){0, 1, 2, 3};
    const auto four = [&](int j, f4& u, f4& v) __attribute__((always_inline)) {
        f4 w, fr, a, b;
        i4 i;
        if (TAB) {
            i = __builtin_convertvector(wp, i4);
            fr = wp - __builtin_convertvector(i, f4);
            a = two(ld2(tb + i[0]), ld2(tb + i[1])); b = two(ld2(tb + i[2]), ld2(tb + i[3]));
            u = even(a, b);
            w = u + fr * (odd(a, b) - u);
            wp += 4 * wi;
        } else {
            w = .5f - .5f * C;
            const f4 t = C * c4 - S * s4;
            S = S * c4 + C * s4;
            C = t;
        }
        if (FRAC) {
            i = __builtin_convertvector(p, i4);
            fr = p - __builtin_convertvector(i, f4);
            p += 4 * rate;
            if (CH == 2) {
                const f4 x0 = ld(d + 2 * i[0]), x1 = ld(d + 2 * i[1]), x2 = ld(d + 2 * i[2]), x3 = ld(d + 2 * i[3]);
                const f4 y0 = zlo(x0, x2), y1 = zlo(x1, x3), y2 = zhi(x0, x2), y3 = zhi(x1, x3);
                if (SIDE != 2) { u = zlo(y0, y1); u += fr * (zlo(y2, y3) - u); }
                if (SIDE != 1) { v = zhi(y0, y1); v += fr * (zhi(y2, y3) - v); }
            } else {
                a = two(ld2(d + i[0]), ld2(d + i[1])); b = two(ld2(d + i[2]), ld2(d + i[3]));
                u = even(a, b);
                v = u += fr * (odd(a, b) - u);
            }
        } else if (CH == 2) { a = ld(d + 2 * j); b = ld(d + 2 * j + 4); u = even(a, b); v = odd(a, b); }
        else u = v = ld(d + j);
        u *= w;
        v *= w;
    };
    int j = 0;
    if (SIDE || g.dl >= 8) for (; j + 8 <= n; j += 8) {
        f4 u, v, x, y;
        four(j, u, v);
        four(j + 4, x, y);
        if (SIDE == 3) {
            const f4 a = ld(o + j) + u * gl[0] + v * gr[0], b = ld(o + j + 4) + x * gl[0] + y * gr[0], c = ld(o1 + j) + u * gl[1] + v * gr[1], e = ld(o1 + j + 4) + x * gl[1] + y * gr[1];
            st(o + j, a); st(o + j + 4, b); st(o1 + j, c); st(o1 + j + 4, e);
            continue;
        }
        f4 a, b, c, e, f, h, i, k;
        if (SIDE != 2) { a = ld(q + j) + u * gl[0]; b = ld(q + j + 4) + x * gl[0]; c = ld(q1 + j) + u * gl[1]; e = ld(q1 + j + 4) + x * gl[1]; }
        if (SIDE != 1) { f = ld(o + j) + v * gr[0]; h = ld(o + j + 4) + y * gr[0]; i = ld(o1 + j) + v * gr[1]; k = ld(o1 + j + 4) + y * gr[1]; }
        if (SIDE != 2) { st(q + j, a); st(q + j + 4, b); st(q1 + j, c); st(q1 + j + 4, e); }
        if (SIDE != 1) { st(o + j, f); st(o + j + 4, h); st(o1 + j, i); st(o1 + j + 4, k); }
    }
    for (; j < n; j += 4) {
        f4 u, v;
        four(j, u, v);
        if (SIDE != 2) { st(q + j, ld(q + j) + u * gl[0]); st(q1 + j, ld(q1 + j) + u * gl[1]); }
        if (SIDE != 1) { st(o + j, ld(o + j) + v * gr[0]); st(o1 + j, ld(o1 + j) + v * gr[1]); }
    }
    g.C = C;
    g.S = S;
    g.wp = wp[0];
}

struct Voice {
    Rnd rng;
    Clk k;
    int ng, at, bufn, runs, ratN, dryT, dryOn, eqOn, tapOn, binOn;
    bool flip;
    double pos, dpos, phase;
    float seekn, keyn, mk0, tick, cnt, recPk, kenv, kenv0, glide;
    uint32_t t, recw;
    Lag speed, sprd, plag, binl, pkl, lg[3];
    LagUD mL, mR;
    Ramp amp, vol, gran, bmix, runr, dgain, dry;
    Noise1 dn;
    Sweep eq[3];
    Tilt tl;
    Filt fl;
    Ear ear[2];
    float acc[2][ROW];
    f2 tmp[TMP];
    Grain g[MAXG];

    static double wrap(double x, double f) { x -= f * (int)(x / f); if (x < 0) x += f; return x < f ? x : 0; }

    const float* span(const SndBuf* b, int at, int c) {
        const int ch = b->channels, F = b->frames;
        if (at >= 0 && at + c <= F) return b->data + (int64)at * ch;
        int i = at % F;
        if (i < 0) i += F;
        for (int j = 0; j < c; ++j) {
            memcpy((float*)tmp + j * ch, b->data + (int64)i * ch, ch * 4);
            if (++i >= F) i = 0;
        }
        return (const float*)tmp;
    }

    void play(Grain& gr, const SndBuf* b, float* o, int n) {
        const int ch = b->channels, F = b->frames;
        while (n > 0) {
            int m = n;
            double r = gr.rate;
            if (fabs(r) * m > TMP - 8) m = 4;
            double e = gr.pos + r * (m - 1), lo = r < 0 ? e : gr.pos, hi = r < 0 ? gr.pos : e;
            const int base = (int)lo - (lo < (int)lo);
            const float *d = span(b, base, (int)hi - base + 2), f0 = (float)(gr.pos - base);
            const bool frac = !(gr.rate == 1.f && f0 == 0.f);
            typedef void (*Fn)(Grain&, const float*, float, float*, int);
#define R3(c, f, t) {render<c, f, t, 0>, render<c, f, t, 1>, render<c, f, t, 2>, render<c, f, t, 3>}
            static const Fn fn[2][2][2][4] = {{{R3(1, false, false), R3(1, false, true)}, {R3(1, true, false), R3(1, true, true)}}, {{R3(2, false, false), R3(2, false, true)}, {R3(2, true, false), R3(2, true, true)}}};
#undef R3
            fn[ch - 1][frac][gr.win >= 0][gr.side || gr.dl ? gr.side : 3](gr, d, f0, o, m);
            gr.pos = wrap(gr.pos + r * m, F);
            gr.rate *= 1.f + gr.bend * m;
            gr.left -= m;
            o += m;
            n -= m;
        }
    }

    static f2 pan(float x, float a) {
        x = clip(x * .5f + .5f, 0, 1) * (PI1 * .5f);
        return (f2){cosf(x), sinf(x)} * a;
    }

    void spawn(const SndBuf* b, int off, double p0, float rate, float dur, int win, f2 gr, f2 gl, int dl, int side, int n) {
        if (ng >= MAXG) return;
        Grain& x = g[ng];
        int len = (int)(clip(dur * k.sr, 16, 2e7f)) & ~3;
        double w = 6.283185307 / len;
        x.pos = wrap(p0, b->frames);
        if (rate == 1.f) x.pos = (int)x.pos;
        x.rate = rate;
        x.bend = 0;
        if (glide != 0) {
            x.rate = rate * exp2f(glide * -.5f);
            x.bend = .6931472f * glide / len;
        }
        x.left = len;
        x.win = win;
        x.dl = dl;
        x.side = side;
        x.gr = gr;
        x.gl = gl;
        x.wp = 0;
        x.wi = 1023.f / len;
        for (int i = 0; i < 4; ++i) { x.C[i] = cos(w * (i + 1)); x.S[i] = sin(w * (i + 1)); }
        x.c4 = cos(w * 4);
        x.s4 = sin(w * 4);
        play(x, b, acc[0] + at + off, sc_min(n - off, len));
        if (x.left > 0) ++ng;
    }

    void reset(double sr, int n) {
        memset(this, 0, sizeof(*this));
        k.sr = sr; k.isr = 1. / sr; k.dt = n / sr; k.cr = sr / n;
        bufn = -1;
    }

    void next(World* w, const float* in0, const float* in1, float* const* out, const float* V, const float* G, float* S0, float tk, int n);
};

static const int kScale[9][11] = {{7, 12}, {7, 12, 19, 24}, {12}, {12, 24}, {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}, {2, 4, 5, 7, 9, 11}, {2, 3, 5, 7, 8, 10}, {2, 4, 7, 9}, {2, 4, 6, 8, 10}};
static const int kScaleN[9] = {2, 4, 1, 2, 11, 6, 6, 4, 5};
static const float kHarm[6] = {1, .5f, .25f, .125f, 2, 4}, kSpM[6] = {1, .5f, .25f, 0, 1, 1}, kSpS[6] = {1, .6f, .3f, 0, 1, 1};
static const float kHaas[6] = {.0015f, .006f, .0005f, 0, .003f, .005f}, kCent[6] = {0, 0, 0, 0, 2, 3}, kVol[6] = {1, 2, 2, 2, 1.5f, 1.5f};

void Voice::next(World* w, const float* in0, const float* in1, float* const* out, const float* V, const float* G, float* S0, float tk, int n) {
    if (!rng.s) rng.s = 0x9E3779B9u ^ (uint32_t)(size_t)this ^ (uint32_t)w->mBufCounter * 2654435761u;
    const int nb = (int)V[V_buf];
    SndBuf* b = nb >= 0 && nb < (int)w->mNumSndBufs ? w->mSndBufs + nb : 0;
    if (b && (!b->data || b->frames < 16 || b->channels < 1 || b->channels > 2)) b = 0;
    const bool rec = V[V_live] > 0 && b && b->channels == 2, direct = V[V_live_direct] > 0, on = V[V_run] > 0 || direct, mono = V[V_mono] > 0;
    float* A = acc[0] + at;
    f2 x[NB] __attribute__((aligned(16)));

    if (tick != tk) { tick = tk; recPk = 0; }
    if (rec) {
        const float m = G[G_live_buffer_mix] * (PI1 * .5f), ga = cosf(m), gb = sinf(m);
        f2* d = (f2*)b->data;
        EACH {
            f2 i = {in0[j], in1[j]};
            if (mono) i = dup(sum(i));
            if (++recw >= (uint32_t)b->frames) recw = 0;
            f2 y = ga * d[recw] + gb * i;
            d[recw] = y;
            float a = greater(fabsf(y[0]), fabsf(y[1]));
            if (a > recPk) recPk = a;
        }
    }
    S0[9] = rec ? (float)recw / b->frames : -1.f;
    S0[10] = recPk;

    if (nb != bufn) {
        SndBuf* o = bufn >= 0 && bufn < (int)w->mNumSndBufs ? w->mSndBufs + bufn : 0;
        if (ng && o && o->data && (o->channels == 1 || o->channels == 2)) {
            float f[ROW + NB] = {};
            for (int i = 0; i < ng; ++i) { g[i].dl = 0; play(g[i], o, f, sc_min(n, g[i].left)); }
            EACH { const float h = 1.f - (float)j / n; A[j] += f[j] * h; A[ROW + j] += f[ROW + j] * h; }
        }
        ng = 0;
        bufn = nb;
    }
    runr.to(on && (b || direct) ? 1.f : 0.f, .01f, k);
    if (!on && runr.b < 1e-5f) {
        if (runs) { runs = ng = 0; memset(acc, 0, sizeof acc); mL.y = mR.y = 0; fl.quiet(); tl.scale(0); }
        runr.b = 0;
        for (int c = 0; c < 4; ++c) memset(out[c], 0, n * 4);
        S0[0] = pos; S0[1] = S0[2] = 0;
        if (V[V_seekn] != seekn) { seekn = V[V_seekn]; pos = V[V_seek]; }
        keyn = V[V_keyn];
        return;
    }
    runs = 1;

    const float sp = speed.to(V[V_speed], 1, k), spread = V[V_spread], spl = sprd.to(spread, .2f, k);
    const float bin = binl.to(G[G_binaural], .05f, k), pn = V[V_pan], apan = pn * (1.f - bin);
    const bool key = V[V_keyn] != keyn;
    keyn = V[V_keyn];
    {
        float tg = greater(V[V_key_gate], V[V_key_hold]) > 0 ? 1.f : 0.f, tm = tg > 0 ? V[V_key_a] : V[V_key_d];
        float s = k.dt / greater(tm, k.dt);
        kenv0 = kenv0 + (tg > kenv0 ? lesser(s, tg - kenv0) : -lesser(s, kenv0 - tg));
        kenv = .5f - .5f * cosf(PI1 * kenv0);
    }
    amp.set(kenv * V[V_vel_amp]);
    vol.to(V[V_volume], .1f, k);

    if (direct) {
        ng = 0;
        const float a = clip(apan * .5f + .5f, 0, 1) * (PI1 * .5f), ga = cosf(a), gb = sinf(a);
        EACH x[j] = (f2){in0[j] * ga, (mono ? in0[j] : in1[j]) * gb};
    } else if (b) {
        const double F = b->frames, rs = b->samplerate > 0 ? b->samplerate * k.isr : 1.;
        if (V[V_seekn] != seekn) { seekn = V[V_seekn]; pos = V[V_seek]; dryT = 1; }
        const double cur = pos;
        pos = wrap(pos + sp * rs * n / F, 1.);

        const float gr = V[V_granular_gain], spb = V[V_smoothbass], dens = V[V_density], h = V[V_density_mod_amt] * .5f;
        const float dm = h > 0 ? dens * exp2f(dn.to(dens, rng, k) * h + h) : dens;
        const float dur = V[V_size], sv = V[V_size_variation], rp = V[V_ratcheting_prob];
        const bool ind = V[V_pitch_mode] > 0;
        const float gp0 = plag.to(ind ? V[V_pitch_offset] : sp * V[V_pitch_offset], V[V_pitch_lag], k);
        const float gl = V[V_norm] * gr;
        gran.set(gl);

        float v[6];
        v[0] = 1.f / (1.f + V[V_subharmonics_1] + V[V_subharmonics_2] + V[V_subharmonics_3] + V[V_overtones_1] + V[V_overtones_2]);
        for (int i = 1; i < 6; ++i) v[i] = V[V_subharmonics_1 + i - 1] * v[0] * kVol[i];

        int off[4], no = 0;
        if (key) phase = 0;
        const double inc = dm * k.dt;
        if ((phase += inc) >= 1.) {
            phase -= (int)phase;
            const int o = (int)((1. - phase / inc) * n) & ~3;
            if (rng.u() < rp) ratN = (int)(.5f / dm * k.sr) + o;
            if (kenv > 1e-4f && rng.u() < V[V_probability]) off[no++] = sc_min(o, n - 4);
        }
        if (ratN > 0) {
            if (ratN <= n) { if (kenv > 1e-4f && rng.u() < V[V_probability]) off[no++] = (ratN - 1) & ~3; ratN = 0; }
            else ratN -= n;
        }
        if (key) off[no++] = 0;

        for (int i = 0; i < ng;) {
            play(g[i], b, A, sc_min(n, g[i].left));
            if (g[i].left <= 0) g[i] = g[--ng]; else ++i;
        }

        const float budget = G[G_grain_budget], cap = lesser(budget * .5f, 56), conc = dm * dur * (1.f + sv) * (1.f + rp), csub = conc * spb;
        const int sl = (int)V[V_slices];
        glide = V[V_glide];
        for (int e = 0; e < no; ++e) {
            if (gr <= 0 || amp.b * vol.b <= 1e-4f) break;
            const float cm = lesser(conc, cap), cs = lesser(csub, cap), km = lesser(cap / greater(conc, 1e-3f), 1), ks = lesser(cap / greater(csub, 1e-3f), 1);
            const float ma = sqrtf(lesser(56.f / greater(conc, 1e-3f), 1) / km), sa = sqrtf(lesser(56.f / greater(csub, 1e-3f), 1) / ks);
            const float need = (((v[1] > 0) + (v[2] > 0) + (v[3] > 0)) * cs + ((v[4] > 0) + (v[5] > 0)) * cm) * 2;
            const float hs = lesser(greater(budget - 2 * cm, budget * .5f) / greater(need, 1e-3f), 1), ha = lesser(1.f / sqrtf(hs), 3);
            const float r1 = rng.u(), r2 = rng.u(), ra = 1.f - V[V_amp_randomize] * rng.u(), gs = dur * (1.f + sv * rng.b());
            const double jt = rng.b() * .5 * V[V_jitter] * k.sr * rs / F, gp1 = wrap(cur + jt, 1.), gpos = sl > 1 ? (int)(gp1 * sl) / (double)sl : gp1;
            const float dir = (ind || fabsf(sp) <= .001f || sp > 0 ? 1.f : -1.f) * (r1 < V[V_direction_mod] ? -1.f : 1.f);
            float gp = gp0;
            const float pr = V[V_pitch_random_prob];
            if (r2 < fabsf(pr)) {
                const int s = (int)clip(V[V_pitch_random_scale_type], 0, 8);
                gp *= exp2f(kScale[s][rng.i(0, kScaleN[s] - 1)] * (pr < 0 ? -1 : 1) / 12.f);
            }
            const int env = (int)V[V_env_select], win = env == 0 ? -1 : env < 4 ? env - 1 : rng.i(0, 2);
            flip = !flip;
            const float alt = spread * spread * .7f, fl = flip ? alt : -alt;
            float dl = rng.b(), dr = rng.b();
            dl = copysignf(sqrtf(fabsf(dl)), dl) * (1.f - alt) + fl;
            dr = copysignf(sqrtf(fabsf(dr)), dr) * (1.f - alt) + fl;
            const float is = b->channels == 2 && !(mono && V[V_live] > 0) ? 1.f : 0.f, ak = 1.f - fabsf(apan);
            for (int i = 0; i < 6; ++i) {
                const bool sub = i > 0 && i < 4;
                if (i && v[i] <= 0) continue;
                if (rng.u() >= (sub ? ks : km) * (i ? hs : 1.f)) continue;
                const float half = spread * (kSpM[i] + (kSpS[i] - kSpM[i]) * is), cen = is * (spread - 1.f) * kSpS[i];
                const float a = v[i] * ra * (sub ? sa : ma) * (i ? ha : 1.f), rt = gp * (float)rs * dir * kHarm[i], ln = sub ? gs * spb : gs;
                const f2 pl = pan(clip(apan + (cen + half * dl) * ak, -1, 1), a), prr = pan(clip(apan + (half * dr - cen) * ak, -1, 1), a);
                const float hd = kHaas[i] * spread * k.sr;
                const int d = (int)clip(hd * (1.f - (fabsf(rt) > .05f ? sp * (float)rs / rt : 0.f)), 0, lesser(2 * hd, TAIL - 4));
                if (kCent[i] > 0 && spread > .01f) {
                    const float r = rt * exp2f(kCent[i] * spread / 1200.f);
                    spawn(b, off[e], gpos * F, rt, ln, win, dup(0), pl, d, 1, n);
                    spawn(b, off[e], gpos * F, r, ln, win, prr, dup(0), 0, 2, n);
                } else if (b->channels == 1 && !d) spawn(b, off[e], gpos * F, rt, ln, win, prr + pl, dup(0), 0, 2, n);
                else spawn(b, off[e], gpos * F, rt, ln, win, prr, pl, d, 0, n);
                if (!i) {
                    S0[3] = cnt += 1; S0[4] = gpos; S0[5] = gs; S0[6] = r1; S0[7] = fabsf(gp);
                    S0[8] = clip(pn + spread * .5f * (dl + dr) * (1.f - fabsf(pn)), -1, 1);
                }
            }
        }

        Fade gg(gran.a, gran.d(n));
        EACH4 { const f4 a = ld(A + j), c = ld(A + ROW + j); st(x + j, zlo(a, c) * gg()); st(x + j + 2, zhi(a, c) * gg()); }
        const bool wrapped = (at += n) + TAIL + NB > ROW;
        for (float* a : acc) {
            if (wrapped) memmove(a, a + at, TAIL * 4);
            memset(a + (wrapped ? 0 : at) + TAIL, 0, n * 4);
        }
        if (wrapped) at = 0;
        const float w2 = .5f + spl * .25f, wa = .5f + w2, wb = .5f - w2;

        if (gr < 1.f || dgain.b > 1e-4f) {
            const float ms = 1000.f * k.isr;
            const double r = sp * rs;
            float f = V[V_norm];
            if (rec) { const float d = fabsf((float)cur - S0[9]); f *= clip(lesser(d, 1.f - d) * (float)F / (k.sr * .03f), 0, 1); }
            if (dryT) {
                const float t0 = dryT * ms, t1 = (dryT += n) * ms;
                if (t0 >= 15.f && t0 < 17.f && t1 >= 17.f) dpos = wrap(cur * F, F);
                if (t1 < 40.f) f *= t1 < 15.f ? .5f + .5f * cosf(PI1 / 15.f * t1) : t1 < 20.f ? 0 : .5f - .5f * cosf(PI1 * .05f * (t1 - 20.f));
                else dryT = 0;
            }
            dry.set(f);
            if (!dryOn) { dryOn = 1; dpos = cur * F; dryT = 0; dry.a = f; }
            dgain.to(1.f - gr, .02f, k);
            f2 y[NB] __attribute__((aligned(16)));
            const int m = fabs(r) * n > TMP - 8 ? 4 : n;
            for (int o = 0; o < n; o += m) {
                const double e = dpos + r * (m - 1), lo = r < 0 ? e : dpos, hi = r < 0 ? dpos : e;
                const int base = (int)lo - (lo < (int)lo) - 1;
                const float *s = span(b, base, (int)hi - base + 3), f0 = (float)(dpos - base), rt = r;
                for (int j = 0; j < m; ++j) {
                    const float p = f0 + rt * j;
                    const int i = (int)p;
                    if (b->channels == 2) y[o + j] = cubic(p - i, ld2(s + 2 * i - 2), ld2(s + 2 * i), ld2(s + 2 * i + 2), ld2(s + 2 * i + 4));
                    else y[o + j] = dup(cubic(p - i, s[i - 1], s[i], s[i + 1], s[i + 2]));
                }
                dpos = wrap(dpos + r * m, F);
            }
            gain(y, dry.a, dry.d(n), n);
            tanhblk(y, n);
            tanhblk(x, n);
            const f2 pg = pan(apan, 1);
            Fade h(pg * dgain.a, pg * dgain.d(n));
            EACH2 { const f4 a = ld(x + j); st(x + j, a * wa + cross(a) * wb + ld(y + j) * h()); }
        } else {
            dryOn = 0;
            tanhblk(x, n);
            EACH2 { const f4 a = ld(x + j); st(x + j, a * wa + cross(a) * wb); }
        }
    } else memset(x, 0, sizeof x);

    gain(x, amp.a * runr.a, (amp.b * runr.b - amp.a * runr.a) / n, n);
    if (direct) tanhblk(x, n);

    Chain fc;
    {
        const float l = lg[0].to(V[V_eq_low_gain], .05f, k), m = lg[1].to(V[V_eq_mid_gain], .05f, k), h = lg[2].to(V[V_eq_high_gain], .05f, k);
        if (fabsf(l) + fabsf(m) + fabsf(h) > 1e-3f) {
            eq[0].ls(110, 1.4f, l, k); eq[1].pk(1000, 1.4f / (fabsf(m) * .041667f + 1.f), m, k); eq[2].hs(6000, 1.4f, h, k);
            for (Sweep& s : eq) { if (!eqOn) s.flat(); fc.add(s, x, n); }
            eqOn = 1;
        } else if (eqOn) { eqOn = 0; memset(eq, 0, sizeof eq); }
    }

    const int tap = (int)G[G_tap];
    const bool pt = G[G_tilt_pos] <= 0, pf = G[G_filter_pos] <= 0;
    if (tapOn && !tap) { if (!pt) tl.off(); if (!pf) fl.off(); }
    tapOn = tap;
    const bool ton = tl.to(pt || tap ? V[V_eq_tilt] : 0, k), fon = fl.to(V, pf || tap, k);
    if (ton && (pt || !tap)) tl.add(fc, x, n);
    if (fon && (pf || !tap)) fl.add(fc, x, n);
    fc.run(x, n);

    if (G[G_binaural] > 0 || binOn) {
        binOn = 1;
        bmix.to(G[G_binaural], .05f, k);
        const float wd = spl * .5f + .33f, gg = spl * spl * .16f + .5f, pp = pkl.to(pn, .05f, k), az[2] = {clip(pp - wd, -1, 1), clip(pp + wd, -1, 1)};
        float s[2][NB], nr[2][NB + 1], fr[2][NB], *l[2], *r[2];
        EACH4 { const f4 a = ld(x + j) * gg, b = ld(x + j + 2) * gg; st(s[0] + j, even(a, b)); st(s[1] + j, odd(a, b)); }
        for (int c = 0; c < 2; ++c) {
            ear[c].run(t, s[c], fabsf(az[c]), nr[c], fr[c], k, n);
            l[c] = az[c] > 0 ? fr[c] : nr[c];
            r[c] = az[c] > 0 ? nr[c] : fr[c];
        }
        Fade m(bmix.a, bmix.d(n));
        EACH4 {
            const f4 u = ld(l[0] + j) + ld(l[1] + j), v = ld(r[0] + j) + ld(r[1] + j), a = ld(x + j), b = ld(x + j + 2);
            st(x + j, a + (zlo(u, v) - a) * m());
            st(x + j + 2, b + (zhi(u, v) - b) * m());
        }
        if (G[G_binaural] <= 0 && bmix.b < 1e-5f) { binOn = 0; bmix.b = 0; }
    }
    t += n;

    Fade vg(vol.a, vol.d(n));
    f4 pk = {0, 0, 0, 0};
    EACH4 {
        const f4 a = ld(x + j) * vg(), b = ld(x + j + 2) * vg();
        pk = vmax(pk, vmax(ab(a), ab(b)));
        st(out[0] + j, even(a, b)); st(out[1] + j, odd(a, b));
        if (tap == 1) { st(x + j, a); st(x + j + 2, b); }
    }
    if (tap) {
        if (ton && !pt) tl.add(fc, x, n);
        if (fon && !pf) fl.add(fc, x, n);
        fc.run(x, n);
        EACH { out[2][j] = x[j][0]; out[3][j] = x[j][1]; }
    } else for (int c = 2; c < 4; ++c) memset(out[c], 0, n * 4);
    if (mk0 == 0) mk0 = expf(-2.3025851f * k.dt / .12f);
    S0[0] = pos;
    S0[1] = mL.to(greater(pk[0], pk[2]), .2f, mk0);
    S0[2] = mR.to(greater(pk[1], pk[3]), .2f, mk0);
}
