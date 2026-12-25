#pragma once
#include "transform.h"

template <int D, int G, int K> struct Octave {
    static const bool UP = K > 0, TOP = K == 2;
    static const int T = 16 * D, Q = 16, H = TOP ? 40 : Q;
    struct Coef { f4 a, b, c, d, e, p, q, r, s; } cf[G];
    struct State { f4 r1, i1, r2, i2, hr, hi; } st1[G];
    f4 dn[T / 4], up[Q][TOP ? 1 : D / 4];
    float in[T + NB], lo[H + NB / D], li[TOP ? H + NB / D : 1], hb[Q / 2], u1, w1;

    void setup(float sr) {
        const double r = sr / D, pi = 3.14159265358979, gap = (TOP ? 2.05 : UP ? 2.415 : 2.093) / (4 * G), from = TOP ? 2.415 : 0;
        const auto at = [&](double b) { return 480. * exp2f(from + gap * b) - 448.; };
        for (int b = 0; b < 4 * G; ++b) {
            const double x = at(b + 1) - at(b), y = at(b) - at(b - 1), w0 = pi * 2 * x * y / (x + y) / r, a0 = 1 + .70710678 * sin(w0), g = (1 - cos(w0)) / (2 * a0), w = 2 * pi * at(b) / r, k1 = 2 * cos(w0) / a0, k2 = -(1 - .70710678 * sin(w0)) / a0;
            Coef& c = cf[b >> 2];
            const int l = b & 3;
            c.a[l] = TOP ? 2 * g / sin(w) : g; c.b[l] = 2 * g * cos(w); c.c[l] = 2 * g * sin(w); c.d[l] = g * cos(2 * w); c.e[l] = g * sin(2 * w);
            c.p[l] = k1 * cos(w); c.q[l] = k1 * sin(w); c.r[l] = k2 * cos(2 * w); c.s[l] = k2 * sin(2 * w);
        }
        double h[T], t = 0;
        for (int i = 0; i < T; ++i) {
            const double x = i - (T - 1) * .5, w = 2 * pi * (i + .5) / T;
            t += h[i] = sin(pi * x * (TOP ? .92 : .84) / D) / (pi * x) * (.42 - .5 * cos(w) + .08 * cos(2 * w));
        }
        for (int i = 0; i < T; ++i) {
            dn[i >> 2][i & 3] = h[i] / t;
            if (!TOP) up[i / D][(i % D) >> 2][i & 3] = h[i] / t * D;
        }
        for (int j = 0; j < Q / 2; ++j) {
            const double x = 2 * j + 1 - Q, w = pi * x / Q;
            hb[j] = -4 / (pi * x) * (.42 + .5 * cos(w) + .08 * cos(2 * w));
        }
        fresh();
    }
    void fresh() {
        memset(st1, 0, sizeof st1);
        memset(in, 0, sizeof in);
        memset(lo, 0, sizeof lo);
        memset(li, 0, sizeof li);
        u1 = w1 = 0;
        for (State& z : st1) z.hr = all(1);
    }

    void run(const float* x, float* y, int n) {
        const int m = n / D;
        memmove(in, in + n, T * 4);
        memcpy(in + T, x, n * 4);
        memmove(lo, lo + m, H * 4);
        if (TOP) memmove(li, li + m, H * 4);
        for (int i = 0; i < m; ++i) {
            const float* p = in + (i + 1) * D;
            f4 a = all(0), o = a, h = a;
            for (int j = 0; j < T / 4; ++j) a += ld(p + 4 * j) * dn[j];
            const f4 v = all(a[0] + a[1] + a[2] + a[3] + 1e-15f);
            for (int g = 0; g < G; ++g) {
                const Coef& c = cf[g];
                State& z = st1[g];
                const f4 re = z.r2 + c.a * v, im = z.i2;
                z.r2 = z.r1 + c.p * re - c.q * im;
                z.i2 = z.i1 + c.p * im + c.q * re;
                z.r1 = c.r * re - c.s * im;
                z.i1 = c.r * im + c.s * re;
                if (!TOP) { z.r2 += c.b * v; z.i2 += c.c * v; z.r1 += c.d * v; z.i1 += c.e * v; }
                const f4 r2 = re * re, j2 = im * im, e = r2 + j2 + 1e-18f, ia = TOP ? rs1(e) : rsq(e);
                if (UP) {
                    o += (r2 - j2) * ia;
                    if (TOP) h += re * im * ia;
                    continue;
                }
                const f4 c1 = re * ia, s1 = im * ia, u = z.hr + c1 * z.hr + s1 * z.hi + 1e-6f, w = z.hi + s1 * z.hr - c1 * z.hi, m = rsq(u * u + w * w);
                z.hr = u * m;
                z.hi = w * m;
                o += z.hr * e * ia;
            }
            const float u = o[0] + o[1] + o[2] + o[3];
            if (!TOP) { lo[H + i] = u; continue; }
            const float w = h[0] + h[1] + h[2] + h[3];
            lo[H + i] = 2 * (w - w1);
            li[H + i] = (u1 - u) * .5f;
            u1 = u;
            w1 = w;
        }
        if (TOP) {
            for (int i = 0; i < m; i += 4) {
                f4 a = all(0);
                for (int j = 0; j < Q / 2; ++j) a += (ld(li + Q + i - j) - ld(li + i + 1 + j)) * hb[j];
                const f4 b = ld(lo + Q / 2 + i);
                st(y + 2 * i, ld(y + 2 * i) + zlo(b, a));
                st(y + 2 * i + 4, ld(y + 2 * i + 4) + zhi(b, a));
            }
            return;
        }
        for (int i = 0; i < m; ++i) for (int s = 0; s < D / 4; ++s) {
            f4 a = all(0);
            for (int j = 0; j < Q; ++j) a += lo[Q + i - j] * up[j][s];
            st(y + i * D + 4 * s, a);
        }
    }
};

