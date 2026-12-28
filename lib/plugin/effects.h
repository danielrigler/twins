#pragma once
#include "fx.h"

INL float mix01(float x) { return clip(x, 0, 1); }
INL float follow(const float* x, float y, float up, float dn, const Clk& k, int n) {
    const float u = expf(-2.3025851f * k.dt / up), d = expf(-2.3025851f * k.dt / dn);
    EACH { const float a = fabsf(x[j]); y = a + (y - a) * (a < y ? d : u); }
    return y;
}

template <int S> INL void apn(Line<S>& l, uint32_t t, const float* in, float* out, uint32_t d, float g, int n) {
    const float* r = l.get(t, d);
    float* w = l.at(t);
    pairs<4>(0, n, FN(int j) {
        const f4 v = ld(r + j), q = ld(in + j) + g * v;
        return (f8){q, v - g * q};
    }, FN(int j, const f8& v) { st(w + j, v.a); st(out + j, v.b); });
    l.seal(t, n);
}

INL void split(Svf& a, f2 v, f2& l, f2& h) {
    const f2 z1 = a.z1, z2 = a.z2, u = (a.k1 * z1 - a.p * z2) + a.p * v;
    l = (a.a2 * z1 + (1.f - a.a3) * z2) + a.a3 * v;
    h = (v - 1.4142135f * (a.a1 * z1 - a.a2 * z2 + a.a2 * v)) - l;
    a.z2 = (a.p * z1 + a.k2 * z2) + a.r * v;
    a.z1 = u;
}

void Fx::crush(f2* x) {
    if (!open(F_CRUSH, G[G_bitcrush_mix])) return;
    const float m = mixmod(cr.nm, G[G_bitcrush_mod]), rt = cr.rate.to(G[G_bitcrush_rate], .6f, k) * (cr.nr.to(.25f, rng, k) * .3f + .7f);
    const float ra = lesser(rt * k.isr, 1), bits = G[G_bitcrush_bits], step = exp2f(.999f - bits), inv = 1.f / step;
    f2 w[NB];
    cr.lp.lp(10000, k);
    Keep<Svf> lp(cr.lp);
    EACH {
        if ((cr.cnt += ra) >= 1.f) {
            cr.cnt -= 1.f;
            for (int c = 0; c < 2; ++c) {
                const float v = x[j][c], q = (v + copysignf(step * .5f, v)) * inv;
                cr.last[c] = v - (q - (int)q) * step;
            }
        }
        w[j] = lp(cr.last);
    }
    const Ramp& r = gate[F_CRUSH].r;
    eqp(x, w, mix01(r.a * cr.mp), mix01(r.b * m));
    cr.mp = m;
}

void Fx::reso(f2* x) {
    const int type = G[G_resonator_type] > 0;
    if (!open(F_RESO, type == re.type ? G[G_resonator_mix] : 0)) { re.type = type; return; }
    if (re.type) {
        f2 w[NB];
        wire.tune(G + G_resonator_f1, G[G_resonator_decay], G[G_resonator_tone], k);
        wire.run(wires, t, x, w, n, k);
        eqp(F_RESO, x, w);
        return;
    }
    const float dc = G[G_resonator_decay];
    float m[NB], o[NB];
    EACH m[j] = sum(x[j]) * .15f;
    EACH4 st(m + j, tanh4(ld(m + j)));
    for (int i = 0; i < 5; ++i) {
        const float f = G[G_resonator_f1 + i];
        if (f == re.f[i] && dc == re.dc) continue;
        const int h = i >> 2, c = i & 3;
        const double R = exp(-6.907755279 / (dc * k.sr)), p = 2 * R * R * cos(6.283185307 * f * k.isr) / (1 + R * R), q = sqrt(R * R - p * p), a = .5 - .05 * i;
        const float y2 = re.q[h][c] > 0 ? re.y[h][c] / re.q[h][c] : 0, y1 = re.x[h][c] + (1.f - re.p[h][c]) * y2;
        re.f[i] = f;
        re.p[h][c] = 1 - p; re.q[h][c] = q;
        re.y[h][c] = y2 * q; re.x[h][c] = y1 - p * y2;
        re.u[h][c] = a * (1 + 1 / (R * R)); re.v[h][c] = a * (R * R - 1) / (R * R) * p / q;
        re.k[i] = -a / (R * R);
    }
    {
        Keep<Reso> r(re);
        const float d = r.k[0] + r.k[1] + r.k[2] + r.k[3] + r.k[4];
        EACH {
            f4 s = {0, 0, 0, 0};
            for (int h = 0; h < 2; ++h) {
                const f4 x = r.x[h] - (r.x[h] * r.p[h] + r.y[h] * r.q[h] - m[j]);
                r.y[h] += r.x[h] * r.q[h] - r.y[h] * r.p[h];
                r.x[h] = x;
                s += x * r.u[h] + r.y[h] * r.v[h];
            }
            o[j] = sum(lower(s) + upper(s)) + m[j] * d;
        }
    }
    re.dc = dc;
    re.lp.rlp(clip(re.cut.to(G[G_resonator_tone], .1f, k), 20, 20000), .5f, k);
    const float g = .05f * powf(dc, -.75f);
    EACH4 st(o + j, tanh4(ld(o + j) * g));
    {
        Keep<Svf> lp(re.lp);
        Keep<Dc> d(re.d);
        EACH o[j] = d(lp(dup(o[j])), .995f)[0];
    }
    reL.put(t, o, n);
    const float *a = reL.get(t, (uint32_t)(k.sr * .006f)), *b = reL.get(t, (uint32_t)(k.sr * .011f));
    f2 w[NB];
    EACH w[j] = (f2){o[j] + a[j], o[j] + b[j]};
    eqp(F_RESO, x, w);
}

void Fx::fold(f2* x) {
    if (!open(F_FOLD, G[G_wavefold_mix])) return;
    const float pg = exp2f(6.f * G[G_wavefold_drive]) * .25f, sy = G[G_wavefold_sym] * .25f, g = powf(pg * 4.f, -.8f);
    f2 w[NB];
    float *p = (float*)x, *q = (float*)w;
    for (int j = 0; j < 2 * n; j += 4) st(q + j, sin1(ld(p + j) * pg + sy));
    Keep<Dc> d(fo.d);
    EACH w[j] = d(w[j], .995f) * g;
    eqp(F_FOLD, x, w);
}

void Fx::ring(f2* x) {
    if (!open(F_RING, G[G_ringmod_mix])) return;
    const float s = G[G_ringmod_sweep], r = G[G_ringmod_rate], s2 = s * s;
    float c[2][NB];
    for (int i = 0; i < 2; ++i) {
        const float f = r * (i ? 1.006f : 1.f) * (1.f + s * .75f * sinf(TAU * ri.sw[i].to(s2 * (i ? 9.96f : 12.f), k))) * k.isr;
        f4 p = {ri.p[i], ri.p[i] + f, ri.p[i] + 2 * f, ri.p[i] + 3 * f};
        EACH4 { st(c[i] + j, sin1(p)); p += 4 * f; }
        ri.p[i] = fold01(ri.p[i] + f * n);
    }
    f2 w[NB];
    EACH w[j] = x[j] * (f2){c[0][j], c[1][j]} * .5f;
    mix(F_RING, x, w);
}

void Fx::shape(f2* x) {
    if (!open(F_SHAPE, G[G_sine_drive_wet])) return;
    f2 w[NB];
    float *p = (float*)x, *q = (float*)w;
    for (int j = 0; j < 2 * n; j += 4) st(q + j, .5f * sin1(clip(ld(p + j) * 1.5f, 1)));
    eqp(F_SHAPE, x, w);
}

void Fx::drive(f2* x) {
    if (!open(F_DRIVE, G[G_analogdrive_mix])) return;
    const float m = mixmod(dr.nm, G[G_analogdrive_mod]);
    f2 w[NB];
    dr.amp.run(x, w, {G[G_analogdrive_drive], G[G_analogdrive_tone], G[G_analogdrive_mode]}, k, n);
    const Ramp& r = gate[F_DRIVE].r;
    eqp(x, w, mix01(r.a * dr.mp), mix01(r.b * m));
    dr.mp = m;
}

void Fx::fuzz(f2* x) {
    if (!open(F_FUZZ, G[G_fuzz_mix])) return;
    f2 w[NB];
    fz.run(x, w, {G[G_fuzz_gain], G[G_fuzz_bias], G[G_fuzz_octave], G[G_fuzz_up], G[G_fuzz_tone]}, k, n);
    eqp(F_FUZZ, x, w);
}

void Fx::glitch(f2* x) {
    const float ratio = G[G_glitch_ratio];
    if (!open(F_GLITCH, ratio > 0 ? G[G_glitch_mix] : 0)) return;
    glR.put(t, x, n);
    const float lo = G[G_glitch_min_length], hi = G[G_glitch_max_length];
    const int ms = (int)G[G_glitch_maxstutters];
    if (!gl.on) {
        const float idle = (2 + ms) * (lo + hi) * .25f * greater(1.f - ratio, .01f) / greater(ratio, 1e-4f), cool = lesser(idle * .5f, 4);
        if (gl.cool > 0) gl.cool -= n;
        else if (rng.u() < k.dt / greater(idle - cool, 1e-3f)) {
            static const int R[4] = {G_glitch_r1, G_glitch_r2, G_glitch_r3, G_glitch_r4};
            const int len = (int)clip(rng.r(lo, hi) * k.sr, 64, 24000);
            gl.on = true;
            gl.len = len;
            gl.ps = rng.u() < G[G_glitch_pitch] ? G[R[rng.i(0, 3)]] : 1.f;
            gl.rev = rng.u() < G[G_glitch_reverse];
            gl.dur = gl.left = (int)(rng.i(2, ms < 2 ? 2 : ms) * len / gl.ps);
            gl.el = 0;
            gl.ph = 0;
            for (int o = 0; o < len;) {
                const uint32_t p = (t + n - len + o) & 32767;
                const int m = sc_min(len - o, 32768 - (int)p);
                memcpy(glS + o, glR.b + p, m * 8);
                o += m;
            }
            glS[len] = glS[len + 1] = glS[len - 1];
            gl.cool = (int)(cool * k.sr);
        }
    }
    gl.g.set(gl.la.to(gl.on, .005f, k) * gate[F_GLITCH].r.b);
    if (gl.g.a + gl.g.b < 1e-5f) return;
    keep(1.f - gl.g.a, 1.f - gl.g.b);
    const float len = gl.len, ga = len * G[G_glitch_gate], fi = 1.f / clip(ga * .25f, 1, k.sr * .005f), dc = G[G_glitch_decay] / greater(gl.dur, 1), d = gl.g.d(n);
    EACH {
        const float r = gl.ph, p = gl.rev ? len - r : r;
        const int i = (int)p;
        const float e = lesser(mix01(r * fi), mix01((ga - r) * fi)) * (1.f - dc * lesser(gl.el, gl.dur)), g = gl.g.a + d * j;
        const f2 w = (glS[i] + (p - i) * (glS[i + 1] - glS[i])) * e;
        x[j] = x[j] * (1.f - g) + w * g;
        if ((gl.ph += gl.ps) >= len) gl.ph -= len;
        ++gl.el;
    }
    if (gl.on && (gl.left -= n) <= 0) gl.on = false;
}

