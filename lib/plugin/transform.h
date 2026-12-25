#pragma once
#include "dsp.h"

struct Waves {
    typedef Line2<131072> Mem;
    struct Tap { uint32_t p; float f, d, g; };
    struct Bit { uint32_t s; int l; };
    struct Set { float size, repeat, shuffle, flip, pitch, skip, melt, grit; const float* r; };
    Tap a, b;
    Bit was[64];
    uint32_t s, from, lz;
    float fw, fd, z1, z2, low, fa, sl;
    int seen, lo, hi, left, per, loops, on;
    bool loop, up, init, snap;

    static f2 rd(const Mem& l, const Tap& t, int j) {
        const float x = t.f + t.d * j;
        const int i = (int)(x + 65536.f) - 65536;
        const uint32_t p = t.p + i;
        return cubic(x - i, *l.get(p, 1), *l.get(p, 0), *l.get(p + 1, 0), *l.get(p + 2, 0));
    }
    static void step(Tap& t, int m) {
        const float x = t.f + t.d * m;
        const int i = (int)(x + 65536.f) - 65536;
        t.p += i;
        t.f = x - i;
    }
    static float differ(const Mem& l, uint32_t a, uint32_t b) {
        f2 d = dup(0), e = dup(1e-6f);
        for (int m = 2; m <= 64; m += 2) {
            const f2 u = *l.get(a, m), v = *l.get(b, m);
            d += ab(u - v);
            e += ab(u) + ab(v);
        }
        return sum(d) / sum(e);
    }
    void jump(uint32_t p, float d, float g, float f) { a = b; b = {p, 0, d, g}; fw = 0; fd = 1.f / greater(f, 4); }
    void fresh(uint32_t now, const Set& c, Rnd& rng, const Clk& k) {
        const float l = k.sr * .002f * powf(125.f, c.size) * exp2f(rng.b() * c.grit);
        lo = (int)(l * .65f);
        hi = (int)(l * 1.6f) + 8;
        s = now - lz < (uint32_t)hi ? lz : now;
        low = 9;
        loop = false;
    }
    void render(const Mem& l, f2* w, int m) {
        int j = 0;
        if (fw < 1.f) {
            const int e = sc_min(m, (int)((1.f - fw) / fd) + 1);
            for (; j < e; ++j) {
                const float u = lesser(fw + fd * j, 1), v = u * u * (3.f - 2.f * u);
                const f2 p = rd(l, a, j) * a.g, q = rd(l, b, j) * b.g;
                w[j] = p + (q - p) * v;
            }
            fw += fd * e;
            step(a, e);
        }
        if (b.g == 0) for (; j < m; ++j) w[j] = dup(0);
        else if (b.d == 1.f && b.f == 0) for (; j < m; ++j) w[j] = *l.get(b.p + j, 0);
        else for (; j < m; ++j) w[j] = rd(l, b, j);
        step(b, m);
    }
    void roll(const Mem& l, uint32_t now, uint32_t cut, const Set& c, Rnd& rng, const Clk& k) {
        Bit p = {s, (int)(cut - s)};
        const int len = p.l;
        was[seen++ & 63] = p;
        const bool sh = rng.u() < c.shuffle, fl = rng.u() < c.flip, pt = rng.u() < c.pitch, sk = rng.u() < c.skip;
        int n = rng.i(1, (int)(c.repeat + .5f));
        if (n < 2 && (sh || fl || pt || sk)) n = 2;
        if (n < 2) { fresh(now, c, rng, k); return; }
        if (sh) {
            const Bit q = was[rng.i(0, sc_min(seen, 64) - 1)];
            if (now - q.s < (uint32_t)(131072 - 2.f * k.sr)) p = q;
        }
        const float r = pt ? c.r[rng.i(0, 3)] : 1.f, d = fl ? -r : r;
        const int late = p.s == s && !fl && !pt ? (int)(now - cut) % p.l : 0;
        from = fl ? p.s + p.l : p.s;
        per = sc_max(8, (int)(p.l / r + .5f));
        loops = sc_max(1, (int)(lesser((n - 1.f) * len, k.sr) / per + .5f));
        loop = true;
        left = per - late;
        jump(from + late, d, sk ? 0 : 1.f, lesser(fade(c), left * .8f));
    }
    float fade(const Set& c) const { return greater(c.melt * .5f * per, lesser(8.f + 48.f * (1.f - c.grit), per * .3f)); }
    void run(Mem& l, uint32_t t, const f2* x, f2* w, const Set& c, Rnd& rng, const Clk& k, int n) {
        l.put(t, x, n);
        f2 e = dup(1e-12f);
        EACH e += x[j] * x[j];
        const float lv = sqrtf(sum(e) / n);
        fa = lv > fa ? lv : fa + (lv - fa) * (1.f - expf(-115.f * k.dt));
        sl += (fa - sl) * (1.f - expf(-27.6f * k.dt));
        on += n;
        const bool hit = fa > sl * 1.7f && fa > 1e-4f && on > .06f * k.sr;
        if (!init) { init = true; b = {t, 0, 1, 1}; fw = 1; fresh(t, c, rng, k); }
        if (hit) {
            on = 0;
            if (loop) {
                snap = true;
                loops = 1;
                left = fw < 1.f ? 64 : 1;
                if (fw < 1.f) fd = greater(fd, (1.f - fw) * .015625f);
            } else fresh(t, c, rng, k);
        }
        const float q = 1.f - expf(-TAU * clip(k.sr * 6.f / (hi + 1), 120, 6000) * k.isr);
        int z[NB], nz = 0, zi = 0, zl = 0;
        EACH {
            z1 += q * (sum(x[j]) - z1);
            z2 += q * (z1 - z2);
            const bool h = z2 > 0;
            if (h && !up) z[nz++] = j;
            up = h;
        }
        for (int o = 0; o < n;) {
            int m = n - o;
            uint32_t cut = 0;
            bool done = false;
            if (loop) m = sc_min(m, left);
            else if (fw < 1.f) m = sc_min(m, (int)((1.f - fw) / fd) + 1);
            else {
                for (; zi < nz && !done; ++zi) {
                    const uint32_t p = t + z[zi];
                    const int d = (int)(p - s);
                    if (z[zi] < o || d < lo) continue;
                    if (d >= hi) break;
                    const float v = (float)(d - lo) / (hi - lo), u = differ(l, s, p);
                    if (u < low) { low = u; from = p; }
                    if (u < .1f + .8f * v * v + c.grit * c.grit) { cut = p; m = z[zi] - o; done = true; }
                }
                const int r = hi - (int)(t + o - s);
                if (!done && r <= m) { m = sc_max(r, 0); cut = low < 9 ? from : t + o + m; done = true; }
            }
            if (m > 0) render(l, w + o, m);
            o += m;
            for (; zl < nz && z[zl] <= o; ++zl) lz = t + z[zl];
            if (done) roll(l, t + o, cut, c, rng, k);
            else if (loop && (left -= m) <= 0) {
                if (--loops > 0) { left = per; jump(from, b.d, b.g, fade(c)); }
                else { jump(t + o, 1, 1, snap ? 64 : fade(c)); snap = false; fresh(t + o, c, rng, k); }
            }
        }
    }
};

