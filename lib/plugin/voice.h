#pragma once
#include "dsp.h"

static const int MAXG = 512, TAIL = 512, TMP = 1040, NST = 11;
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
static void render(Grain& g, const float* d, float f0, f2* o, int n) {
    const f2 gr = g.gr, gl = g.gl;
    const float rate = g.rate, c4 = g.c4, s4 = g.s4, wi = g.wi;
    const float* tb = TAB ? gWin[g.win] : 0;
    f2* q = o + g.dl;
    f4 C = g.C, S = g.S, vj = {0, 1, 2, 3};
    float wp = g.wp;
    if (CH == 2 && SIDE == 2) ++d;
    EACH4 {
        f4 w, fr;
        i4 ip;
        if (TAB) {
            for (int k = 0; k < 4; ++k) {
                const int i = (int)wp;
                w[k] = tb[i] + (wp - i) * (tb[i + 1] - tb[i]);
                wp += wi;
            }
        } else {
            w = .5f - .5f * C;
            const f4 t = C * c4 - S * s4;
            S = S * c4 + C * s4;
            C = t;
        }
        if (FRAC) {
            const f4 p = f0 + rate * vj;
            ip = __builtin_convertvector(p, i4);
            fr = p - __builtin_convertvector(ip, f4);
            vj += 4.f;
        }
        const float* x[4];
        for (int k = 0; k < 4; ++k) x[k] = d + CH * (FRAC ? ip[k] : j + k);
        if (CH == 2 && !SIDE) {
            for (int k = 0; k < 4; ++k) {
                f2 v = ld2(x[k]);
                if (FRAC) v += fr[k] * (ld2(x[k] + 2) - v);
                v *= w[k];
                o[j + k] += v[1] * gr;
                q[j + k] += v[0] * gl;
            }
        } else {
            f4 v = {x[0][0], x[1][0], x[2][0], x[3][0]};
            if (FRAC) v += fr * ((f4){x[0][CH], x[1][CH], x[2][CH], x[3][CH]} - v);
            v *= w;
            for (int k = 0; k < 4; ++k) {
                if (SIDE != 1) o[j + k] += v[k] * gr;
                if (SIDE != 2) q[j + k] += v[k] * gl;
            }
        }
    }
    g.C = C;
    g.S = S;
    g.wp = wp;
}

struct Voice {
    Rnd rng;
    Clk k;
    int ng, tail, bufn, runs, ratN, dryT, dryOn, eqOn, tapOn, binOn;
    bool flip;
    double pos, dpos, phase;
    float seekn, keyn, mk0, tick, cnt, recPk, kenv, kenv0, glide;
    uint32_t t, recw;
    Lag speed, sprd, plag, binl, pkl, lg[3];
    LagUD mL, mR;
    Ramp amp, vol, gran, p, q, bmix, runr, dgain, cb[4], dd[2];
    Noise1 dn;
    Sweep eq[3];
    Tilt tl;
    Filt fl;
    Dc hdc;
    f2 bz;
    Line<256> bl[2];
    f2 acc[NB + TAIL], tmp[TMP];
    Grain g[MAXG];

    static double wrap(double x, double f) { x -= f * (int)(x / f); if (x < 0) x += f; return x < f ? x : 0; }