struct DubK { float c, r, m, a, b, d, e, g, o; };
static DubK dubk(float f, float amt, float k1, float k2) {
    DubK q;
    q.c = 1.f - f;
    const float u = 255.f * q.c * k1;
    q.r = k2 / k1;
    q.m = 1.f / (q.c * k1);
    q.a = .0003518707f * u * u * u; q.b = .061636214f * u * u; q.g = .70576611f * u;
    q.d = .0024453558f * u * u; q.e = .22559948f * u;
    q.r = k2 / k1;
    const float s = amt * .0094440783f * k1 * q.c * f;
    q.a *= s; q.b *= s; q.g *= s; q.o = 1.0019689f * s;
    return q;
}

static const float kGold[10] = {46.978714f, 29.034442f, 17.944272f, 11.09017f, 6.854102f, 4.236068f, 2.618034f, 1.618034f, 1.f, 1.f};

void Fx::waves(f2* x) {
    if (!open(F_WAVES, G[G_ws_mix])) return;
    f2 w[NB];
    wv.run(wvL, t, x, w, {G[G_ws_size], G[G_ws_repeat], G[G_ws_shuffle], G[G_ws_flip], G[G_ws_pitch], G[G_ws_skip], G[G_ws_melt], G[G_ws_grit], G + G_glitch_r1}, rng, k, n);
    mix(F_WAVES, x, w);
}

void Fx::spectral(f2* x) {
    if (!open(F_SPEC, G[G_spec_mix], .11f)) return;
    f2 w[NB] __attribute__((aligned(16)));
    sx.run(sxM, t, x, w, {G[G_spec_blur], G[G_spec_thin], G[G_spec_scatter], G[G_spec_freeze] > 0}, rng, n);
    eqp(F_SPEC, x, w);
}

void Fx::remap(f2* x) {
    if (!open(F_REMAP, G[G_remap_mix], .12f)) return;
    f2 w[NB] __attribute__((aligned(16)));
    rm.run(rmM, sxM.f, sxM.win, t, x, w, {G[G_remap_stretch], 8.7813597f + (G[G_remap_center] - 69.f) / 12.f}, n);
    eqp(F_REMAP, x, w);
}

void Fx::tape(f2* x) {
    if (!open(F_TAPE, G[G_tape_mix] * play, .005f)) return;
    float p[9];
    for (int i = 0; i < 9; ++i) p[i] = ta.l[i].to(G[G_tp_in + i], .1f, k);
    const float os = k.sr / 44100.f, sh = clip(p[2], .02f, .98f), f1 = (1.f - sh) / os, f3 = sh / os;
    const DubK A = dubk(f1, p[1] * 2.f, 2.848f, 1.152f), B = dubk(f3, greater(p[1] * 2.f - 2.f, -1.f), 2.628f, 1.372f);
    auto dub = [](Dub& s, const DubK& q, f2 v) {
        s.y = (v - s.x1) + q.c * s.y;
        s.x1 = v;
        const f2 h = clip(s.p * q.r + s.y, q.m), m = ab(h);
        s.p = s.y;
        s.i = (m * (m * (m * q.a + q.b) + q.g) + q.o) / (m * (m * q.d + q.e) + 1.f) + q.c * s.i;
        return h * s.i + v;
    };
    f2 v[NB], w[NB];
    ta.in.set(p[0]);
    ta.out.set(p[8]);
    ta.hm.set(p[6] * .5f);
    if (ta.in.a == 0) { ta.hm.a = ta.hm.b; ta.in.a = p[0]; ta.out.a = p[8]; ta.nm[0] = ta.nm[1] = .5f; ta.sw[0] = ta.sw[1] = .5f; ta.dl = dup(1); }
    {
        Keep<Dub> d(ta.d);
        const float a = ta.in.a, da = ta.in.d(n);
        EACH w[j] = dub(d, A, x[j] * (a + da * j));
    }
    taL.put(t, w, n);
    const float d2 = p[3] * p[3], fd = d2 * d2 * d2 * 50.f * os, fs = p[4] * p[4] * p[4] * .0031830989f / os;
    for (int o = 0; o < n; o += 8) {
        const f4 s = sin1((f4){fold01(ta.sw[0] + ta.nm[0] * fs * 8), fold01(ta.sw[1] + ta.nm[1] * fs * 8), 0, 0});
        const f2 a = ta.dl, b = ta.dl = vmax(lower(s) * fd + fd, dup(1));
        taL.sweep<true>(t + o, {a[0], b[0]}, {a[1], b[1]}, v + o, 8);
        for (int c = 0; c < 2; ++c) if ((ta.sw[c] += ta.nm[c] * fs * 8) > 1.f) {
            ta.sw[c] -= 1.f;
            const float r = sinf(TAU * ta.sw[1 - c] + ta.nm[1 - c]), a = rng.r(.24f, .98f), b = rng.r(.24f, .98f);
            ta.nm[c] = fabsf(a - r) < fabsf(b - r) ? a : b;
        }
    }
    const float bias = p[5] * 2.f - 1.f;
    if (fabsf(bias) > .001f) {
        const float b2 = bias * bias, un = bias < 0 ? b2 * b2 * .25f / os : 0, iu = un > 1e-9f ? 1.f / un : 1e9f, ov = (bias < 0 ? 1.f : (1.f - bias) * (1.f - bias) * (1.f - bias)) / os;
        f2 m = dup(0), g0 = ta.g[8];
        for (int i = 0; i < 8; ++i) m = vmax(m, ab(v[0] - ta.g[i]));
        EACH { m = vmax(m, ab(v[j] - g0)); g0 = v[j] * .975f; }
        if (un > 0 || ov < m[0] || ov < m[1]) {
            f4 g[5], th[5], o[5];
            memcpy(g, ta.g, sizeof g);
            for (int i = 0; i < 5; ++i) { const float a = ov * kGold[2 * i], b = ov * kGold[2 * i + 1]; th[i] = (f4){a, a, b, b}; o[i] = th[i]; }
            const f4 one = {1, 1, 1, 1};
            for (int s = 0; s < n + 8; ++s) {
                const f2 x = v[sc_min(s, n - 1)];
                for (int i = 4; i >= 0; --i) {
                    const f4 in = i ? (f4){o[i - 1][2], o[i - 1][3], o[i][0], o[i][1]} : (f4){x[0], x[1], o[0][0], o[0][1]}, q = g[i] * 1.025641f, e = in - q;
                    o[i] = vmax(g[i] - th[i], vmin(g[i] + th[i], q + e * vmin(ab(e) * iu, one)));
                    const i4 a = {s - 2 * i, s - 2 * i, s - 2 * i - 1, s - 2 * i - 1};
                    g[i] = (a >= 0) & (a < n) ? o[i] * .975f : g[i];
                }
                if (s >= 8) v[s - 8] = (f2){o[4][0], o[4][1]};
            }
            memcpy(ta.g, g, sizeof g);
        } else for (int i = 0; i < 9; ++i) ta.g[i] = g0;
    } else for (int i = 0; i < 9; ++i) ta.g[i] = v[n - 1] * .975f;
    ta.s.b1.bp(p[7], 1.618034f, k);
    ta.s.b2.bp(p[7] * .9375f, 1.618034f, k);
    const float dr = p[6] * .1f / os, hm = ta.hm.a, hd = ta.hm.d(n), cu = .0618f / sqrtf(os), oa = ta.out.a, od = ta.out.d(n);
    {
        Keep<TapeS> z(ta.s);
        const f2 one = dup(1), hy = dup(.011449f);
        EACH {
            f2 s = v[j];
            const f2 a0 = ab(s), q = one - a0;
            z.hy = vmax(-hy, vmin(hy, z.hy + s * a0)) * .999f;
            s += z.hy * q * q * .012f;
            const f2 e = vmin(ab(z.dk - s) * (.12f * os), one), c = z.p1;
            z.dk = (s + c) * .5f;
            z.p1 = s;
            s = clip(s + (c - s) * e, 2.305929f);
            const f2 y = s * s;
            s = s * (y * (y * (y * (y * (y * -1.0020843e-7f + 4.4447291e-6f) - 3.9524442e-4f) + .014492754f) - .16666667f) + 1.f);
            const f2 u = s + (z.q1 - s) * e;
            z.q1 = s;
            z.hb += u * dr;
            z.hb -= z.hb * z.hb * z.hb * cu;
            const f2 r = dub(z.d, B, u + z.b2(z.b1(z.hb)) * (hm + hd * j)) * (oa + od * j);
            f2 l = z.la, nx = r;
            const i2 over = ab(r) > .9085097f;
            if (over[0] | over[1] | z.was[0] | z.was[1]) for (int c = 0; c < 2; ++c) {
                const float N = 1.f - rng.u() * .076f, M = 1.f - N, b = r[c];
                float h = l[c];
                if (z.was[c] > 0) h = b < h ? .9085097f * N + b * M : .94f;
                else if (z.was[c] < 0) h = b > h ? b * M - .9085097f * N : -.94f;
                z.was[c] = b > .9085097f ? 1 : b < -.9085097f ? -1 : 0;
                nx[c] = z.was[c] ? z.was[c] * .9085097f * N + h * M : b;
                l[c] = h;
            }
            const f2 lim = .94f / (ab(l - nx) * 1.3986013f + 1.f);
            w[j] = vmax(-lim, vmin(lim, l));
            z.la = (f2){z.was[0] ? 2.f * nx[0] : nx[0], z.was[1] ? 2.f * nx[1] : nx[1]};
        }
    }
    mix(F_TAPE, x, w);
}

void Fx::reel(f2* x) {
    if (!open(F_REEL, G[G_reel_mix] * play)) return;
    f2 w[NB];
    Keep<Pole> p(rl.p);
    EACH w[j] = p(csoft(x[j] * 4.24f + .1f) - .1495f, .58f) * .612f;
    mix(F_REEL, x, w);
}

void Fx::wobble(f2* x) {
    if (!open(F_WOB, G[G_wobble_mix] * play, .22f)) return;
    woL.put(t, x, n);
    const float r = G[G_wobble_amp] * .2f * sinf(TAU * wo.o1.to(G[G_wobble_rpm] / 60.f, k)) + G[G_flutter_amp] * .1f * sinf(TAU * wo.o2.to(G[G_flutter_freq] + wo.n.to(G[G_flutter_var], rng, k), k));
    wo.x = (wo.x + r * n) * .9999f;
    wo.d.set(clip(.2f * k.sr - wo.x, 4, 32000));
    if (wo.d.a == 0) wo.d.a = wo.d.b;
    f2 w[NB];
    woL.sweep<true>(t, wo.d, wo.d, w, n);
    eqp(F_WOB, x, w);
}

void Fx::genloss(f2* x) {
    if (!open(F_LOSSG, G[G_genloss_mix] * play, .025f)) return;
    const float s = k.sr / 44100.f;
    f2 v[NB];
    EACH v[j] = csoft(x[j] * 1.8f);
    loL.put(t, v, n);
    lo.m.set(132.f * sinf(TAU * lo.a.to(.7f, k)) + 30.f * sinf(TAU * lo.b.to(8, k)) + 529.f);
    if (lo.m.a == 0) lo.m.a = lo.m.b;
    const float dm = lo.m.d(n), m0 = lo.m.a;
    f2 w[NB];
    Keep<Pole> h(lo.h), l(lo.l);
    Keep<Rnd> g(rng);
    float z = lo.n;
    EACH {
        z = g.b() * .108f + .9988f * z;
        const f2 v = loL.lin(t + j, (z + m0 + dm * j) * s);
        w[j] = (l(v - h(v, .988f), .77f) + (f2){g.b(), g.b()} * .0006f) * 1.15f;
    }
    lo.n = z;
    mix(F_LOSSG, x, w);
}

