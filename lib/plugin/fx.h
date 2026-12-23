#pragma once
#include "dsp.h"

enum { F_CRUSH, F_RESO, F_FOLD, F_RING, F_SHAPE, F_DRIVE, F_FUZZ, F_GLITCH, F_TAPE, F_REEL, F_WOB, F_LOSSG, F_CHEW, F_LOSS, F_SUB, F_SUPER, F_SHIM, F_PRISM, F_ROT, F_STCH, F_VIBE, F_DIM, F_HAAS, F_OTT, F_SPIRAL, F_HALO, F_DELAY, F_PLATE, F_BIB, F_CITY, F_WIDTH, F_MONO, F_LIM, NFX };

struct Gate { Ramp r; float age; int on, dirty; };

struct Shift {
    float d[4], ds[4], r[4], rs[4], slope;
    int cnt, stage, frame, init;
    void setup(float win, float sr) {
        frame = (int)(win * sr + 2) & ~15;
        slope = 2.f / frame;
        stage = 3;
        cnt = frame >> 2;
        for (int i = 0; i < 4; ++i) { d[i] = 2; ds[i] = 1; }
        r[0] = .5f; r[1] = 1; r[2] = .5f; r[3] = 0;
        rs[0] = rs[1] = -slope;
        rs[2] = rs[3] = slope;
        init = 1;
    }
    template <int SZ> void run(const Line<SZ>& l, uint32_t t, float* out, float ratio, float pd, float td, float gain, Rnd& rng, int n) {
        memset(out, 0, n * 4);
        gain *= .5f;
        for (int o = 0; o < n;) {
            if (cnt <= 0) {
                cnt = frame >> 2;
                stage = (stage + 1) & 3;
                const float p = clip(ratio + pd * rng.b(), 0, 4) - 1.f;
                ds[stage] = -p;
                d[stage] = (p < 0 ? 2.f : frame * p + 2.f) + td * rng.u();
                r[stage] = 0;
                rs[stage] = slope;
                rs[(stage + 2) & 3] = -slope;
            }
            const int m = sc_min(n - o, cnt);
            for (int h = 0; h < 4; ++h) {
                const float R = 1.f - ds[h], x = d[h] + ds[h], da = rs[h] * gain;
                const int i = (int)x + 1;
                const uint32_t w = (t + o + 1 - i) & (SZ - 1);
                const float f0 = i - x;
                f4 a = r[h] * gain + da * (f4){0, 1, 2, 3}, vj = {0, 1, 2, 3};
                float* q = out + o;
                if (w + (uint32_t)(R * m) + 3 < (uint32_t)SZ) {
                    const float* s = l.b + w;
                    for (int j = 0; j < m; j += 4) {
                        const f4 p = f0 + R * vj;
                        const i4 k = __builtin_convertvector(p, i4);
                        const float *y0 = s + k[0], *y1 = s + k[1], *y2 = s + k[2], *y3 = s + k[3];
                        const f4 u = {y0[0], y1[0], y2[0], y3[0]}, v = {y0[1], y1[1], y2[1], y3[1]};
                        st(q + j, ld(q + j) + (u + (p - __builtin_convertvector(k, f4)) * (v - u)) * a);
                        a += 4.f * da;
                        vj += 4.f;
                    }
                } else for (int j = 0; j < m; ++j) {
                    const float p = f0 + R * j;
                    const int k = (int)p;
                    const float u = l.b[(w + k) & (SZ - 1)], v = l.b[(w + k + 1) & (SZ - 1)];
                    q[j] += (u + (p - k) * (v - u)) * (r[h] * gain + da * j);
                }
                d[h] += ds[h] * m;
                r[h] += rs[h] * m;
            }
            cnt -= m;
            o += m;
        }
    }
};

struct Fx {
    Rnd rng;
    Clk k;
    uint32_t t;
    int n;
    const float* G;
    Gate gate[NFX];
    Ramp level;
    float duck, tick, rep;

    const float* V[2];
    f2 dry[2][NB];
    Tone tone[2];
    float ga, gb, en[2], share;
    Ramp wt, own[2], part[2];
    f2 lows[6], pw[2][3];
    int way;