INL f4 rs1(f4 x) { const f4 y = (f4)(0x5f1ffff9 - ((i4)x >> 1)); return y * (.703952253f * (2.38924456f - x * y * y)); }
INL f4 rsq(f4 x) { const f4 y = rs1(x); return y * (1.5f - .5f * x * y * y); }
INL bool any(i4 m) { typedef long long l2 __attribute__((vector_size(16))); const l2 v = (l2)m; return (v[0] | v[1]) != 0; }
INL f4 rev(f4 v) { return __builtin_shuffle(v, (i4){3, 2, 1, 0}); }
INL f4 pick(i4 m, f4 a, f4 b) { return (f4)((m & (i4)a) | (~m & (i4)b)); }
INL f4 all(float v) { return (f4){v, v, v, v}; }

template <int N> struct Fft {
    static const int M = N / 4;
    f4 w[N / 16][6];
    float c1[M], s1[M];
    void init() {
        for (int j = 0; j < M; ++j) { c1[j] = cosf(TAU * j / M); s1[j] = -sinf(TAU * j / M); }
        for (int q = 0; q < M; q += 4) for (int r = 1; r < 4; ++r) for (int i = 0; i < 4; ++i) {
            const float a = TAU * r * (q + i) / N;
            w[q / 4][r * 2 - 2][i] = cosf(a);
            w[q / 4][r * 2 - 1][i] = -sinf(a);
        }
    }
    void pass(int i, const f4* xr, const f4* xi, f4* yr, f4* yi) const {
        const int s = 1 << (2 * i), m = M / s / 4;
        for (int q = 0; q < s; ++q) {
            const f4 a = xr[q], b = xr[q + s * m], c = xr[q + 2 * s * m], d = xr[q + 3 * s * m], e = xi[q], f = xi[q + s * m], g = xi[q + 2 * s * m], h = xi[q + 3 * s * m];
            const f4 pr = a + c, pi = e + g, mr = a - c, mi = e - g, qr = b + d, qi = f + h, nr = b - d, ni = f - h;
            yr[q] = pr + qr; yi[q] = pi + qi;
            yr[q + s] = mr + ni; yi[q + s] = mi - nr;
            yr[q + 2 * s] = pr - qr; yi[q + 2 * s] = pi - qi;
            yr[q + 3 * s] = mr - ni; yi[q + 3 * s] = mi + nr;
        }
        for (int p = 1; p < m; ++p) {
            const float ur = c1[p * s], ui = s1[p * s], vr = c1[2 * p * s], vi = s1[2 * p * s], tr = c1[3 * p * s], ti = s1[3 * p * s];
            const f4 *ar = xr + s * p, *ai = xi + s * p;
            f4 *br = yr + s * 4 * p, *bi = yi + s * 4 * p;
            for (int q = 0; q < s; ++q) {
                const f4 a = ar[q], b = ar[q + s * m], c = ar[q + 2 * s * m], d = ar[q + 3 * s * m], e = ai[q], f = ai[q + s * m], g = ai[q + 2 * s * m], h = ai[q + 3 * s * m];
                const f4 pr = a + c, pi = e + g, mr = a - c, mi = e - g, qr = b + d, qi = f + h, nr = b - d, ni = f - h;
                const f4 xr1 = mr + ni, xi1 = mi - nr, xr2 = pr - qr, xi2 = pi - qi, xr3 = mr - ni, xi3 = mi + nr;
                br[q] = pr + qr; bi[q] = pi + qi;
                br[q + s] = xr1 * ur - xi1 * ui; bi[q + s] = xr1 * ui + xi1 * ur;
                br[q + 2 * s] = xr2 * vr - xi2 * vi; bi[q + 2 * s] = xr2 * vi + xi2 * vr;
                br[q + 3 * s] = xr3 * tr - xi3 * ti; bi[q + 3 * s] = xr3 * ti + xi3 * tr;
            }
        }
    }
    __attribute__((always_inline)) static inline void flip(const f4* x, f4& a, f4& b, f4& c, f4& d) {
        const f4 p = __builtin_shuffle(x[0], x[1], (i4){0, 4, 2, 6}), q = __builtin_shuffle(x[0], x[1], (i4){1, 5, 3, 7}), r = __builtin_shuffle(x[2], x[3], (i4){0, 4, 2, 6}), s = __builtin_shuffle(x[2], x[3], (i4){1, 5, 3, 7});
        a = __builtin_shuffle(p, r, (i4){0, 1, 4, 5}); b = __builtin_shuffle(q, s, (i4){0, 1, 4, 5}); c = __builtin_shuffle(p, r, (i4){2, 3, 6, 7}); d = __builtin_shuffle(q, s, (i4){2, 3, 6, 7});
    }
    void last(const f4* xr, const f4* xi, f4* yr, f4* yi) const {
        const int m = M / 4;
        for (int q = 0; q < m; ++q) {
            f4 a, b, c, d, e, f, g, h;
            flip(xr + 4 * q, a, b, c, d);
            flip(xi + 4 * q, e, f, g, h);
            const f4* t = w[q];
            const f4 b1 = b * t[0] - f * t[1], f1 = b * t[1] + f * t[0], c1 = c * t[2] - g * t[3], g1 = c * t[3] + g * t[2], d1 = d * t[4] - h * t[5], h1 = d * t[5] + h * t[4];
            const f4 pr = a + c1, pi = e + g1, mr = a - c1, mi = e - g1, qr = b1 + d1, qi = f1 + h1, nr = b1 - d1, ni = f1 - h1;
            yr[q] = pr + qr; yi[q] = pi + qi;
            yr[q + m] = mr + ni; yi[q + m] = mi - nr;
            yr[q + 2 * m] = pr - qr; yi[q + 2 * m] = pi - qi;
            yr[q + 3 * m] = mr - ni; yi[q + 3 * m] = mi + nr;
        }
    }
};