void Fx::chew(f2* x) {
    const float dp0 = G[G_chew_depth];
    if (!open(F_CHEW, dp0 > 0 ? play : 0)) return;
    const float dep = ch.dep.to(dp0, .1f, k), fq = G[G_chew_freq], var = G[G_chew_variance];
    const float hf = lesser(22000, .49f * k.sr), lf = hf - (hf - 5000.f) * dep, ts = powf(greater(fq, 0), .1f);
    const float sm = lesser(n / (.01f * k.sr), 1), sp = lesser(n / (.005f * k.sr), 1), sf = lesser(n / (.02f * k.sr), 1);
    f2 w[NB];
    for (int c = 0; c < 2; ++c) {
        auto& s = ch.c[c];
        if (!ch.init) { s.lf = logf(hf); s.pw = 1; s.next = 1000; }
        if (fq <= 0) s.on = false;
        else if (fq >= 1) s.on = true;
        else if ((s.cnt += n) >= s.next) {
            s.cnt = 0;
            s.on = !s.on;
            const float vs = powf(rng.u() * 2.f, var) * k.sr, a = 1.f - ts, st = .2f + .8f * dep;
            const int l = (int)(a * vs), h = (int)((s.on ? a + st - (st - (.001f + .01f * dep)) * ts : 2.f - 1.99f * ts) * vs);
            s.next = h > l ? rng.i(l, h - 1) : l;
        }
        const float m0 = s.mix, p0 = s.pw;
        s.mix += ((s.on ? 1.f : 0.f) - s.mix) * sm;
        s.pw += (1.f + (1.f + 2.f * rng.u()) * dep - s.pw) * sp;
        s.lf += (logf(s.on ? lf : hf) - s.lf) * sf;
        const float cc = 1.f / tanf(PI1 * expf(s.lf) * k.isr), b = 1.f / (cc + 1.f), a1 = (1.f - cc) * b, dm = (s.mix - m0) / n, p1 = (p0 + s.pw) * .5f;
        float v[NB], z = s.z;
        EACH v[j] = clip(x[j][c], -1, 1);
        if (m0 > 1e-4f || s.mix > 1e-4f) {
            const f4 g = m0 + dm * (f4){0, 1, 2, 3};
            EACH4 { const f4 y = ld(v + j); st(v + j, y + (y * exp2v((p1 - 1.f) * log2v(ab(y) + 1e-9f)) - y) * (g + dm * j)); }
        }
        EACH { const float y = z + v[j] * b; z = v[j] * b - y * a1; w[j][c] = y; }
        s.z = z;
    }
    ch.init = true;
    mix(F_CHEW, x, w);
}

void Fx::loss(f2* x) {
    if (!open(F_LOSS, G[G_lossdegrade_mix] * play)) return;
    const int ord = (int)(64 * k.sr / 44100.f), c0 = ord / 2;
    if (!dg.init) {
        dg.init = true;
        for (int i = 0; i < 4; ++i) dg.ph[i] = rng.u() * 4;
        const float bw = k.sr / ord, speed = 15, thick = powf(122500.f / 22201.f, 1) * (22201.f / 2010.f) - 2200.f / 201.f, gap = powf(1600.f / 81.f, .5f) * (81.f / 31.f) - 50.f / 31.f, space = powf(10000.f / 9801.f, .5f) * 980.1f - 980.f;
        float H[128] = {};
        for (int i = 0; i < c0; ++i) {
            const float wn = TAU * greater(i * bw, 20) / (speed * .0254f), tk = wn * thick * 1e-6f, kg = wn * gap * .5e-6f;
            H[i] = H[ord - i - 1] = expf(-wn * space * 1e-6f) * (1.f - expf(-tk)) / tk * sinf(kg) / kg;
        }
        for (int m = 0; m < c0 && m < 36; ++m) {
            float s = 0;
            for (int i = 0; i < ord; ++i) s += H[i] * cosf(TAU * i * m / ord);
            dg.h[m] = s / ord;
        }
        const float bf = speed * .0254f / (gap * 1e-6f * 500.f), V = greater(1.5f * (1000.f - fabsf(bf - 100.f)) / 1000.f, 1);
        dg.pk.co(tanf(PI1 * bf * k.isr), .5f, 1, .5f * (V - 1.f), 0);
        for (int c = 0; c < 2; ++c) dg.lf[c] = logf(2000);
    }
    static const float R[4] = {.2f, .5f, .3333333f, .25f};
    float q[4];
    for (int i = 0; i < 4; ++i) {
        const float p = dg.ph[i];
        q[i] = (p <= 1 ? 1.f - p * p : p <= 3 ? (p - 2) * (p - 2) - 1.f : 1.f - (p - 4) * (p - 4)) * .4f + .5f;
        dg.ph[i] = p + 4.f * R[i] * k.dt;
        if (dg.ph[i] >= 4) dg.ph[i] -= 4;
    }
    const float depth = q[0], amt = q[1], var = q[2], env = q[3], fz2 = 200.f * powf(100.f, 1.f - amt), s = n / (.05f * k.sr);
    const float rel = 20.f * powf(250.f, 1.f - powf(env, .8f)), ta1 = 1.f - expf(-100.f * k.isr), tr = 1.f - expf(-1000.f * k.isr / rel);
    dg.ng += (.33f * depth * amt - dg.ng) * s;
    const int hl = c0 + 34;
    memmove(dg.hist, dg.hist + n, (hl + 2) * 8);
    f2* z = dg.hist + hl + 2;
    EACH z[j] = clip(x[j], 1);
    f2 w[NB];
    const float* src = (const float*)(z - c0);
    const int m1 = sc_min(c0, 36);
    for (int j = 0; j < 2 * n; j += 16) {
        const float *p = src + j, *q = p;
        f4 a[4];
        for (int i = 0; i < 4; ++i) a[i] = ld(p + 4 * i) * dg.h[0];
        for (int m = 1; m < m1; ++m) {
            p -= 2; q += 2;
            const f4 h = all(dg.h[m]);
            for (int i = 0; i < 4; ++i) a[i] += (ld(p + 4 * i) + ld(q + 4 * i)) * h;
        }
        for (int i = 0; i < 4; ++i) st((float*)w + j + 4 * i, a[i]);
    }
    f2 g0, g1, lb, la;
    for (int c = 0; c < 2; ++c) {
        dg.lf[c] += (logf(greater(lesser(fz2 + var * fz2 / .6f * (rng.u() - .5f), .49f * k.sr), 20)) - dg.lf[c]) * s;
        g0[c] = expf(dg.lg[c]);
        dg.lg[c] += (.11512925f * lesser(-24.f * depth + var * 36.f * (rng.u() - .5f), 3) - dg.lg[c]) * s;
        g1[c] = (expf(dg.lg[c]) - g0[c]) / n;
        const float cc = 1.f / tanf(PI1 * expf(dg.lf[c]) * k.isr);
        lb[c] = 1.f / (cc + 1.f);
        la[c] = (1.f - cc) * lb[c];
    }
    {
        Keep<Svf> pk(dg.pk);
        Keep<Rnd> r(rng);
        f2 lv = dg.lv, zz = dg.z;
        i2 up = dg.up;
        const f2 ua = dup(ta1), ur = dup(tr);
        const float ng = dg.ng;
        EACH {
            f2 v = clip(pk(w[j]), 1);
            const f2 l = lv + (up ? ua : ur) * (v - lv);
            up = l > lv;
            lv = l;
            v += ((f2){r.u(), r.u()} - .5f) * ng * l;
            const f2 y = zz + v * lb;
            zz = v * lb - y * la;
            w[j] = y * (g0 + g1 * (float)j);
        }
        dg.lv = lv; dg.z = zz; dg.up = up;
    }
    eqp(F_LOSS, x, w);
}

void Fx::octaver(f2* x) {
    const float ms = G[G_sub_mix], mu = G[G_super_mix];
    const bool a = open(F_SUB, ms), b = open(F_SUPER, mu);
    if (!a && !b) return;
    static const float gn[2] = {3.45f, 2.7f}, lp[2] = {.89f, .3f}, rt[2] = {.53f, .71f};
    f2 dry[NB];
    float m[NB], y[NB], v[2][NB];
    EACH { dry[j] = x[j]; m[j] = sum(x[j]) * .5f; }
    float k0 = 1, k1 = 1;
    for (int q = 0; q < 2; ++q) {
        if (!(q ? b : a)) continue;
        Oct& o = oc[q];
        const Ramp& r = gate[q ? F_SUPER : F_SUB].r;
        o.t.to(ms + mu, .04f, k);
        const float dt = o.w.to(G[G_sub_detune], .1f, k), ph = TAU * o.o.to(rt[q], k), c = powf(lp[q], 44100.f * k.isr), u0 = 1.f / greater(o.t.a, 1), du = (1.f / greater(o.t.b, 1) - u0) / n, dr = r.d(n);
        if (q) { up.run(m, y, n); top.run(m, y, n); } else down.run(m, y, n);
        EACH4 st(y + j, csoft(ld(y + j) * gn[q]));
        float z = o.z;
        EACH y[j] = z += (y[j] - z) * (1.f - c);
        o.z = z;
        ocL[q].put(t, y, n);
        for (int i = 0; i < 2; ++i) {
            o.d[i].set((4.f + dt * (235.f + 230.f * sinf(ph + i * 2.83f))) * k.sr / 48000.f);
            if (o.d[i].a == 0) o.d[i].a = o.d[i].b;
            ocL[q].template sweep<false>(t, o.d[i], v[i], n);
        }
        EACH x[j] += ((f2){v[0][j], v[1][j]} - dry[j] * (u0 + du * j)) * (r.a + dr * j);
        k0 -= r.a * u0;
        k1 -= r.b * (u0 + du * n);
    }
    keep(k0, k1);
}

void Fx::shimmer(f2* x) {
    if (!open(F_SHIM, G[G_shimmer_mix1])) return;
    const float m = mixmod(sh.nm, G[G_shimmer_mod1]), fb = G[G_fb1], win = .5f;
    if (!sh.s[0].init) for (int c = 0; c < 2; ++c) sh.s[c].setup(win, k.sr);
    sh.hp.hp(G[G_hipass1], k);
    sh.lp.lp(G[G_lowpass1], k);
    float a[2][NB], o[2][NB];
    {
        Keep<Svf> hp(sh.hp);
        EACH { const f2 v = hp(x[j]); a[0][j] = v[0]; a[1][j] = v[1]; }
    }
    f2 p[NB];
    for (int c = 0; c < 2; ++c) {
        shL[c].put(t, a[c], n);
        sh.s[c].run(shL[c], t, o[c], G[G_shimmer_oct1], G[G_pitchv1], win * k.sr, 10, rng, n);
        sh.d[c].set(clip((G[G_fbDelay1] + .002f * sinf(TAU * sh.o[c].to(c ? .09f : .07f, k) + (c ? PI1 * .5f : 0))) * k.sr, 2, 65000));
        if (sh.d[c].a == 0) sh.d[c].a = sh.d[c].b;
    }
    {
        Keep<Svf> lp(sh.lp);
        EACH p[j] = lp((f2){o[0][j], o[1][j]} + sh.fb[j] * fb);
    }
    shD.put(t, p, n);
    const Ramp& r = gate[F_SHIM].r;
    shD.sweep<true>(t, sh.d[0], sh.d[1], sh.fb, n);
    const float g0 = r.a * sh.mp, dg1 = (r.b * m - g0) / n;
    sh.mp = m;
    Fade g(g0, dg1);
    EACH sh.fb[j] = soft(sh.fb[j]);
    EACH2 st(x + j, ld(x + j) + ld(p + j) * g());
}