    struct Crush { Lag rate; Noise1 nr, nm; float cnt, mp; f2 last; Svf lp; } cr;
    struct Reso { float f[5], dc; double b1[5], b2[5], y1[5], y2[5]; Svf lp; Dc d; Lag cut; } re;
    struct Fold { Dc d; } fo;
    struct Ring { float p[2]; Osc sw[2]; } ri;
    struct Drive { Dc d; Svf bp, lm, lr; Noise1 nm; float mp; } dr;
    struct Fuzz { Pole h, a, s, b, t; f2 env; int sch[2], div[2]; float ff[2]; } fz;
    struct Glitch { bool on, rev; int cool, left, el; float len, dur, ps, ph; Lag la, lm; Ramp g; } gl;
    struct Dub { f2 x1, y, p, i; };
    struct TapeS { Dub d; f2 sl, p1, h1, q1, e1, z1, in, w1; Svf b1, b2; };
    struct Tape { Dub d; TapeS s; f2 last[NB]; Noise1 n[2]; Osc o[2]; Ramp dl[2]; } ta;
    struct Reel { Pole p; } rl;
    struct Wob { Osc o1, o2; Noise2 n; Ramp d; float x; } wo;
    struct Loss { Osc a, b; Ramp m; float n; Pole h, l; } lo;
    struct Chew { struct Ch { bool on; int cnt, next; float mix, pw, lf, z; } c[2]; Lag dep; bool init; } ch;
    struct Degr { f2 lv, z; i2 up; float ph[4], lf[2], lg[2], ng, h[36]; bool init; Svf pk; f2 hist[NB + 80]; } dg;
    struct Oct { Osc o[2]; float p[2]; Pole lp; Ramp t; } oc[2];
    struct Shim { Svf hp, lp; Shift s[2]; Noise1 nm; Osc o[2]; Ramp d[2]; float mp; f2 fb[NB]; } sh;
    struct Prism { Svf hp, lp, lg; Shift s[2]; float am; f4 q[NB], z; LagUD en, tr; Lag sl; Osc o[4]; Ramp d[4], g; } pr;
    struct Rot { float p; Ramp c, s; } ro;
    struct Stch { Svf hp, lp; Osc o; Lag l; Ramp d; } sc;
    struct Vibe { float p, r; Ramp d[2]; } vi;
    struct Dim { Svf hp, lp; Osc o[2]; Ramp d[3]; } di;
    struct Ott { Svf f[7]; float pw[4]; LagUD g[3]; Lag amt; Ramp a[3]; } ot;
    struct Spiral { float e1, e2, pk, dec, rat[2], base[2]; int gt[2], hold; bool ff, last, init; Pole a, b; } sp;
    struct Halo { Pole s1, s2, s3, a, b; Dc da, db; f2 fa[NB], fb[NB]; Osc o; Lag t; Ramp d[4]; } ha;
    struct Delay { Svf hp, lp; f2 fb[NB]; Osc o[4]; Noise1 n1; Noise2 n2, n3, n4; float latch, am; LagUD dk; Lag t[2]; Ramp d[2], b[2], g; } de;
    struct Plate { float fb[NB]; f2 z; Svf hp; Osc o[2]; Noise3 n[2]; Lag md, fz, ser; Ramp d[2], g; } pl;
    struct Rec { f2 z; float dx, dy, am; };
    struct Bib { Rec r; float saw[2], rnd[2]; bool init, dn[2], low; Svf lp, hp; Osc o[2]; Lag md, fz, ser; Ramp d[4], sd[2], sw[2], g; } bi;
    struct City { float am[2], sl, ns, o1[2][2]; Svf lp; Lag pos, fz, ser; Ramp g, tp[9], gn; bool init; } ci;
    struct Mono { Svf s, h, l; } mo;
    struct Lim { f2 slope, level, mx, pm; int pos, i, flips; f2 b[3][512]; } li;
    Ramp wid;
    Lag widl;

    f2 dly[NB];
    Line2<32768> glR, woL;
    f2 glS[24064];
    Line2<256> taL;
    Line2<4096> loL;
    Line<8192> ocL;
    Line<131072> shL[2];
    Line2<65536> shD;
    Line<16384> prL;
    Line<4096> prA[2], prD[4];
    Line<1024> stL, diL;
    Line2<512> viL;
    Line<1024> reL;
    Line<1024> haL;
    Line2<131072> spL;
    Line2<131072> hA, hB;
    Line2<262144> deL;
    Line2<16384> pre[3];
    Line<512> pi1[4];
    Line<1024> pi2[4];
    Line2<8192> pc;
    Line<8192> pa[4], pb[4];
    Line<1024> bt[5];
    Line<8192> bL[6];
    Line<16384> bW[2];
    Line<8192> cE[14];
    Line<8192> cq[6];
    float cp[262144];
    struct Tight { uint32_t o, m, d; } cl[12][6];

    void reset(double sr, int nn) {
        k.sr = sr; k.isr = 1. / sr; k.dt = nn / sr; k.cr = sr / nn; n = nn;
        rng.s = 0x2545F491u ^ (uint32_t)(size_t)this;
        share = wt.a = wt.b = .5f;
    }

    float mixmod(Noise1& m, float on) { return on > 0 ? m.to(.25f, rng, k) * .5f + .5f : 1.f; }

    bool open(int id, float target, float hold = 0, float lag = .04f) {
        Gate& g = gate[id];
        if (!g.on) {
            if (target <= 0) { if (g.dirty) wipe(id, 4); return false; }
            if (g.dirty) wipe(id, 1 << 20);
            g.on = 1;
            g.age = 0;
            g.r.b = 0;
        }
        g.r.to(g.age < hold ? 0 : target, lag, k);
        g.age += k.dt;
        if (target <= 0 && g.r.b < 1e-6f) {
            g.on = 0;
            g.r.b = 0;
            small(id);
            g.dirty = 1;
            return false;
        }
        return true;
    }