    void play(Grain& gr, const SndBuf* b, f2* o, int n) {
        const int ch = b->channels, F = b->frames;
        while (n > 0) {
            int m = n;
            double r = gr.rate;
            if (fabs(r) * m > TMP - 8) m = 4;
            double e = gr.pos + r * (m - 1), lo = r < 0 ? e : gr.pos, hi = r < 0 ? gr.pos : e;
            const int base = (int)lo - (lo < (int)lo);
            const float* d = b->data + (int64)base * ch;
            if (base < 0 || (int)hi + 2 > F) {
                int c = (int)(hi - base) + 3, i = base % F;
                if (i < 0) i += F;
                for (int j = 0; j < c; ++j) {
                    memcpy((float*)tmp + j * ch, b->data + (int64)i * ch, ch * 4);
                    if (++i >= F) i = 0;
                }
                d = (const float*)tmp;
            }
            const float f0 = (float)(gr.pos - base);
            const bool frac = !(gr.rate == 1.f && f0 == 0.f);
            typedef void (*Fn)(Grain&, const float*, float, f2*, int);
#define R3(c, f, t) {render<c, f, t, 0>, render<c, f, t, 1>, render<c, f, t, 2>}
            static const Fn fn[2][2][2][3] = {{{R3(1, false, false), R3(1, false, true)}, {R3(1, true, false), R3(1, true, true)}}, {{R3(2, false, false), R3(2, false, true)}, {R3(2, true, false), R3(2, true, true)}}};
#undef R3
            fn[ch - 1][frac][gr.win >= 0][gr.side](gr, d, f0, o, m);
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
        play(x, b, acc + off, sc_min(n - off, len));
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
    f2* A = acc;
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
            f2 f[NB] = {};
            for (int i = 0; i < ng; ++i) { g[i].dl = 0; play(g[i], o, f, sc_min(n, g[i].left)); }
            EACH A[j] += f[j] * (1.f - (float)j / n);
        }
        ng = 0;
        bufn = nb;
    }
    runr.to(on && (b || direct) ? 1.f : 0.f, .01f, k);
    if (!on && runr.b < 1e-5f) {
        if (runs) { runs = ng = 0; memset(acc, 0, sizeof acc); tail = 0; mL.y = mR.y = 0; fl.quiet(); tl.scale(0); }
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
                if (d) tail = 1;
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

        const float ga = gran.a, dg = gran.d(n);
        EACH x[j] = A[j] * (ga + dg * j);
        if (ng || no || tail) {
            float mx = 0;
            memmove(A, A + n, TAIL * 8);
            memset(A + TAIL, 0, n * 8);
            if (!ng) { for (int j = 0; j < TAIL; j += 8) mx += fabsf(A[j][0]) + fabsf(A[j][1]); if (mx == 0) tail = 0; }
        } else memset(A, 0, n * 8);

        if (gr < 1.f || dgain.b > 1e-4f) {
            if (!dryOn) { dryOn = 1; dpos = cur * F; dryT = 0; }
            dgain.to(1.f - gr, .02f, k);
            const float near = k.sr * .03f / (float)F, dd = dgain.d(n), nm = V[V_norm];
            const double r = sp * rs;
            float pg = 1;
            if (rec) { float d = fabsf((float)cur - S0[9]); pg = clip(lesser(d, 1.f - d) / near, 0, 1); }
            const float a = clip(apan * .5f + .5f, 0, 1) * (PI1 * .5f), gA = cosf(a), gB = sinf(a), ms = 1000.f * k.isr;
            const int iF = b->frames;
            const float* s = b->data;
            f2 y[NB] __attribute__((aligned(16)));
            EACH {
                float f = pg;
                if (dryT) {
                    const float t0 = dryT * ms;
                    if (++dryT == (int)(k.sr * .017f)) dpos = wrap(cur * F, F);
                    if (t0 < 15.f) f *= .5f + .5f * cosf(PI1 * t0 / 15.f);
                    else if (t0 < 20.f) f = 0;
                    else if (t0 < 40.f) f *= .5f - .5f * cosf(PI1 * (t0 - 20.f) / 20.f);
                    else dryT = 0;
                }
                const int i1 = (int)dpos, i0 = i1 ? i1 - 1 : iF - 1, i2 = i1 + 1 < iF ? i1 + 1 : 0, i3 = i2 + 1 < iF ? i2 + 1 : 0;
                const float fr = (float)(dpos - i1);
                f2 v;
                if (b->channels == 2) v = cubic(fr, ld2(s + 2 * i0), ld2(s + 2 * i1), ld2(s + 2 * i2), ld2(s + 2 * i3));
                else v = dup(cubic(fr, s[i0], s[i1], s[i2], s[i3]));
                y[j] = v * (f * nm);
                dpos += r;
                if (dpos >= F) dpos -= F; else if (dpos < 0) dpos += F;
            }
            tanhblk(y, n);
            tanhblk(x, n);
            const f2 pg2 = {gA, gB};
            const float w2 = (1.f + spl * .5f) * .5f;
            p.set(.5f + w2); q.set(.5f - w2);
            EACH x[j] = x[j] * p.b + swap(x[j]) * q.b + y[j] * pg2 * (dgain.a + dd * j);
        } else {
            dryOn = 0;
            tanhblk(x, n);
            const float w2 = (1.f + spl * .5f) * .5f, a = .5f + w2, c = .5f - w2;
            EACH x[j] = x[j] * a + swap(x[j]) * c;
        }
    } else memset(x, 0, sizeof x);