void Fx::prism(f2* x) {
    if (!open(F_PRISM, G[G_prism_mix], 0, .05f)) return;
    const float ring = G[G_prism_ring], tn = pr.lt.to(G[G_prism_tone], .1f, k), co = pr.lc.to(G[G_prism_color], .1f, k), cr = G[G_prism_crisp], mo = G[G_prism_motion], in = 1.f / n;
    pr.hp.hp(700.f * powf(5.f, tn), k);
    pr.air.hp(4200, k);
    pr.lo.lp(6500, k);
    pr.hi.lp(7500, k);
    f2 a[NB], w[NB];
    f4 X = {1e-12f, 1e-12f, 1e-12f, 1e-12f}, A = X, P = X, W = X;
    {
        Duo hp(pr.hp, pr.air), lp(pr.lo, pr.hi);
        f2 l = pr.last;
        EACH {
            const f4 u = hp(two(x[j], x[j])), v = lp(two(lower(u), l));
            l = lower(v);
            a[j] = upper(u);
            w[j] = upper(v);
        }
        pr.last = l;
    }
    prL.put(t, w, n);
    for (int j = 0; j < 2 * n; j += 4) { const f4 u = ld((float*)x + j), v = ld((float*)a + j); X += u * u; A += v * v; P = vmax(P, ab(u)); }
    const f2 el = {X[0] + X[2], X[1] + X[3]}, eh = {A[0] + A[2], A[1] + A[3]};
    const float slow = expf(-6.9077553f * k.dt / .4f), e = sqrtf(sum(el) * in);
    pr.fa = e > pr.fa ? e : pr.fa + (e - pr.fa) * (1.f - expf(-6.9077553f * k.dt / .06f));
    pr.sl += (pr.fa - pr.sl) * (1.f - expf(-6.9077553f * k.dt / .25f));
    pr.el = el + slow * (pr.el - el);
    pr.eh = eh + slow * (pr.eh - eh);
    const float hit = pr.fa / greater(pr.sl, 1e-6f), tr = pr.en.to(clip(hit - 1.15f, 0, 1.5f), 0, expf(-6.9077553f * k.dt / .12f)), g = (1.f + cr * 1.2f * tr) * (.35f + .65f / (1.f + sum(pr.eh) / (sum(pr.el) + 1e-9f) * 4.f)) * 3.f * exp2f(tn * 1.6f - .8f);
    const bool go = hit > 1.6f && pr.on > .05f * k.sr;
    pr.on = go ? n : pr.on + n;
    pr.g[0].set(g * (1.f - co * .7f));
    pr.g[1].set(g * (1.f - fabsf(co * 2.f - 1.f) * .8f) * .5f);
    pr.g[2].set(g * (.1f + co * co * .6f));
    pr.r.set(cr * (.35f + 1.5f * tr));
    memset(w, 0, n * 8);
    for (int i = 0; i < 3; ++i) {
        const int r = i + 2;
        const float ph = pr.v[i].to((.05f + .03f * i) * (1.f + mo * 2.f), k);
        if ((pr.left[i] -= n) <= 0) {
            const float p = sinf(TAU * ph + i * 2.1f) * mo * .9f, v = 1.f + sinf(TAU * ph * 2.f + i) * mo * .6f;
            const float full = (.04f - .005f * i) * k.sr, room = lesser((pr.on - .005f * k.sr) / (3 * i + 3), (t - pr.b[i]) / (i + 1));
            const int l = (int)clip(lesser(full * rng.r(.85f, 1.15f), room) * in, 1, 64) * n, d = (i + 1) * (l + sc_min(2 * l, (int)(full * 1.2f))) + n;
            pr.a[i] = pr.b[i];
            pr.ga[i] = pr.gb[i];
            pr.b[i] = seek(prL, pr.a[i], t + n - d, sc_min(96, d >> 2), 2);
            pr.gb[i] = (f2){(1.f - p) * v, (1.f + p) * v};
            pr.left[i] = l;
            pr.w[i] = 0;
            pr.dw[i] = 1.f / l;
        } else if (go) {
            pr.left[i] = n;
            pr.dw[i] = (1.f - pr.w[i]) * in;
        }
        const uint32_t p = pr.a[i], q = pr.b[i];
        const f2 ga = pr.ga[i], gb = pr.gb[i];
        const f4 g0 = two(ga, ga), g1 = two(gb, gb);
        const float dw = pr.dw[i];
        Fade c(dw * (f2){0, 1} + pr.w[i], dup(dw)), g(pr.g[i].a, pr.g[i].d(n));
        EACH2 {
            const f4 h = c(), e = zlo(h, h), s = e * e * (3.f - 2.f * e);
            const f4 y = two(*prL.get(p + r * j, 0), *prL.get(p + r * j + r, 0)) * g0, v = two(*prL.get(q + r * j, 0), *prL.get(q + r * j + r, 0)) * g1;
            st(w + j, ld(w + j) + (y + s * (v - y)) * g());
        }
        pr.w[i] += dw * n;
        pr.a[i] += r * n;
        pr.b[i] += r * n;
    }
    if (ring > .06f) {
        static const float dt[4] = {.0413f, .0517f, .0631f, .0739f}, rt[4] = {.31f, .37f, .43f, .53f};
        float o[2][NB], d[4][NB + 4], *q[4];
        const float wg = sqrtf(1.f - powf(.001f, .06f / ring));
        for (int i = 0; i < 2; ++i) {
            EACH o[i][j] = w[j][i];
            apn(prA[i], t, o[i], o[i], (uint32_t)((i ? .0061f : .0047f) * k.sr), .6f, n);
            apn(prA[2 + i], t, o[i], o[i], (uint32_t)((i ? .0113f : .0137f) * k.sr), .55f, n);
        }
        for (int i = 0; i < 4; ++i) {
            const float l = (dt[i] + .0004f * sinf(TAU * pr.o[i].to(rt[i], k) + i)) * k.sr, l0 = pr.z[i] > 0 ? pr.z[i] : l, g = powf(.001f, dt[i] / ring) * .5f, inc = (l - l0) * in;
            const int at = (int)l0;
            const float* p = prD[i].get(t, at + 1);
            const f4 f0 = l0 - at + (f4){0, 1, 2, 3} * inc;
            q[i] = prD[i].at(t);
            pr.z[i] = l;
            d[i][3] = pr.y[i];
            EACH4 { const f4 f = f0 + inc * (float)j, u = ld(p + j), v = ld(p + j + 1); st(d[i] + 4 + j, (v + f * (u - v)) * g); }
            pr.y[i] = d[i][n + 3];
        }
        EACH4 {
            f4 e[4];
            for (int i = 0; i < 4; ++i) { const f4 u = ld(d[i] + 4 + j); e[i] = u + (ld(d[i] + 3 + j) - u) * .15f; }
            const f4 l = ld(o[0] + j), r = ld(o[1] + j), s = e[0] + e[1], u = e[2] + e[3], v = e[0] - e[1], z = e[2] - e[3];
            st(q[0] + j, s + u + l); st(q[1] + j, v + z + r); st(q[2] + j, s - u - l); st(q[3] + j, v - z - r);
        }
        EACH4 { st(d[0] + j, ld(d[0] + j + 4) + ld(d[2] + j + 4)); st(d[1] + j, ld(d[1] + j + 4) + ld(d[3] + j + 4)); }
        lay(w, d[0], d[1], dup(wg), dup(0), n);
        for (int i = 0; i < 4; ++i) prD[i].seal(t, n);
    } else if (pr.z[0] > 0) {
        zero(prA); zero(prD); zero(pr.z); zero(pr.y);
    }
    const float a0 = pr.r.a, da = pr.r.d(n) * .5f;
    for (int j = 0; j < 2 * n; j += 4) { const f4 v = ld((float*)w + j) + ld((float*)a + j) * (a0 + da * j); st((float*)w + j, v); W = vmax(W, ab(v)); }
    pr.pk = greater(greater(greater(P[0], P[1]), greater(P[2], P[3])), pr.pk * expf(-k.dt));
    const float m = gate[F_PRISM].r.b;
    pr.l.set(m * m * pr.li.to(lesser(1.f, 1.2f * pr.pk / greater(greater(W[0], W[1]), greater(W[2], W[3]))), expf(-6.9077553f * k.dt / .5f), 0));
    Fade h(pr.l.a, pr.l.d(n));
    EACH2 st(x + j, ld(x + j) + ld(w + j) * h());
}

void Fx::maxi(f2* x) {
    const float hi = G[G_max_high], lo = G[G_max_low];
    if (!open(F_MAXI, hi > 0 || lo > 0 ? 1 : 0)) return;
    const float a = PI1 * 150 * k.isr, b = PI1 * 1200 * k.isr, a1 = 1 + a, d = 1 / (1 + a1 * b), c = 1 - expf(-30 * k.dt);
    ma.hi.to(exp2f(2 * hi / (1 + .35f * sqrtf(ma.eh / (ma.em + 1e-9f)))) - 1, .1f, k);
    ma.lo.to(exp2f(1.66f * lo) - 1, .1f, k);
    const Ramp& r = gate[F_MAXI].r;
    const f2 dg = dup(r.d(n)), dh = dup(ma.hi.d(n)), dl = dup(ma.lo.d(n));
    f2 g = dup(r.a), h = dup(ma.hi.a), l = dup(ma.lo.a), s1 = ma.s1, s2 = ma.s2, eh = dup(0), em = eh;
    EACH {
        const f2 high = (x[j] - a1 * s2 - s1) * d, u = b * high, mid = u + s2, v = a * mid, low = v + s1;
        s2 = mid + u;
        s1 = low + v;
        eh += high * high;
        em += mid * mid;
        x[j] += (h * high - 2 * mid + l * low) * g;
        g += dg; h += dh; l += dl;
    }
    ma.s1 = s1; ma.s2 = s2;
    ma.eh += (sum(eh) / n - ma.eh) * c;
    ma.em += (sum(em) / n - ma.em) * c;
}
void Fx::rotate(f2* x) {
    const float s = G[G_rspeed];
    if (!open(F_ROT, s > 0 ? 1 : 0)) return;
    ro.p = fold01(ro.p + s * k.dt);
    ro.c.set(cosf(TAU * ro.p));
    ro.s.set(sinf(TAU * ro.p));
    if (ro.c.a == 0 && ro.s.a == 0) { ro.c.a = ro.c.b; ro.s.a = ro.s.b; }
    const float dc = ro.c.d(n), ds = ro.s.d(n);
    const Ramp& r = gate[F_ROT].r;
    Fade g(r.a, r.d(n)), c(ro.c.a, dc), q((f2){ro.s.a, -ro.s.a}, (f2){ds, -ds});
    EACH2 { const f4 v = ld(x + j); st(x + j, v + (v * c() + cross(v) * q() - v) * g()); }
}

void Fx::chorus(f2* x) {
    if (!open(F_STCH, G[G_stchorus_mix], .02f)) return;
    float m[NB], a[NB], b[NB];
    sc.f.set(120, 10000, k);
    sc.f.run(x, m, n);
    stL.put(t, m, n);
    float p = sc.o.to(.7f, k) * 4.f;
    const float l = sc.l.to(p < 1 ? p : p < 3 ? 2.f - p : p - 4.f, .06f, k) * .005f * k.sr, c = .0065f * k.sr - 1.f;
    sc.d[0].set(c + l);
    sc.d[1].set(c - l);
    if (sc.d[0].a == 0) sc.d[0].a = sc.d[1].a = c;
    stL.sweep<true>(t, sc.d[0], a, n);
    stL.sweep<true>(t, sc.d[1], b, n);
    const Ramp& r = gate[F_STCH].r;
    const float m0 = sqrtf(r.a), m1 = sqrtf(r.b), dm = (m1 - m0) / n;
    keep(1.f - .38f * m0, 1.f - .38f * m1);
    gain(x, 1.f - .38f * m0, -.38f * dm, n);
    lay(x, a, b, dup(1.25f * m0), dup(1.25f * dm), n);
}