    template <class T> static void zero(T& x) { memset((void*)&x, 0, sizeof x); }
    int wipePos[NFX];
    void clear(int id, void* p, size_t len, int blocks) {
        char* c = (char*)p;
        size_t o = (size_t)wipePos[id] * 16384, m = (size_t)blocks * 16384;
        if (o + m >= len) { memset(c + o, 0, len - o); wipePos[id] = 0; gate[id].dirty = 0; }
        else { memset(c + o, 0, m); wipePos[id] += blocks; }
    }
#define SPAN(a, b) clear(id, &a, (char*)(&b + 1) - (char*)&a, blocks); break
    void wipe(int id, int blocks) {
        switch (id) {
        case F_GLITCH: SPAN(glR, glR);
        case F_WOB: SPAN(woL, woL);
        case F_TAPE: SPAN(taL, taL);
        case F_LOSSG: SPAN(loL, loL);
        case F_SHIM: SPAN(shL, shD);
        case F_PRISM: SPAN(prL, prD);
        case F_STCH: SPAN(stL, stL);
        case F_DIM: SPAN(diL, diL);
        case F_VIBE: SPAN(viL, viL);
        case F_RESO: SPAN(reL, reL);
        case F_HAAS: SPAN(haL, haL);
        case F_SPIRAL: SPAN(spL, spL);
        case F_HALO: SPAN(hA, hB);
        case F_DELAY: SPAN(deL, deL);
        case F_PLATE: if (blocks > 1000) zero(pre[0]); SPAN(pi1, pb);
        case F_BIB: if (blocks > 1000) zero(pre[1]); SPAN(bt, bW);
        case F_CITY: if (blocks > 1000) zero(pre[2]); SPAN(cE, cp);
        default: gate[id].dirty = 0;
        }
    }
#undef SPAN
    void small(int id) {
        switch (id) {
        case F_CRUSH: zero(cr); break;
        case F_RESO: zero(re); break;
        case F_FOLD: zero(fo); break;
        case F_DRIVE: zero(dr); break;
        case F_FUZZ: zero(fz); break;
        case F_GLITCH: zero(gl); break;
        case F_TAPE: zero(ta); break;
        case F_REEL: zero(rl); break;
        case F_WOB: zero(wo); break;
        case F_LOSSG: zero(lo); break;
        case F_CHEW: zero(ch); break;
        case F_LOSS: zero(dg); break;
        case F_SUB: zero(oc[0]); break;
        case F_SUPER: zero(oc[1]); break;
        case F_SHIM: zero(sh); break;
        case F_PRISM: zero(pr); break;
        case F_STCH: zero(sc); break;
        case F_VIBE: zero(vi); break;
        case F_DIM: zero(di); break;
        case F_OTT: zero(ot); break;
        case F_SPIRAL: zero(sp); break;
        case F_HALO: zero(ha); break;
        case F_DELAY: zero(de); break;
        case F_PLATE: zero(pl); break;
        case F_BIB: zero(bi); break;
        case F_CITY: zero(ci); break;
        case F_MONO: zero(mo); break;
        case F_LIM: zero(li); break;
        }
    }

    void keep(float a, float b) { ga *= a; gb *= b; }
    void mix(int id, f2* x, const f2* w) {
        const Ramp& r = gate[id].r;
        const float a = r.a, d = r.d(n);
        keep(1.f - r.a, 1.f - r.b);
        EACH x[j] += (w[j] - x[j]) * (a + d * j);
    }
    void eqp(f2* x, const f2* w, float a, float b) {
        const float h = PI1 * .5f, c0 = cosf(a * h), c1 = cosf(b * h), s0 = sinf(a * h), dc = (c1 - c0) / n, ds = (sinf(b * h) - s0) / n;
        keep(c0, c1);
        EACH x[j] = x[j] * (c0 + dc * j) + w[j] * (s0 + ds * j);
    }
    void eqp(int id, f2* x, const f2* w) { eqp(x, w, gate[id].r.a, gate[id].r.b); }

    void crush(f2* x);
    void reso(f2* x);
    void fold(f2* x);
    void ring(f2* x);
    void shape(f2* x);
    void drive(f2* x);
    void fuzz(f2* x);
    void glitch(f2* x);
    void tape(f2* x);
    void reel(f2* x);
    void wobble(f2* x);
    void genloss(f2* x);
    void chew(f2* x);
    void loss(f2* x);
    void octaver(f2* x);
    void shimmer(f2* x);
    void prism(f2* x);
    void rotate(f2* x);
    void chorus(f2* x);
    void vibe(f2* x);
    void dimension(f2* x);
    void haas(f2* x);
    void ott(f2* x);
    void filter(f2* x);
    void spiral(f2* x);
    void halo(f2* x);
    void delay(f2* x);
    void plate(f2* x, float mix);
    void bib(f2* x, float mix);
    void city(f2* x, float mix);
    void width(f2* x);
    void monobass(f2* x);
    void limit(f2* x);
    void next(f2* x);
};