    {
        const float a = amp.a * runr.a, d = (amp.b * runr.b - a) / n;
        EACH x[j] *= a + d * j;
    }
    if (direct) tanhblk(x, n);

    {
        const float l = lg[0].to(V[V_eq_low_gain], .05f, k), m = lg[1].to(V[V_eq_mid_gain], .05f, k), h = lg[2].to(V[V_eq_high_gain], .05f, k);
        if (fabsf(l) + fabsf(m) + fabsf(h) > 1e-3f) {
            eq[0].ls(110, 1.4f, l, k); eq[1].pk(1000, 1.4f / (fabsf(m) * .041667f + 1.f), m, k); eq[2].hs(6000, 1.4f, h, k);
            for (Sweep& s : eq) { if (!eqOn) s.flat(); s.run(x, n); }
            eqOn = 1;
        } else if (eqOn) { eqOn = 0; memset(eq, 0, sizeof eq); }
    }

    const int tap = (int)G[G_tap];
    const bool pt = G[G_tilt_pos] <= 0, pf = G[G_filter_pos] <= 0;
    if (tapOn && !tap) { if (!pt) tl.off(); if (!pf) fl.off(); }
    tapOn = tap;
    const bool ton = tl.to(pt || tap ? V[V_eq_tilt] : 0, k), fon = fl.to(V, pf || tap, k);
    if (ton && (pt || !tap)) tl.run(x, n);
    if (fon && (pf || !tap)) fl.run(x, n);

    if (G[G_binaural] > 0 || binOn) {
        binOn = 1;
        bmix.to(G[G_binaural], .05f, k);
        const float tk = k.sr / 3920.f, di = 1.f / (tk + 1.f), kk = 1.2566f * tk * di, cc = .3889f * tk * di, wd = spl * .5f + .33f, gg = spl * spl * .16f + .5f;
        const float pp = pkl.to(pn, .05f, k);
        const float az[2] = {clip(pp - wd, -1, 1), clip(pp + wd, -1, 1)};
        f2 nc, fc, ln[NB];
        float dly[2];
        for (int c = 0; c < 2; ++c) {
            const float th = fabsf(az[c]) * (PI1 * .5f);
            nc[c] = sinf(th * -1.2f + 1.1f * PI1) * kk + cc;
            fc[c] = sinf(th * 1.2f + 1.1f * PI1) * kk + cc;
            dly[c] = (th + sinf(th)) * .000255f * k.sr + 1.f;
        }
        float fl[2][NB];
        EACH {
            f2 i = x[j] * gg, h = hdc(i, (tk - 1.f) * di), f = h * fc + i;
            ln[j] = bz;
            bz = h * nc + i;
            fl[0][j] = f[0]; fl[1][j] = f[1];
        }
        for (int c = 0; c < 2; ++c) { bl[c].put(t, fl[c], n); dd[c].set(dly[c]); if (dd[c].a == 0) dd[c].a = dd[c].b; }
        const float dm = bmix.d(n), d0 = dd[0].d(n), d1 = dd[1].d(n);
        EACH {
            const float f0 = bl[0].lin(t + j, dd[0].a + d0 * j), f1 = bl[1].lin(t + j, dd[1].a + d1 * j);
            f2 y = az[0] > 0 ? (f2){f0, ln[j][0]} : (f2){ln[j][0], f0};
            y += az[1] > 0 ? (f2){f1, ln[j][1]} : (f2){ln[j][1], f1};
            x[j] += (y - x[j]) * (bmix.a + dm * j);
        }
        if (G[G_binaural] <= 0 && bmix.b < 1e-5f) { binOn = 0; bmix.b = 0; }
    }
    t += n;

    const float va = vol.a, dv = vol.d(n);
    f2 pk = dup(0);
    EACH {
        const f2 o = x[j] * (va + dv * j);
        pk = vmax(pk, ab(o));
        out[0][j] = o[0]; out[1][j] = o[1];
        if (tap == 1) x[j] = o;
    }
    if (tap) {
        if (ton && !pt) tl.run(x, n);
        if (fon && !pf) fl.run(x, n);
        EACH { out[2][j] = x[j][0]; out[3][j] = x[j][1]; }
    } else for (int c = 2; c < 4; ++c) memset(out[c], 0, n * 4);
    if (mk0 == 0) mk0 = expf(-2.3025851f * k.dt / .12f);
    S0[0] = pos;
    S0[1] = mL.to(pk[0], .2f, mk0);
    S0[2] = mR.to(pk[1], .2f, mk0);
}