void Fx::vibe(f2* x) {
    if (!open(F_VIBE, G[G_vibe_mix], .008f)) return;
    const float df = G[G_vibe_drift];
    if (vi.r == 0) vi.r = rng.r(.4294967f, .6949f);
    vi.p += vi.r * df * df * df * .001f * n;
    if (vi.p >= TAU) { vi.p -= TAU; vi.r = rng.r(.4294967f, .6949f); }
    vi.d[0].set(129.f - 127.f * sinf(vi.p + 3.f));
    vi.d[1].set(129.f - 127.f * cosf(vi.p + 3.f));
    if (vi.d[0].a == 0) { vi.d[0].a = vi.d[0].b; vi.d[1].a = vi.d[1].b; }
    viL.put(t, x, n);
    f2 w[NB];
    viL.sweep<false>(t, vi.d[0], vi.d[1], w, n);
    mix(F_VIBE, x, w);
}

void Fx::dimension(f2* x) {
    if (!open(F_DIM, G[G_dimension_mix], .03f)) return;
    float m[NB], w[3][NB];
    di.f.set(140, 11000, k);
    di.f.run(x, m, n);
    diL.put(t, m, n);
    const float a = TAU * di.o[0].to(.5f, k), b = TAU * di.o[1].to(5.5f, k);
    for (int i = 0; i < 3; ++i) {
        const float p = i * TAU / 3.f;
        di.d[i].set((.0105f + .005f * sinf(a + p) + .00045f * sinf(b + p + .5f)) * k.sr - 1.f);
        if (di.d[i].a == 0) di.d[i].a = di.d[i].b;
        diL.sweep<true>(t, di.d[i], w[i], n);
    }
    const Ramp& r = gate[F_DIM].r;
    const float m0 = sqrtf(r.a), m1 = sqrtf(r.b), dm = (m1 - m0) / n;
    keep(1.f - .44f * m0, 1.f - .44f * m1);
    EACH4 {
        const f4 a = ld(w[0] + j), b = ld(w[1] + j) * .7f, c = ld(w[2] + j);
        st(w[0] + j, a + b - c * .45f);
        st(w[2] + j, c + b - a * .45f);
    }
    gain(x, 1.f - .44f * m0, -.44f * dm, n);
    lay(x, w[0], w[2], dup(1.19f * m0), dup(1.19f * dm), n);
}

void Fx::haas(f2* x) {
    if (!open(F_HAAS, G[G_haas], .025f)) return;
    const Ramp &r = gate[F_HAAS].r, &m = gate[F_MONO].r;
    const bool on = gate[F_MONO].on;
    f2 lo[NB];
    if (on) bass(mo[1], x, lo, r.a * m.a, r.b * m.b);
    float a[NB];
    EACH a[j] = x[j][1];
    haL.put(t, a, n);
    const float* d = haL.get(t, (uint32_t)(k.sr * .02f));
    f2 w[NB];
    EACH w[j] = (f2){x[j][0], d[j]};
    mix(F_HAAS, x, w);
    if (on) EACH x[j] += lo[j];
}

void Fx::ott(f2* x) {
    if (!open(F_OTT, G[G_ott_mix] > 0 ? 1 : 0)) return;
    static const float P[3][6] = {{-33.8f, -40.8f, .0478f, .282f, 10.3f, .15f}, {-30.2f, -41.8f, .0224f, .282f, 5.7f, .1f}, {-35.5f, -40.8f, .0135f, .132f, 10.3f, .02f}};
    Svf* f = ot.f;
    f[0].lp(88.3f, k); f[1].lp(88.3f, k); f[2].hp(88.3f, k);
    f[3].lp(2500, k); f[4].lp(2500, k); f[5].hp(2500, k);
    f[6].ap(2500, 1.4142f, k);
    const float amt = ot.amt.to(G[G_ott_mix], .1f, k);
    f2 b[3][NB], w[NB];
    float cf[3], q0 = ot.pw[0], q1 = ot.pw[1], q2 = ot.pw[2];
    for (int i = 0; i < 3; ++i) cf[i] = expf(-6.9077553f * k.isr / P[i][5]);
    {
        Keep<Svf> s0(f[0]), s1(f[3]), ap(f[6]);
        Duo d0(f[1], f[2]), d1(f[4], f[5]);
        EACH {
            f2 l, r, m, h;
            split(s0, x[j], l, r);
            const f4 u = d0(two(l, r));
            split(s1, upper(u), m, h);
            const f4 v = d1(two(m, h));
            b[0][j] = l = ap(lower(u));
            b[1][j] = m = lower(v);
            b[2][j] = h = upper(v);
            q0 = q0 * cf[0] + sum(l * l) * (.5f - .5f * cf[0]);
            q1 = q1 * cf[1] + sum(m * m) * (.5f - .5f * cf[1]);
            q2 = q2 * cf[2] + sum(h * h) * (.5f - .5f * cf[2]);
        }
    }
    ot.pw[0] = q0; ot.pw[1] = q1; ot.pw[2] = q2;
    float ga[3], dg1[3];
    for (int i = 0; i < 3; ++i) {
        const float lv = 4.3429448f * logf(greater(ot.pw[i], 1e-10f)) + 3.f;
        const float g = lesser(P[i][0] - lv, 0) * .985f + clip(P[i][1] - lv, 0, 36) * clip((lv + 90.f) * .05f, 0, 1) * .76f;
        const float s = ot.g[i].to(g, expf(-6.9077553f * k.dt / P[i][3]), expf(-6.9077553f * k.dt / P[i][2]));
        ot.a[i].set(expf((s + P[i][4] + 6.f) * amt * .11512925f));
        ga[i] = ot.a[i].a;
        dg1[i] = ot.a[i].d(n);
    }
    Fade g0(ga[0], dg1[0]), g1(ga[1], dg1[1]), g2(ga[2], dg1[2]);
    EACH2 st(w + j, ld(b[0] + j) * g0() + ld(b[1] + j) * g1() + ld(b[2] + j) * g2());
    mix(F_OTT, x, w);
}

void Fx::filter(f2* x) {
    const bool pt = G[G_tilt_pos] > 0, pf = G[G_filter_pos] > 0, a = tone[0].to(V[0], pt, pf, k), b = tone[1].to(V[1], pt, pf, k);
    for (int v = 0; v < 2; ++v) {
        f2 e = dup(0);
        for (int j = 0; j < n; j += 4) e += dry[v][j] * dry[v][j];
        en[v] = greater(sum(e), en[v] + (sum(e) - en[v]) * lesser(k.dt * 12.f, 1));
    }
    if (en[0] + en[1] > 1e-7f) share = en[0] / (en[0] + en[1]);
    wt.to(share, .3f, k);
    if (!a && !b) { way = 0; return; }
    const float lo = way ? wt.b : lesser(wt.b, lesser(part[0].b, part[1].b)), hi = way ? wt.b : greater(wt.b, greater(part[0].b, part[1].b));
    const bool lone = lo > .9999f, other = hi < 1e-4f;
    const int to = lone ? 1 : other ? 2 : tone[0].like(tone[1]) ? 3 : 0;
    if (to != way) {
        if (way == 3) { tone[1].scale(0); tone[1].take(tone[0], 1.f - wt.a); }
        if (to == 3) tone[0].take(tone[1], 1);
        if (!to) { zero(own); zero(pw); part[0] = part[1] = wt; }
        way = to;
    }
    if (to == 1 || to == 2) {
        tone[2 - to].scale(0);
        if (to == 1 ? a : b) tone[to - 1].run(x, n);
        return;
    }
    if (to == 3) { tone[0].run(x, n); return; }
    const float dg = (gb - ga) / n, c = lesser(TAU * 1200.f * k.isr, 1), m = lesser(k.dt * 8.f, 1);
    const Ramp2 o(own[0], own[1], n), w(part[0], part[1], n);
    f2 y[NB], l0 = lows[0], l1 = lows[1], l2 = lows[2], m0 = lows[3], m1 = lows[4], m2 = lows[5], s[2][3] = {};
    EACH {
        const f2 p = dry[0][j], q = dry[1][j], g = o[j], u = w[j];
        const float gn = ga + dg * j;
        const f2 r = x[j] - (p + q) * gn;
        m0 += (p - m0) * c; l0 += (m0 - l0) * c;
        m1 += (q - m1) * c; l1 += (m1 - l1) * c;
        m2 += (r - m2) * c; l2 += (m2 - l2) * c;
        const f2 h0 = p - l0, h1 = q - l1, h2 = r - l2, a0 = l0 + l1, a1 = h0 + h1;
        const f2 t0 = p - 2.f * m0 + l0, t1 = q - 2.f * m1 + l1;
        s[0][0] += l2 * a0; s[0][1] += l0 * l0; s[0][2] += l1 * l1;
        s[1][0] += (r - 2.f * m2 + l2) * (t0 + t1); s[1][1] += t0 * t0; s[1][2] += t1 * t1;
        y[j] = p * gn + l0 * g[0] + h0 * g[1] + (l2 - a0 * g[0]) * u[0] + (h2 - a1 * g[1]) * u[1];
        x[j] -= y[j];
    }
    lows[0] = l0; lows[1] = l1; lows[2] = l2; lows[3] = m0; lows[4] = m1; lows[5] = m2;
    for (int i = 0; i < 2; ++i) {
        for (int v = 0; v < 3; ++v) pw[i][v] += (s[i][v] - pw[i][v]) * m;
        const float e0 = sum(pw[i][1]), e1 = sum(pw[i][2]), t = e0 + e1;
        own[i].set(sum(pw[i][0]) / (t + 1e-9f));
        part[i].to(t > 1e-7f ? e0 / t : share, .3f, k);
    }
    if (a) tone[0].run(y, n);
    if (b) tone[1].run(x, n);
    EACH x[j] += y[j];
}

void Fx::spiral(f2* x) {
    if (!open(F_SPIRAL, G[G_spiral_mix])) return;
    const float rise = G[G_spiral_rise];
    f2 w[NB];
    sp.run(spL, t, x, w, {60.f / greater(G[G_spiral_bpm], 1) * G[G_spiral_div], G[G_spiral_feedback], rise >= .5f ? rise * 2.f : rise + .5f, G[G_spiral_glide], G[G_spiral_span], G[G_spiral_tone], G[G_spiral_spin]}, k, n);
    const Ramp& m = gate[F_SPIRAL].r;
    blend(x, w, 1, 0, m.a, m.d(n), n);
    blend(dly, w, 1, 0, m.a, m.d(n), n);
}