template <int N, int F> struct Spectral {
    static const int M = N / 4, H = N / 4, B = N * 91 / 1024;
    struct Set { float blur, thin, scatter; bool freeze; };
    struct Mem {
        f4 hist[F][B][4];
        f2 in[N], out[N];
        f4 a[2][M], b[2][M], pw[B + 2], y[B][4], was[B][4], rot[2][B + 2], g[B];
        i4 loud[B];
        f4 win[M];
        Fft<N> f;
    };
    float du[96][2], mk, ph;
    int fr, bands, edge[97];
    bool ice;

    void setup(Mem& m, Rnd& rng) {
        mk = 1;
        m.f.init();
        for (int j = 0; j < N; ++j) ((float*)m.win)[j] = .5f - .5f * cosf(TAU * j / N);
        for (float e = 0; e < B && bands < 96; e += greater(1, e * .12f)) edge[bands++] = (int)e;
        edge[bands] = B;
        for (int i = 0; i < bands; ++i) toss(i, rng);
    }
    void fresh() { fr = 0; mk = 1; ice = false; }
    void toss(int i, Rnd& rng) { du[i][0] = rng.u(); du[i][1] = clip(du[i][0] + rng.b() * .15f, 0, 1); }
    void load(Mem& m, uint32_t end) {
        for (int j = 0; j < M; ++j) {
            const float* p = (const float*)(m.in + ((end + 4 * j) & (N - 1)));
            const f4 a = ld(p), b = ld(p + 4);
            m.a[0][j] = __builtin_shuffle(a, b, (i4){0, 2, 4, 6}) * m.win[j];
            m.a[1][j] = __builtin_shuffle(a, b, (i4){1, 3, 5, 7}) * m.win[j];
        }
    }
    void unpack(Mem& m, const Set& c, Rnd& rng) {
        const float *R = (float*)m.a[0], *I = (float*)m.a[1];
        fr = (fr + 1) % F;
        f4 (*h)[4] = m.hist[fr];
        for (int b = 0; b < B; ++b) {
            const int k = 4 * b;
            const f4 zr = ld(R + k), zi = ld(I + k);
            const f4 mr = b ? rev(ld(R + N - k - 3)) : (f4){0, R[N - 1], R[N - 2], R[N - 3]}, mi = b ? rev(ld(I + N - k - 3)) : (f4){0, I[N - 1], I[N - 2], I[N - 3]};
            h[b][0] = zr + mr; h[b][1] = zi - mi; h[b][2] = zi + mi; h[b][3] = mr - zr;
        }
        for (int i = 0; i < 4; ++i) h[0][i][0] = 0;
        if (c.scatter <= 0) { memcpy(m.b, h, sizeof m.hist[0]); return; }
        if (rng.u() < .3f) toss(rng.i(0, bands - 1), rng);
        f4 (*v)[4] = (f4 (*)[4])m.b;
        for (int i = 0; i < bands; ++i) for (int s = 0; s < 2; ++s) {
            const int d = (int)(du[i][s] * sqrtf(du[i][s]) * c.scatter * (F - 1) + .5f);
            const f4 (*q)[4] = m.hist[(fr + F - d) % F];
            for (int b = edge[i]; b < edge[i + 1]; ++b) { v[b][2 * s] = q[b][2 * s]; v[b][2 * s + 1] = q[b][2 * s + 1]; }
        }
    }
    void thin(Mem& m, const Set& c) {
        if (c.freeze) return;
        if (c.thin <= 0) { for (int b = 0; b < B; ++b) m.g[b] = all(1); mk = 1; return; }
        const f4 (*x)[4] = (const f4 (*)[4])m.b;
        f4 t[B + 2];
        float *p = (float*)(m.pw + 1), *q = (float*)(t + 1);
        int pk[B * 2], np = 0;
        float v[B * 2];
        for (int b = 0; b < B; ++b) st(p + 4 * b, (x[b][0] * x[b][0] + x[b][1] * x[b][1] + x[b][2] * x[b][2] + x[b][3] * x[b][3]) * (4.f * b + (f4){1, 2, 3, 4}) * (1.f + m.g[b]));
        for (int k = 0; k < 4 * B; k += 4) {
            const f4 c = ld(p + k);
            const i4 h = (i4)(c > ld(p + k - 1)) & (i4)(c >= ld(p + k + 1)) & (i4)(c > ld(p + k - 2)) & (i4)(c >= ld(p + k + 2));
            if (any(h)) for (int i = 0; i < 4; ++i) if (h[i]) { v[np] = c[i]; pk[np++] = k + i; }
        }
        const int want = sc_max(1, (int)(180.f * powf(.006f, c.thin) + .5f));
        float th = 0;
        if (np > want) {
            const int w = np - want;
            for (int lo = 0, hi = np - 1; lo < hi;) {
                const float s = v[(lo + hi) >> 1];
                int i = lo, j = hi;
                while (i <= j) {
                    while (v[i] < s) ++i;
                    while (v[j] > s) --j;
                    if (i <= j) { const float z = v[i]; v[i++] = v[j]; v[j--] = z; }
                }
                if (w <= j) hi = j; else if (w >= i) lo = i; else break;
            }
            th = v[w];
        }
        const float fl = powf(greater(1.f - c.thin * 3.f, 0), 2);
        for (int b = 1; b <= B; ++b) t[b] = all(fl);
        for (int i = 0; i < np; ++i) if (p[pk[i]] >= th) for (int d = -2; d <= 2; ++d) q[pk[i] + d] = 1;
        f4 e0 = all(1e-20f), e1 = e0;
        for (int b = 0; b < B; ++b) {
            const f4 g = m.g[b], d = t[b + 1] - g, n = g + d * pick(d > 0, all(.7f), all(.4f)), w = x[b][0] * x[b][0] + x[b][1] * x[b][1] + x[b][2] * x[b][2] + x[b][3] * x[b][3];
            m.g[b] = n;
            e0 += w;
            e1 += w * n * n;
        }
        mk += (lesser(powf((e0[0] + e0[1] + e0[2] + e0[3]) / (e1[0] + e1[1] + e1[2] + e1[3]), .35f), 2.5f) - mk) * .2f;
    }
    void track(Mem& m, const Set& c, bool raw) {
        const f4 (*x)[4] = (const f4 (*)[4])m.b;
        const float keep = 1.f - fade(c);
        const f4 tiny = all(1e-20f), kk = all(keep * keep);
        for (int b = 0; b < B; ++b) {
            f4 *y = m.y[b], *w = m.was[b];
            const f4 g = m.g[b] * mk, x0 = x[b][0] * g, x1 = x[b][1] * g, x2 = x[b][2] * g, x3 = x[b][3] * g;
            if (raw) { w[0] = x0; w[1] = x1; w[2] = x2; w[3] = x3; continue; }
            const f4 cr = x0 * w[0] + x1 * w[1] + x2 * w[2] + x3 * w[3], ci = x1 * w[0] - x0 * w[1] + x3 * w[2] - x2 * w[3];
            const f4 px = x0 * x0 + x1 * x1 + x2 * x2 + x3 * x3, py = (y[0] * y[0] + y[1] * y[1] + y[2] * y[2] + y[3] * y[3]) * kk, pc = cr * cr + ci * ci;
            const i4 loud = (i4)(px > py), good = loud & (i4)(pc > tiny);
            const f4 q = rsq(pc + tiny);
            m.loud[b] = loud;
            m.rot[0][b + 1] = pick(good, cr * q, m.rot[0][b + 1]);
            m.rot[1][b + 1] = pick(good, ci * q, m.rot[1][b + 1]);
            w[0] = x0; w[1] = x1; w[2] = x2; w[3] = x3;
            m.pw[b + 1] = vmax(px, py);
        }
    }
    static float fade(const Set& c) { return c.freeze ? 0 : c.blur > 0 ? 1.f - expf(-6.9f * H / 48000.f / (.1f * powf(200.f, c.blur))) : 1.f; }
    __attribute__((always_inline)) static inline void near(const float* p, const float* u, const float* v, int d, f4& a, f4& b, f4& c) {
        const f4 q = ld(p + d);
        const i4 m = (i4)(q > a);
        a = pick(m, q, a);
        b = pick(m, ld(u + d), b);
        c = pick(m, ld(v + d), c);
    }
    void blur(Mem& m, const Set& c, bool raw) {
        float *R = (float*)m.a[0], *I = (float*)m.a[1];
        const float *P = (float*)(m.pw + 1), *U = (float*)(m.rot[0] + 1), *V = (float*)(m.rot[1] + 1);
        const float dn = fade(c), up = c.freeze ? 0 : 1.f - .85f * c.blur, sc = cosf(TAU * .052f), ss = sinf(TAU * .052f);
        ph = fold01(ph + .0039f);
        const f4 one = all(1), z = all(0);
        f4 a = sin1(ph + (f4){0, .013f, .026f, .039f}) * .035f, e = sin1(ph + (f4){.25f, .263f, .276f, .289f}) * .035f;
        memset(m.a, 0, sizeof m.a);
        for (int b = 0; b < B; ++b) {
            f4 *y = m.y[b], *x = m.was[b];
            const int n = 4 * b;
            f4 z0 = x[0], z1 = x[1], z2 = x[2], z3 = x[3];
            if (!raw) {
                const i4 loud = c.freeze ? (i4){0, 0, 0, 0} : m.loud[b];
                f4 p = ld(P + n), rr = ld(U + n), ri = ld(V + n);
                near(P + n, U + n, V + n, -1, p, rr, ri);
                near(P + n, U + n, V + n, 1, p, rr, ri);
                near(P + n, U + n, V + n, -2, p, rr, ri);
                near(P + n, U + n, V + n, 2, p, rr, ri);
                const f4 dl = pick(loud, z, a), dc = one - dl * dl * .5f, na = a * sc + e * ss;
                e = e * sc - a * ss;
                a = na;
                const f4 lr = rr * dc - ri * dl, li = ri * dc + rr * dl, sr = rr * dc + ri * dl, si = ri * dc - rr * dl;
                const f4 k = pick(loud, all(up), all(dn)), y0 = y[0] * lr - y[1] * li, y1 = y[0] * li + y[1] * lr, y2 = y[2] * sr - y[3] * si, y3 = y[2] * si + y[3] * sr;
                z0 = y0 + k * (z0 - y0); z1 = y1 + k * (z1 - y1); z2 = y2 + k * (z2 - y2); z3 = y3 + k * (z3 - y3);
            }
            y[0] = z0; y[1] = z1; y[2] = z2; y[3] = z3;
            st(R + n, z0 - z3);
            st(I + n, z1 + z2);
            const f4 mr = rev(z0 + z3), mi = rev(z2 - z1);
            if (b) { st(R + N - n - 3, mr); st(I + N - n - 3, mi); }
            else { for (int i = 1; i < 4; ++i) { R[N - i] = mr[3 - i]; I[N - i] = mi[3 - i]; } R[0] = I[0] = 0; }
        }
    }
    void add(Mem& m, uint32_t from) {
        const float s = 1.f / (N * 3.f);
        for (int j = 0; j < M; ++j) {
            float* p = (float*)(m.out + ((from + 4 * j) & (N - 1)));
            const f4 w = m.win[j] * s, a = m.a[0][j] * w, b = m.a[1][j] * w;
            st(p, ld(p) + __builtin_shuffle(a, b, (i4){0, 4, 1, 5}));
            st(p + 4, ld(p + 4) + __builtin_shuffle(a, b, (i4){2, 6, 3, 7}));
        }
    }
    void work(Mem& m, int s, uint32_t now, const Set& c, Rnd& rng) {
        f4 (*p)[M] = s & 1 ? m.b : m.a, (*q)[M] = s & 1 ? m.a : m.b;
        const bool raw = c.blur <= 0 && !c.freeze;
        if (s == 0) load(m, now);
        if (s < 5) m.f.pass(s, p[0], p[1], q[0], q[1]);
        else if (s == 5) m.f.last(p[0], p[1], q[0], q[1]);
        else if (s == 6) unpack(m, c, rng);
        else if (s == 7) thin(m, c);
        else if (s == 8) { if (!c.freeze || !ice) track(m, c, raw); ice = c.freeze; }
        else if (s == 9) blur(m, c, raw);
        else if (s < 15) m.f.pass(s - 10, p[1], p[0], q[1], q[0]);
        else { m.f.last(p[1], p[0], q[1], q[0]); add(m, now); }
    }
    void run(Mem& m, uint32_t t, const f2* x, f2* w, const Set& c, Rnd& rng, int n) {
        const int o = t & (N - 1), h = t & (H - 1);
        memcpy(m.in + o, x, n * 8);
        memcpy(w, m.out + o, n * 8);
        memset(m.out + o, 0, n * 8);
        for (int s = h * 16 / H; s < (h + n) * 16 / H; ++s) work(m, s, t + n, c, rng);
    }
};