struct Strings {
    static const int S = 5;
    typedef Line2<2048> Wire;
    struct Set { f2 d, g, in; } to[S], at[S];
    f2 lp[S], pre, dc;
    float f[S], decay, tone, damp, a, ei, eo;
    Ramp gn, open;

    static f2 near(f2 a, f2 b, float eps) { const f2 e = b - a; return fabsf(e[0]) + fabsf(e[1]) < eps ? b : a + e * .12f; }
    void tune(const float* q, float dc_, float tn, const Clk& k) {
        const bool every = dc_ != decay || tn != tone;
        decay = dc_;
        tone = tn;
        damp = expf(-TAU * lesser(tn * k.isr, .45f));
        for (int i = 0; i < S; ++i) {
            if (q[i] == f[i] && !every) continue;
            const bool first = f[i] == 0;
            Set& s = to[i];
            f[i] = q[i];
            for (int c = 0; c < 2; ++c) {
                const float r = greater(q[i], 24) * exp2f((c ? 2.5f : -2.5f) * (1.f + .37f * i) / 1200.f), w = TAU * r * k.isr;
                s.d[c] = clip(k.sr / r - atan2f(damp * sinf(w), 1.f - damp * cosf(w)) / w, 8, 2040);
                s.g[c] = powf(10.f, -3.f / (r * dc_ * (1.f - .06f * i)));
                s.in[c] = sqrtf(1.f - s.g[c] * s.g[c]);
            }
            if (first) { at[i] = s; a = damp; }
        }
    }
    void run(Wire* w, uint32_t t, const f2* x, f2* o, int n, const Clk& k) {
        f2 u[NB], y[NB];
        float p = 0, q = 0;
        open.to(1, .05f, k);
        const float o0 = open.a, od = open.d(n), a0 = a, ad = (damp - a) * .12f / n, m = 1.f / n;
        a += ad * n;
        EACH {
            pre += (x[j] - pre) * .045f;
            const f2 v = (x[j] - pre * .75f) * (o0 + od * j);
            u[j] = v * .8f + swap(v) * .2f;
            o[j] = (f2){0, 0};
            p += sum(x[j] * x[j]);
        }
        for (int i = 0; i < S; ++i) {
            const Set s = at[i];
            Set& e = at[i];
            e.d = near(s.d, to[i].d, .002f);
            e.g = near(s.g, to[i].g, 1e-6f);
            e.in = near(s.in, to[i].in, 1e-5f);
            const f2 d = (e.d - s.d) * m, dg = (e.g - s.g) * m, di = (e.in - s.in) * m;
            const float low = lesser(lesser(s.d[0], s.d[1]), lesser(e.d[0], e.d[1])) - 3.f;
            const int c = low >= n ? n : low >= 16 ? 16 : 4;
            f2 z = lp[i], g = s.g, in = s.in;
            float l = a0;
            for (int b = 0; b < n; b += c) {
                Ramp r[2];
                for (int h = 0; h < 2; ++h) { r[h].a = s.d[h] + d[h] * b; r[h].b = s.d[h] + d[h] * (b + c); }
                w[i].template sweep<true>(t + b, r[0], r[1], y, c);
                for (int j = 0; j < c; ++j) {
                    z = y[j] + (z - y[j]) * l;
                    y[j] = u[b + j] * in + z * g + 1e-18f;
                    o[b + j] += z * .85f + swap(z) * .15f;
                    l += ad; g += dg; in += di;
                }
                w[i].put(t + b, y, c);
            }
            lp[i] = z;
        }
        EACH { dc += (o[j] - dc) * .003f; o[j] -= dc; q += sum(o[j] * o[j]); }
        const float c = n * k.isr / (.15f + decay * .35f);
        ei += (p / n - ei) * c;
        eo += (q / n - eo) * c;
        if (gn.b == 0) gn.b = .78f;
        gn.set(clip(sqrtf((ei + 1e-7f) / (eo + 1e-7f)) * .78f, .05f, 2));
        const float g0 = gn.a, dg = gn.d(n);
        EACH o[j] = csoft(o[j] * (.66f * (g0 + dg * j))) * 1.52f;
    }
};