void Fx::halo(f2* x) {
    if (!open(F_HALO, G[G_halo_mix], 0, .05f)) return;
    const float w0 = -TAU * k.isr, sat = G[G_halo_sat], a = sat * sat * sat * 2.f + .6667f, ia = 1.f / a, fb = G[G_halo_fb], rate = G[G_halo_rate], dp = G[G_halo_depth];
    const float sn = sinf(logf(rate * 10.f) * 1.364376f - .8988f), dh = sn * sn * .7853982f, al = .0986f - dh, ar = .0986f + dh;
    const float hc = lesser(expf(w0 * G[G_halo_lowcut]), .99999f), lp = expf(w0 * G[G_halo_tone]), ci = expf(w0 * 8750.f * powf(.31143f, sat)), c6 = expf(w0 * 670.f);
    const float tm = ha.t.to(G[G_halo_time], .5f, k), ph = TAU * ha.o.to(rate, k), m0 = cosf(ph) * dp, m1 = sinf(ph) * dp;
    ha.d[0].set((tm * .75f + m0 * .005f) * k.sr);
    ha.d[1].set((tm * .75f + m1 * .005f) * k.sr);
    ha.d[2].set((tm + (m0 * cosf(al) + m1 * sinf(al)) * .0075f) * k.sr);
    ha.d[3].set((tm + (m0 * cosf(ar) + m1 * sinf(ar)) * .51f * .0075f) * k.sr);
    for (int i = 0; i < 4; ++i) { Ramp& r = ha.d[i]; r.b = greater(r.b, 1); if (r.a == 0) r.a = r.b; }
    f2 s[NB], u[NB], v[NB];
    const float i3 = ia * -.33333f;
    {
    Keep<Pole> p1(ha.s1), p2(ha.s2), p3(ha.s3);
    EACH {
        const f2 c = clip(x[j] * a, 1);
        const f2 v = p2(p1(c * (c * c * i3 + ia), ci), ci);
        s[j] = p3(v, c6) * .206f + v * .794f;
        u[j] = ha.fa[j] * fb + s[j];
    }
    }
    hA.put(t, u, n);
    hA.sweep<false>(t, ha.d[0], ha.d[1], v, n);
    {
        Keep<Pole> p(ha.a);
        Keep<Dc> d(ha.da);
        EACH {
            ha.fa[j] = d(p(v[j], lp), hc);
            u[j] = ha.fb[j] * fb - s[j] - ha.fa[j] * .5f;
        }
    }
    hB.put(t, u, n);
    hB.sweep<false>(t, ha.d[2], ha.d[3], v, n);
    Keep<Pole> p(ha.b);
    Keep<Dc> d(ha.db);
    const Ramp& r = gate[F_HALO].r;
    const float g0 = r.a * r.a * 1.45f, dg1 = (r.b * r.b * 1.45f - g0) / n;
    EACH {
        ha.fb[j] = d(p(v[j], lp), hc);
        const f2 w = (ha.fa[j] + ha.fb[j]) * (g0 + dg1 * j);
        dly[j] += w;
        x[j] += w;
    }
}

void Fx::delay(f2* x) {
    if (!open(F_DELAY, G[G_delay_mix])) { duck = 1; return; }
    const float wr = G[G_wiggle_rate], tm = G[G_delay_time], ster = G[G_stereo];
    const float r2 = wr * (1.f + de.n1.to(.13f, rng, k) * .18f), dr1 = de.n2.to(wr * .15f, rng, k) * .35f;
    const float bs = (sinf(TAU * de.o[0].to(wr * .6f, k)) + sinf(TAU * de.o[1].to(wr * .63f, k))) * .5f;
    const float wb = sinf(TAU * de.o[2].to(r2 + dr1 * .6f, k)) * (de.n3.to(wr * .1775f, rng, k) * .35f + .85f) * .25f;
    if (rng.u() < wr * 4.7f * k.dt) de.latch = rng.b();
    const float md = G[G_wiggle_depth] * (bs * .4f + dr1 + wb + de.latch * .08f);
    for (int c = 0; c < 2; ++c) {
        de.d[c].set(clip((de.t[c].to(c ? tm * G[G_delay_ratio] : tm, .7f, k) + md) * k.sr, 2, lesser(5 * k.sr, 262000)));
        if (de.d[c].a == 0) de.d[c].a = de.d[c].b;
    }
    de.hp.hp(G[G_delay_highpass], k);
    de.lp.lp(G[G_delay_lowpass], k);
    const float fg = 1.35f * (1.f - ster * .35f) * G[G_delay_feedback];
    f2 v[NB];
    float m[NB];
    {
        Keep<Svf> hp(de.hp), lp(de.lp);
        EACH { v[j] = x[j] + soft(swap(lp(hp(de.fb[j]))) * fg); m[j] = sum(x[j]); }
    }
    deL.put(t, v, n);
    de.am = follow(m, de.am, .005f, .05f, k, n);
    duck = de.dk.to(1.f - clip(sqrtf(de.am) * G[G_delay_duck] * 6.f, 0, 1), expf(-6.9077553f * k.dt / .15f), expf(-6.9077553f * k.dt / .02f));
    const float pn = (clip((sinf(TAU * de.o[3].to(.5f / greater(tm, .1f), k)) + de.n4.to(.4f, rng, k) * .3f) * (ster * .77f), -1, 1) + 1.f) * (PI1 * .25f);
    de.b[0].set(cosf(pn));
    de.b[1].set(sinf(pn));
    de.g.set(gate[F_DELAY].r.b * 1.8f * duck);
    deL.sweep<true>(t, de.d[0], de.d[1], v, n);
    Fade b((f2){de.b[0].a, de.b[1].a}, (f2){de.b[0].d(n), de.b[1].d(n)}), g(de.g.a, de.g.d(n));
    EACH2 {
        const f4 y = ld(v + j) * b(), w = y * g();
        st(de.fb + j, y);
        st(dly + j, ld(dly + j) + w);
        st(x + j, ld(x + j) + w);
    }
}

template <int S> INL void apl(Line<S>& l, uint32_t t, const float* in, float* out, const Ramp& r, float g, int n) {
    float v[NB], *w = l.at(t);
    l.template sweep<false>(t, r, v, n);
    pairs<4>(0, n, FN(int j) {
        const f4 u = ld(v + j), y = ld(in + j) + g * u;
        return (f8){y, u - g * y};
    }, FN(int j, const f8& v) { st(w + j, v.a); st(out + j, v.b); });
    l.seal(t, n);
}

void Fx::plate(f2* x, float mx) {
    if (!open(F_PLATE, mx, 0, .05f)) return;
    const float r = k.sr / 29761.f, fz1 = pl.fz.to(G[G_rev_freeze], .1f, k), nf = 1.f - fz1, dc = G[G_rev_decay], dk = dc + (.9999f - dc) * fz1, dm = G[G_rev_damp] * nf, em = 1.f - dm;
    const float mr = G[G_rev_mrate], md = pl.md.to(lesser(G[G_rev_mdepth] * .005f / greater(mr, .05f), .03f), .5f, k), se = 1.f - pl.ser.to(G[G_rev_series], .05f, k);
    f2 v[NB];
    float a[4][NB], b[3][NB], c[2][NB];
    pl.hp.hp(80, k);
    {
        Keep<Svf> hp(pl.hp);
        EACH v[j] = hp(x[j] - dly[j] * se) * nf;
    }
    pre[0].put(t, v, n);
    const f2* p = pre[0].get(t, (uint32_t)(clip(G[G_rev_pre], 0, .25f) * k.sr));
    EACH { c[0][j] = p[j][0]; c[1][j] = p[j][1]; }
#define L(x) (uint32_t)((x) * r)
    for (int i = 0; i < 2; ++i) {
        apn(pi1[i], t, c[i], c[i], i ? L(151) : L(142), .75f, n);
        apn(pi1[2 + i], t, c[i], c[i], i ? L(113) : L(107), .75f, n);
        apn(pi2[i], t, c[i], c[i], i ? L(397) : L(379), .625f, n);
        apn(pi2[2 + i], t, c[i], c[i], i ? L(289) : L(277), .625f, n);
        pl.d[i].set((i ? 908 : 672) * r + md * (1.f + sinf(TAU * pl.o[i].to(mr * (i ? .89f : 1.f) * (pl.n[i].to(.13f, rng, k) * .4f + 1.f), k) + (i ? 1.6f : 0))) * k.sr);
        if (pl.d[i].a == 0) pl.d[i].a = pl.d[i].b;
    }
    const float *s0 = pa[1].get(t, L(4453)), *s1 = pb[1].get(t, L(4217)), *a4 = pa[3].get(t, L(3720)), *b4 = pb[3].get(t, L(3163));
    f2 z = pl.z, q[NB], e[NB];
    pc.sweep<true>(t, pl.d[0], pl.d[1], e, n);
    float *wa = pa[1].at(t), *wb = pb[1].at(t);
    EACH {
        z = em * (f2){s0[j], s1[j]} + dm * z;
        a[1][j] = z[0] * dk;
        b[1][j] = z[1] * dk;
        const f2 y = e[j], u = (f2){c[1][j] + pl.fb[j] * dk, c[0][j] + a4[j] * dk} - .7f * y, o = y + .7f * u;
        q[j] = u;
        wa[j] = a[0][j] = o[0];
        wb[j] = b[0][j] = o[1];
    }
    pl.z = z;
    pc.put(t, q, n);
    pa[1].seal(t, n);
    pb[1].seal(t, n);
    memcpy(a[3], a4, n * 4);
    memcpy(pl.fb, b4, n * 4);
    apn(pa[2], t, a[1], a[2], L(1800), .5f, n);
    pa[3].put(t, a[2], n);
    apn(pb[2], t, b[1], b[2], L(2656), .5f, n);
    pb[3].put(t, b[2], n);
    const float *b27 = pb[1].get(t, L(2700)), *a19 = pa[1].get(t, L(1990)), *a33 = pa[1].get(t, L(3300)), *b21 = pb[1].get(t, L(2100)), *b02 = pb[3].get(t, L(200));
#undef L
    pl.g.set(gate[F_PLATE].r.b * .71f * sqrtf(1.f - dc * dc * dc * dc));
    const float g = pl.g.a, dg1 = pl.g.d(n);
    float o[2][NB];
    EACH4 {
        st(o[0] + j, ld(b[0] + j) + ld(b27 + j) + ld(pl.fb + j) - ld(a19 + j) - ld(a[1] + j) - ld(b[2] + j));
        st(o[1] + j, ld(a[0] + j) + ld(a33 + j) + ld(a[3] + j) - ld(a[2] + j) - ld(b21 + j) - ld(b02 + j));
    }
    lay(x, o[0], o[1], dup(g), dup(dg1), n);
}

void Fx::bib(f2* x, float mx) {
    if (!open(F_BIB, mx, 0, .05f)) return;
    const float r = k.sr / 24000.f, fz1 = bi.fz.to(G[G_rev_freeze], .1f, k), nf = 1.f - fz1, g = lesser(powf(G[G_rev_decay], 1.2372f) * 1.0493f, 1), gd = (1.f - g) * fz1 + g, g3 = (1.f - g * .954f) * fz1 + g * .954f, dm = powf(G[G_rev_damp], .738f) * nf;
    const float mr = G[G_rev_mrate], md = bi.md.to(lesser(G[G_rev_mdepth] * .0022222f / greater(mr, .05f), .012f), .5f, k) * k.sr, se = 1.f - bi.ser.to(G[G_rev_series], .05f, k), sm = G[G_rev_shim];
    const float p0 = TAU * bi.o[0].to(mr * .33514f, k), p1 = TAU * bi.o[1].to(mr * 1.04914f, k);
    const float m[4] = {(cosf(p0) + 1.f) * md, (sinf(p0) + 1.f) * md, (cosf(p1) + 1.f) * md, (sinf(p1) + 1.f) * md};
    const float e = k.dt * 11.71875f, sg = lesser(sm * sm * 3.125f / (sqrtf(sqrtf(greater(1.f - g, 0))) * -4.f + 5.f), .85f) * nf / (1.f - e - e);
    if (!bi.init) { bi.init = true; bi.saw[1] = -1; bi.rnd[0] = rng.r(.0853542f, .1706462f); bi.rnd[1] = rng.r(.0853542f, .1706462f); }
    const bool ng = sm < 0;
    for (int i = 0; i < 2; ++i) {
        bool w = false;
        if ((bi.saw[i] += e) >= 1.f) { bi.saw[i] -= 2.f; bi.rnd[i] = rng.r(.0853542f, .1706462f); w = true; bi.low = bi.dn[0] | bi.dn[1]; }
        if (bi.dn[i] != ng && (w || bi.sw[i].b == 0)) { bi.dn[i] = ng; bi.low |= ng; w = true; }
        bi.sd[i].set(clip((bi.rnd[i] - k.dt + bi.saw[i] * (bi.dn[i] ? .0426667f : -.0853333f)) * k.sr, 1, 16000));
        if (w || bi.sd[i].a == 0) bi.sd[i].a = bi.sd[i].b;
        bi.sw[i].set(greater(1.f - e - fabsf(bi.saw[i]), 0) * sg);
    }
    const float base[4] = {672 * r, 908 * r, 1860 * r, 1581 * r - n};
    for (int i = 0; i < 4; ++i) { bi.d[i].set(base[i] - m[i]); if (bi.d[i].a == 0) bi.d[i].a = bi.d[i].b; }
    f2 v[NB];
    bi.lp.lp(10500, k);
    EACH v[j] = x[j] - dly[j] * se;
    pre[1].put(t, v, n);
    const f2* p = pre[1].get(t, (uint32_t)(clip(G[G_rev_pre], 0, .25f) * k.sr));
    float il[NB], ir[NB], T[NB], a1[NB], a2[NB], a3[NB], a4[NB], b1[NB], b2[NB], b3[NB], q[NB], T2[NB];
    {
        Keep<Svf> lp(bi.lp);
        EACH { const f2 y = lp(p[j]) * (nf * .125f); il[j] = y[0]; ir[j] = y[1]; T[j] = y[0] + y[1]; }
    }
#define L(x) (uint32_t)((x) * r)
    apn(bt[0], t, T, T, L(142), -.5f, n);
    EACH T[j] += il[j] - ir[j];
    apn(bt[1], t, T, T, L(107), -.5f, n);
    apn(bt[2], t, T, T, L(379), -.5f, n);
    apn(bt[3], t, T, T, L(277), -.5f, n);
    const float *w0 = bW[0].get(t, L(2226)), *w1 = bW[1].get(t, L(2108));
    bL[1].sweep<false>(t, bi.d[3], b2, n);
    const float dcf = fz1 * .0315f + .968f, up = expf(-2.3025851f * k.isr / .018f), dn = expf(-2.3025851f * k.isr / 8.f), em = 1.f - dm;
    float u[NB];
    {
        Keep<Rec> s(bi.r);
        EACH {
            s.z = em * (f2){w1[j], w0[j]} + dm * s.z;
            q[j] = s.z[0] + ir[j] * .5f;
            u[j] = s.z[1] * gd + il[j] * .5f;
            const float y = b2[j] * g3;
            s.dy = (y - s.dx) + dcf * s.dy;
            s.dx = y;
            const float h = fabsf(s.dy), m = h < s.am ? dn : up;
            s.am = (1.f - m) * h + m * s.am;
            T2[j] = T[j] + s.dy * (.25f / greater(s.am, .25f));
        }
    }
    apn(bL[0], t, q, b1, L(2656), -.5f, n);
    bL[1].put(t, b1, n);
    apl(bL[2], t, T2, a1, bi.d[0], -.5f, n);
    apn(bt[4], t, a1, a2, L(95), -.5f, n);
    apn(bL[3], t, u, a3, L(1800), -.5f, n);
    bL[4].put(t, a3, n);
    bL[4].sweep<false>(t, bi.d[2], a4, n);
    EACH4 st(q + j, ld(a4 + j) * gd + ld(T + j));
    apl(bL[5], t, q, b3, bi.d[1], -.5f, n);
#undef L
    const Ramp2 sd(bi.sd[0], bi.sd[1], n), sw(bi.sw[0], bi.sw[1], n);
    const f2 lo = {(float)bi.dn[0], (float)bi.dn[1]}, hi = 1.f - lo;
    const bool low = bi.low;
    if (low) bi.hp.hp(60, k);
    float *y0 = bW[0].at(t), *y1 = bW[1].at(t);
    Keep<Svf> hp(bi.hp);
    EACH {
        const f2 d = sd[j] + (float)n, g = sw[j];
        const uint32_t i0 = (uint32_t)d[0], i1 = (uint32_t)d[1];
        const float *p0 = bW[0].get(t + j, i0 + 1), *p1 = bW[0].get(t + j, i1 + 1), *q0 = bW[1].get(t + j, i0 + 1), *q1 = bW[1].get(t + j, i1 + 1);
        const f2 fr = d - (f2){(float)i0, (float)i1}, u = {p0[1], p1[1]}, v = {q0[1], q1[1]};
        const f2 a = (u + fr * ((f2){p0[0], p1[0]} - u)) * g, b = (v + fr * ((f2){q0[0], q1[0]} - v)) * g;
        f2 z = low ? (f2){a2[j], b3[j]} + (f2){sum(a * hi), sum(b * hi)} + hp((f2){sum(a * lo), sum(b * lo)}) : (f2){a2[j] + a[0] + a[1], b3[j] + b[0] + b[1]};
        z = clip(z, 1.41421f);
        z = z * (1.f - z * z * .1666667f);
        y0[j] = z[0];
        y1[j] = z[1];
    }
    bW[0].seal(t, n);
    bW[1].seal(t, n);
    bi.g.set(gate[F_BIB].r.b * 3.9f * sqrtf(1.f - g * g * g * g * .85f));
    const float gg = bi.g.a, dg1 = bi.g.d(n);
    EACH4 { st(a1 + j, ld(a1 + j) + ld(a3 + j) + ld(b2 + j)); st(a2 + j, ld(a2 + j) + ld(a4 + j) + ld(b1 + j)); }
    lay(x, a1, a2, dup(gg), dup(dg1), n);
}

static const float kTap[36] = {19, 23, 24, 29, 41, 43, 47, 70, 73, 79, 113, 127, 131, 151, 181, 222, 239, 302, 384, 445, 460, 632, 635, 830, 1327, 1449, 1657, 1880, 1903, 2083, 2114, 2178, 2801, 2990, 3309, 3425};
static const float kCity[12][6] = {{1449, 1657, 2083, 113, 151, 181}, {830, 2178, 3309, 635, 1880, 3425}, {29, 1327, 79, 445, 70, 460}, {23, 47, 73, 239, 1495, 2801}, {19, 43, 384, 302, .5f, 24}, {1903, 41, 2114, 632, 127, 222}, {1903, 19, 23, 29, 830, 1449}, {41, 43, 47, 1327, 2178, 1657}, {2114, 384, 73, 79, 3309, 2083}, {632, 302, 239, 445, 635, 113}, {127, 131, 2990, 70, 1880, 151}, {222, 24, 2801, 460, 3425, 181}};

void Fx::city(f2* x, float mx) {
    if (!open(F_CITY, mx, 0, .05f)) return;
    const float r = k.sr / 24000.f;
    if (!ci.init) {
        ci.init = true;
        uint32_t o = 0;
        for (int b = 0; b < 12; ++b) for (int c = 0; c < 6; ++c) {
            Tight& q = cl[b][c];
            q.d = (uint32_t)(kCity[b][c] * r);
            uint32_t s = 128;
            while (s < q.d + NB) s <<= 1;
            if (o + s + NB > sizeof cp / 4) { s = 128; o = 0; q.d = 32; }
            q.o = o;
            q.m = s - 1;
            o += s + NB;
        }
    }
    const float fz1 = ci.fz.to(G[G_rev_freeze], .1f, k), nf = 1.f - fz1, gb = powf(G[G_rev_decay], 1.314f), se = 1.f - ci.ser.to(G[G_rev_series], .05f, k), po = ci.pos.to(clip(G[G_rev_pos], 0, 1), .5f, k), ps = po * 27.f, cl1 = 1.f - po;
    f2 v[NB];
    EACH v[j] = x[j] - dly[j] * se;
    pre[2].put(t, v, n);
    const f2* p = pre[2].get(t, (uint32_t)(clip(G[G_rev_pre], 0, .25f) * k.sr));
    float i0[2][NB], e[2][NB], u[2][NB];
    unweave(p, i0[0], i0[1], nf, n);
    for (int c = 0; c < 2; ++c) ci.am[c] = follow(i0[c], ci.am[c], .01f, .1f, k, n);
    const float am = 1.f - lesser(greater(ci.am[0], ci.am[1]), 1), tg = lesser(gb + (1.f - am * am * am) * .4228f, .97868f), sr1 = 23.f * k.dt;
    ci.sl += clip(tg - ci.sl, -sr1, sr1);
    ci.ns = rng.b() * .111f * .297f + .703f * ci.ns;
    ci.g.set((ci.sl + ci.ns) * nf + fz1 * .99995f);
    static const int off[9] = {3, 7, 8, 2, 4, 6, 0, 1, 5}, ix[2][3][3] = {{{0, 1, 2}, {3, 4, 5}, {6, 7, 8}}, {{2, 5, 8}, {1, 4, 7}, {0, 3, 6}}};
    for (int i = 0; i < 9; ++i) {
        const float q = ps + off[i];
        const int a = sc_min((int)q, 34);
        ci.tp[i].set((kTap[a] + (q - a) * (kTap[a + 1] - kTap[a])) * r);
        if (ci.tp[i].a == 0) ci.tp[i].a = ci.tp[i].b;
    }
    const float g = ci.g.a, dg1 = ci.g.d(n);
    const f4 jv = {0, 1, 2, 3};
    for (int c = 0; c < 2; ++c) {
        float h[3][NB], w[3][NB];
        for (int s = 0; s < 3; ++s) {
            for (int q = 0; q < 3; ++q) {
                Line<8192>& l = cE[c * 7 + (s ? 1 + (s - 1) * 3 + q : 0)];
                if (s) l.put(t, w[q], n); else if (!q) l.put(t, i0[c], n);
                const Ramp& tp = ci.tp[ix[c][s][q]];
                if (tp.a == tp.b) {
                    const uint32_t i = (uint32_t)tp.a;
                    const float f = tp.a - i, *z = l.get(t, i + 1);
                    EACH4 { const f4 a = ld(z + j + 1); st(h[q] + j, a + f * (ld(z + j) - a)); }
                } else l.sweep<false>(t, tp, h[q], n);
            }
            if (s < 2) EACH4 { const f4 a = ld(h[0] + j), b = ld(h[1] + j), d = ld(h[2] + j), m = (a + b + d) * (-2.f / 3.f); st(w[0] + j, a + m); st(w[1] + j, b + m); st(w[2] + j, d + m); }
        }
        EACH4 { const f4 a = ld(h[0] + j) - 2.f * (ld(h[1] + j) + ld(h[2] + j)); st(e[c] + j, a); st(u[c] + j, ld(i0[c] + j) + a * .5625f); }
    }
    float o[2][NB];
    const float *R[6];
    float *W[6], *D[2] = {o[1], o[0]};
    for (int c = 0; c < 6; ++c) R[c] = cq[c].get(t, (uint32_t)(kCity[0][c] * r));
    const float *in[2] = {u[0], u[1]};
    for (int b = 1; b < 13; ++b) {
        const bool last = b == 12;
        for (int c = 0; c < 6; ++c) W[c] = last ? cq[c].at(t) : cp + cl[b][c].o + (t & cl[b][c].m);
        if (b == 6 || last) {
            const int s = last;
            float q[NB + 2];
            float* d = D[s];
            const float* w = in[s];
            q[0] = ci.o1[s][0]; q[1] = ci.o1[s][1];
            EACH4 {
                const f4 gn = g + dg1 * (jv + (float)j), a = ld(R[0] + j), y = ld(w + j), m = (a + ld(R[1] + j) + ld(R[2] + j) + ld(R[3] + j) + ld(R[4] + j) + ld(R[5] + j)) * (-1.f / 3.f), z = m * gn + y;
                st(d + j, a + m); st(q + 2 + j, a + m);
                for (int c = 0; c < 5; ++c) st(W[c] + j, ld(R[c + 1] + j) * gn + z);
            }
            EACH4 { const f4 gn = g + dg1 * (jv + (float)j); st(W[5] + j, (ld(d + j) + ld(q + j)) * (gn * .5f) + ld(w + j)); }
            ci.o1[s][0] = d[n - 2]; ci.o1[s][1] = d[n - 1];
        } else EACH4 {
            const f4 a = ld(R[0] + j), b = ld(R[1] + j), c = ld(R[2] + j), d = ld(R[3] + j), f = ld(R[4] + j), h = ld(R[5] + j), m = ((a + b) + (c + d) + (f + h)) * (-1.f / 3.f);
            st(W[0] + j, a + m); st(W[1] + j, b + m); st(W[2] + j, c + m); st(W[3] + j, d + m); st(W[4] + j, f + m); st(W[5] + j, h + m);
        }
        for (int c = 0; c < 6; ++c) {
            if (last) { cq[c].seal(t, n); continue; }
            const Tight& q = cl[b][c];
            float* l = cp + q.o;
            const uint32_t w = t & q.m;
            if (w < (uint32_t)NB) memcpy(l + q.m + 1 + w, l + w, n * 4);
            R[c] = l + ((t - q.d) & q.m);
        }
    }
    const float lv = gate[F_CITY].r.b, gn = sqrtf(greater(1.f - gb * gb, 0));
    ci.lp.lp(7000.f * exp2f(cl1), k);
    ci.gn.set(lv * gn * .89f * powf(10.f, cl1 * -.5f));
    ci.er.set(lv * .3516f * (gn * po + 1.6f * cl1));
    const float ga = ci.gn.a, dg2 = ci.gn.d(n), ge = ci.er.a, dg3 = ci.er.d(n);
    Keep<Svf> lp(ci.lp);
    memset(v, 0, n * 8);
    lay(v, e[0], e[1], dup(ge), dup(dg3), n);
    lay(v, o[0], o[1], dup(-ga), dup(-dg2), n);
    EACH x[j] += lp(v[j]);
}

template <int S> static const f2* tail2(const Line2<S>& l, uint32_t t, int b, const float* s, float x, float dx, f2* w, int n) {
    const f2 *p = l.get(t, (uint32_t)(b * s[0])), *q = l.get(t, (uint32_t)(b * s[1]));
    if (s[0] == s[1]) return p;
    EACH w[j] = p[j] + (q[j] - p[j]) * (x + dx * j);
    return w;
}

static float ease(float x) { x = lesser(x, 1); return x * x * (3.f - 2.f * x); }

static void house(const f2* const* p, f2 (*o)[NB], f2* m, int n) {
    for (int j = 0; j < n; j += 2) {
        f4 h[4];
        for (int i = 0; i < 4; ++i) h[i] = ld((const float*)(p[i] + j));
        const f4 s = (h[0] + h[1] + h[2] + h[3]) * .5f;
        for (int i = 0; i < 4; ++i) st((float*)(o[i] + j), h[i] - s);
        if (m) st((float*)(m + j), s);
    }
}

void Fx::galactic(f2* x, float mx) {
    if (!open(F_GALAX, mx, 0, .05f)) return;
    const float r = k.sr / 48000.f, sz = clip(G[G_rev_size], 0, 1) * 1.77f + .1f;
    float* s = gx.s;
    if (s[0] == 0) { s[0] = s[1] = sz * r; gx.sp = 1; }
    const float x1 = s[0] == s[1] ? 0 : gx.x + k.dt * 12.f, x0 = ease(gx.x), dx = (ease(x1) - x0) / n;
    const float fz1 = gx.fz.to(G[G_rev_freeze], .1f, k), nf = 1.f - fz1, se = 1.f - gx.ser.to(G[G_rev_series], .05f, k), g1 = powf(G[G_rev_decay], 1.0494f * s[1] / r);
    const float f = clip(G[G_rev_mrate], .01f, 8), md = gx.md.to(G[G_rev_mdepth], .5f, k), am = lesser(254.f * md / (md + .3f) * r, .07f * k.sr / (TAU * f)), pd = gx.pre.to(clip(G[G_rev_pre], 0, .25f) * k.sr, .4f, k) + 2.f;
    gx.p += f * gx.sp * k.dt;
    if (gx.p >= 1) { gx.p -= (int)gx.p; gx.sp = rng.r(.76f, 1.24f); }
    for (int c = 0; c < 2; ++c) {
        gx.d[c].set(pd + am * (1.f + sinf(TAU * (gx.p + c * .25f))));
        if (gx.d[c].a == 0) gx.d[c].a = gx.d[c].b;
    }
    gx.lc.to(1.f - clip(G[G_rev_damp], 0, .97f), .05f, k);
    gx.g.set(g1 * nf + .99999f * fz1);
    gx.o.set(gate[F_GALAX].r.b * 1.41f * sqrtf(greater(1.f - g1 * g1, 0)));
    const float g = gx.g.a, dg = gx.g.d(n), lc = gx.lc.a, dl = gx.lc.d(n), o = gx.o.a, dout = gx.o.d(n);
    f2 v[NB], m[NB], w[4][NB], b[4][NB];
    EACH v[j] = x[j] - dly[j] * se;
    pre[3].put(t, v, n);
    pre[3].sweep<true>(t, gx.d[0], gx.d[1], v, n);
    f2 zi = gx.zi, zo = gx.zo;
    EACH v[j] = zi += (v[j] * nf - zi) * (lc + dl * j);
    const f2* e[4] = {tail2(gE, t, 7607, s, x0, dx, w[0], n), tail2(gF, t, 4217, s, x0, dx, w[1], n), tail2(gG, t, 2269, s, x0, dx, w[2], n), tail2(gH, t, 1597, s, x0, dx, w[3], n)};
    house(e, b, m, n);
    for (int i = 0; i < 4; ++i) { Fade h(g, dg); EACH2 st(b[i] + j, ld(v + j) + cross(ld(b[i] + j)) * h()); }
    gI.put(t, b[0], n); gJ.put(t, b[1], n); gK.put(t, b[2], n); gL.put(t, b[3], n);
    const f2* a[4] = {tail2(gI, t, 3407, s, x0, dx, w[0], n), tail2(gJ, t, 1823, s, x0, dx, w[1], n), tail2(gK, t, 859, s, x0, dx, w[2], n), tail2(gL, t, 331, s, x0, dx, w[3], n)};
    house(a, b, 0, n);
    gA.put(t, b[0], n); gB.put(t, b[1], n); gC.put(t, b[2], n); gD.put(t, b[3], n);
    const f2* c[4] = {tail2(gA, t, 4801, s, x0, dx, w[0], n), tail2(gB, t, 2909, s, x0, dx, w[1], n), tail2(gC, t, 1153, s, x0, dx, w[2], n), tail2(gD, t, 461, s, x0, dx, w[3], n)};
    house(c, b, 0, n);
    gE.put(t, b[0], n); gF.put(t, b[1], n); gG.put(t, b[2], n); gH.put(t, b[3], n);
    EACH { zo += (m[j] - zo) * (lc + dl * j); x[j] += zo * (o + dout * j); }
    gx.zi = zi;
    gx.zo = zo;
    if (s[0] != s[1]) { if ((gx.x = x1) >= 1) { s[0] = s[1]; gx.x = 0; } }
    else if (fz1 < .5f && fabsf(sz * r - s[0]) > 1e-3f) s[1] = sz * r;
}

void Fx::width(f2* x) {
    const float w = G[G_width];
    Ramp& r = wid;
    r.to(w, .05f, k);
    if (w == 1.f && fabsf(r.b - 1.f) < 1e-4f) { r.b = 1; return; }
    const float d = r.d(n);
    Fade g(r.a, d);
    EACH2 { const f4 v = ld(x + j), m = (v + cross(v)) * .5f; st(x + j, m + (v - m) * g()); }
}

void Fx::bass(Mono& m, f2* x, f2* lo, float a, float b) {
    const float w = tanf(PI1 * 240.f * k.isr), c1 = 1.f / (1.f + w * (w + 1.f)), c2 = w * c1, c3 = w * c2, p = w / (1.f + w), d = (b - a) / n;
    Keep<Mono> s(m);
    EACH {
        const f2 v = x[j] - s.b, u = s.a * c1 + v * c2, l = s.b + s.a * c2 + v * c3;
        const f4 y = two(l, x[j] - u - l), q = (y - s.c) * p, z = s.c + q;
        const float g = a + d * j;
        s.a = 2.f * u - s.a;
        s.b = 2.f * l - s.b;
        s.c = z + q;
        lo[j] = (lower(z) + swap(lower(z))) * (.5f * g);
        x[j] += (upper(y - z) - x[j]) * g;
    }
}

void Fx::deep(f2* x, bool in) {
    const Bass::Set s = {G[G_bass_note], greater(G[G_bass_range], 20), G[G_bass_growl], G[G_bass_punch], G[G_bass_length], G[G_bass_glide]};
    const Gate& g = gate[F_BASS];
    if (in) { if (open(F_BASS, G[G_bass_mix])) low.feed(x, s, k, n); }
    else if (g.on) low.play(x, s, g.r.a, g.r.b, level.b, k, n);
}

void Fx::limit(f2* x) {
    if (!open(F_LIM, G[G_limiter])) return;
    if (gate[F_LIM].r.a > .99999f && gate[F_LIM].r.b > .99999f) return li.run(x, n, k);
    f2 w[NB];
    memcpy(w, x, sizeof w);
    li.run(w, n, k);
    mix(F_LIM, x, w);
}

void Fx::deck(f2* x, int place) {
    const int want = G[G_tape_pos] > 0;
    if (!place) {
        int on = 0;
        for (int i = F_TAPE; i <= F_LOSS; ++i) on |= gate[i].on;
        if (!on) side = want;
        play = side == want;
    }
    if (place == side) { tape(x); reel(x); wobble(x); genloss(x); chew(x); loss(x); }
}

void Fx::next(f2* x) {
    ga = gb = 1;
    crush(x); reso(x); fold(x); ring(x); shape(x); drive(x); fuzz(x); glitch(x); waves(x); deck(x, 0); octaver(x);
    spectral(x); remap(x); shimmer(x); prism(x); chorus(x); vibe(x); dimension(x); ott(x); filter(x); haas(x);
    deep(x, true);
    level.to(G[G_master], .1f, k);
    gain(x, level.a, level.d(n), n);
    zero(dly);
    spiral(x); halo(x); delay(x);
    const int s = (int)G[G_rev_sel];
    const float m = G[G_rev_mix];
    plate(x, s == 0 ? m : 0); bib(x, s == 1 ? m : 0); city(x, s == 2 ? m : 0); galactic(x, s == 3 ? m : 0);
    deck(x, 1); maxi(x);
    f2 lo[NB];
    const bool mono = open(F_MONO, G[G_monobass_mix]);
    if (mono) bass(mo[0], x, lo, gate[F_MONO].r.a, gate[F_MONO].r.b);
    rotate(x); width(x);
    if (mono) EACH x[j] += lo[j];
    deep(x, false);
    limit(x);
    t += n;
}
