#pragma once
#include "transform.h"

template <int N> struct Remap {
    static const int M = N / 4, H = N / 4, B = N * 3 / 16, K = 48, W = 6, E = 9;
    struct Set { float stretch, center; };
    struct Part { float u, v, o, th, d; int age, gap, oct, lo, hi; bool snap; };
    struct Mem {
        f2 in[N], out[N];
        float p[B + 16], was[B + 16];
        f4 a[2][M], b[2][M];
        f4 cut[K][4][6];
    };
    f4 raw[K / 4], in[K / 4], to[K / 4];
    Part pt[K];
    float hz, lvl;

    void setup(float sr) { hz = sr / N; fresh(); }
    void fresh() {
        memset(pt, 0, sizeof pt);
        for (auto& r : raw) r = all(-99);
        lvl = 1;
    }
    void load(Mem& m, const f4* win, uint32_t end) {
        for (int j = 0; j < M; ++j) {
            const float* p = (const float*)(m.in + ((end + 4 * j) & (N - 1)));
            const f4 a = ld(p), b = ld(p + 4);
            m.a[0][j] = even(a, b) * win[j];
            m.a[1][j] = odd(a, b) * win[j];
        }
    }

    int scan(Mem& m, int* pk, int* edge, float* freq) {
        const float *R = (float*)m.a[0], *I = (float*)m.a[1];
        float* p = m.p + 8;
        memcpy(m.was, m.p, sizeof m.p);
        f4 top = all(0);
        for (int k = 0; k < B; k += 4) {
            const f4 a = ld(R + k), b = ld(I + k), c = k ? rev(ld(R + N - k - 3)) : (f4){0, R[N - 1], R[N - 2], R[N - 3]}, d = k ? rev(ld(I + N - k - 3)) : (f4){0, I[N - 1], I[N - 2], I[N - 3]};
            const f4 e = a * a + b * b + c * c + d * d;
            st(p + k, e);
            top = vmax(top, e);
        }
        p[0] = 0;
        const float hi = greater(greater(top[0], top[1]), greater(top[2], top[3])), low = greater(hi * 1e-6f, 1e-5f);
        const f4 lo = all(low);
        int id[B / 2], n = 0, h[48] = {0};
        const auto steps = [&](float x) { union { float f; int32_t i; } a = {hi}, b = {x}; return (a.i - b.i) >> 22; };
        for (int k = 4; k < B - 8; k += 4) {
            const f4 x = ld(p + k);
            const i4 t = (i4)(x > lo) & (i4)(x > ld(p + k - 1)) & (i4)(x >= ld(p + k + 1)) & (i4)(x > ld(p + k - 2)) & (i4)(x > ld(p + k + 2));
            if (any(t)) for (int j = 0; j < 4; ++j) if (t[j]) {
                const float* q = p + k + j;
                const f4 s = ld(q - 8) + ld(q - 4) + ld(q) + ld(q + 4);
                if (*q * 22.f > s[0] + s[1] + s[2] + s[3]) { id[n++] = k + j; h[steps(*q)]++; }
            }
        }
        int last = 0, c = 0, np = 0;
        while (last < 48 && c + h[last] <= K) c += h[last++];
        for (int i = 0; i < n; ++i) if (steps(p[id[i]]) < last) pk[np++] = id[i];
        for (int i = 0; i + 1 < np; ++i) {
            int z = pk[i];
            for (int k = z + 1; k < pk[i + 1]; ++k) if (p[k] < p[z]) z = k;
            edge[i] = z;
        }
        for (int i = 0; i < np; i += 4) {
            f4 a = all(1), b = a, c = a, x = a;
            for (int j = 0; j < 4 && i + j < np; ++j) { const int k = pk[i + j]; a[j] = p[k - 1]; b[j] = p[k]; c[j] = p[k + 1]; x[j] = k; }
            a = log2v(a); b = log2v(b); c = log2v(c);
            st(freq + i, log2v((x + clip(.5f * (a - c) / (a - 2.f * b + c - 1e-6f), .5f)) * hz));
        }
        return np;
    }

    void follow(Mem& m) {
        int pk[K], edge[K];
        float freq[K + 4];
        const int np = scan(m, pk, edge, freq);
        const float *p = m.p + 8, *was = m.was + 8;
        float* r = (float*)raw;
        for (Part& w : pt) w.gap++;
        for (int i = 0; i < np; ++i) {
            const int k = pk[i];
            const float u = freq[i];
            int at = -1;
            float best = greater(1.9f / k, .03f);
            for (int j = 0; j < K; j += 4) {
                const f4 e = ab(raw[j / 4] - u);
                if (any((i4)(e < best))) for (int q = 0; q < 4; ++q) if (e[q] < best && pt[j + q].gap) best = e[q], at = j + q;
            }
            if (at >= 0 && i + 1 < np && freq[i + 1] - r[at] < best && r[at] > u) at = -1;
            if (at < 0) {
                int old = 1;
                for (int j = 0; j < K; ++j) if (r[j] < 0) { at = j; break; } else if (pt[j].gap > old) old = pt[j].gap, at = j;
                if (at < 0) continue;
                const bool hit = p[k] > 10.f * greater(was[k], greater(was[k - 1], was[k + 1]));
                pt[at] = {u, 0, 0, 0, 0, hit ? 0 : 3, 0, 0, 0, 0, !hit};
            }
            Part& w = pt[at];
            const float jump = fabsf(u - w.u);
            w.u = w.age < 4 || jump > .06f ? u : w.u + (u - w.u) * (.12f + jump * 10.f);
            w.gap = 0;
            w.age++;
            w.lo = i ? imax(k - W, edge[i - 1] + 1) : imax(k - W, 1);
            w.hi = i + 1 < np ? imin(k + W, edge[i]) : k + W;
            r[at] = u;
        }
        for (int i = 0; i < K; ++i) {
            Part& w = pt[i];
            if (r[i] < 0 || !w.gap) continue;
            if (w.gap > 14) { r[i] = -99; continue; }
            if (w.gap >= E) continue;
            const float x = exp2f(r[i]) / hz;
            const int k = (int)(x + .5f);
            w.lo = imax(k - 2, 1);
            w.hi = k + 2;
            for (int j = 0; j < K; ++j) {
                Part& y = pt[j];
                if (j == i || r[j] < 0 || !(y.gap == 0 || (y.gap < E && j < i)) || y.hi < w.lo || y.lo > w.hi) continue;
                const int c = (int)((x + exp2f(r[j]) / hz) * .5f);
                if (r[j] > r[i]) { w.hi = imin(w.hi, c); y.lo = imax(y.lo, w.hi + 1); }
                else { w.lo = imax(w.lo, c + 1); y.hi = imin(y.hi, w.lo - 1); }
            }
        }
    }
    static int imax(int a, int b) { return a > b ? a : b; }
    static int imin(int a, int b) { return a < b ? a : b; }

    void aim(const Set& c) {
        const float *r = (float*)raw;
        float *a = (float*)in, *b = (float*)to;
        for (int i = 0; i < K; ++i) {
            Part& w = pt[i];
            if (r[i] < 0) continue;
            float e = 0;
            if (w.age >= 3 && c.stretch != 1.f) {
                const float q = w.u + (w.u - c.center) * (c.stretch - 1.f), lo = lesser(6.4f, w.u), hi = greater(13.2f, w.u);
                while (q + w.oct < lo - .1f) w.oct++;
                while (q + w.oct > hi + .1f) w.oct--;
                if (w.oct > 0 && q + w.oct > lo + 1.3f) w.oct--;
                if (w.oct < 0 && q + w.oct < hi - 1.3f) w.oct++;
                e = q + w.oct - w.u;
            } else w.oct = 0;
            if (w.snap) w.v = w.o = e, w.snap = false;
            w.v += (e - w.v) * .8f;
            w.o += (w.v - w.o) * .8f;
            if (fabsf(w.o - e) + fabsf(w.v - e) < 1e-5f) w.v = w.o = e;
            a[i] = w.u;
            b[i] = w.u + w.o;
        }
    }
    static f4 heavy(f4 f) { const f4 q = f * f; return q / (q + 1500.f) * (1.f + 1.5f * q / (q + 3e6f)); }

    void move(Mem& m) {
        float *R = (float*)m.a[0], *I = (float*)m.a[1];
        const float *r = (float*)raw, *p = m.p + 8;
        float dv[K], gn[K], pa = 1e-9f, pb = 1e-9f;
        int live[K], nl = 0;
        for (int i = 0; i < K; i += 4) {
            const f4 f0 = exp2v(in[i / 4]), f1 = exp2v(to[i / 4]), g = exp2v(-vmax(all(-.4f), vmin(all(6), to[i / 4] - in[i / 4]))), h0 = heavy(f0), h1 = heavy(f1) * g * g, d = (f1 - f0) / hz;
            for (int j = 0; j < 4; ++j) {
                const Part& w = pt[i + j];
                if (r[i + j] < 0 || w.gap >= E || w.hi < w.lo) continue;
                float e = 0;
                for (int k = w.lo; k <= w.hi; ++k) e = greater(e, p[k]);
                pa += e * h0[j];
                pb += e * h1[j];
                dv[i + j] = w.o ? d[j] : 0;
                gn[i + j] = w.o ? g[j] : 1;
                live[nl++] = i + j;
            }
        }
        lvl += (clip(sqrtf(pa / pb), .25f, 3.f) - lvl) * .3f;
        int nm = 0;
        for (int q = 0; q < nl; ++q) {
            const int i = live[q];
            Part& w = pt[i];
            w.th += (w.d + dv[i]) * (.5f * H / N);
            w.th -= floorf(w.th + .5f);
            w.d = dv[i];
            if (dv[i] == 0) {
                w.th = fabsf(w.th) < 1e-4f ? 0 : w.th * .8f;
                if (w.th == 0) continue;
            }
            float* c = (float*)m.cut[i];
            memset(c, 0, sizeof m.cut[i]);
            for (int k = w.lo; k <= w.hi; ++k) {
                float* o = c + 4 + k - w.lo;
                o[0] = R[k]; o[24] = I[k]; o[48] = R[N - k]; o[72] = I[N - k];
                R[k] = I[k] = R[N - k] = I[N - k] = 0;
            }
            live[nm++] = i;
        }
        for (int q = 0; q < nm; ++q) {
            const int i = live[q];
            const Part& w = pt[i];
            const float fl = floorf(dv[i]), d = dv[i] - fl, e = 1.f - d, s = 2.f - d, t = 1.f + d;
            const int z = (int)fl;
            const float g = gn[i] * (1.f + (lvl - 1.f) * lesser(1, fabsf(w.o) * 12.f)) * (z & 1 ? -1 : 1), cs = cosf(TAU * w.th) * g, sn = sinf(TAU * w.th) * g;
            const float t0 = d * e * s / 6.f, t1 = t * e * s * .5f, t2 = -t * d * s * .5f, t3 = t * d * e / 6.f;
            const float* c = (float*)m.cut[i];
            const int len = w.hi - w.lo + 4, at = w.lo + z - 1;
            for (int j = 0; j < len; j += 4) {
                const auto fir = [&](const float* x) { return ld(x + j + 4) * t0 + ld(x + j + 3) * t1 + ld(x + j + 2) * t2 + ld(x + j + 1) * t3; };
                const f4 a = fir(c), b = fir(c + 24), x = fir(c + 48), y = fir(c + 72);
                const f4 ar = a * cs - b * sn, ai = a * sn + b * cs, xr = x * cs + y * sn, xi = y * cs - x * sn;
                const int k = at + j;
                if (k < 1 || k + 4 > N / 2) {
                    for (int v = 0; v < 4; ++v) if (k + v > 0 && k + v < N / 2) { R[k + v] += ar[v]; I[k + v] += ai[v]; R[N - k - v] += xr[v]; I[N - k - v] += xi[v]; }
                    continue;
                }
                st(R + k, ld(R + k) + ar);
                st(I + k, ld(I + k) + ai);
                st(R + N - k - 3, ld(R + N - k - 3) + rev(xr));
                st(I + N - k - 3, ld(I + N - k - 3) + rev(xi));
            }
        }
    }

    void add(Mem& m, const f4* win, uint32_t from) {
        const float s = 1.f / (N * 1.5f);
        for (int j = 0; j < M; ++j) {
            float* p = (float*)(m.out + ((from + 4 * j) & (N - 1)));
            const f4 w = win[j] * s, a = m.a[0][j] * w, b = m.a[1][j] * w;
            st(p, ld(p) + zlo(a, b));
            st(p + 4, ld(p + 4) + zhi(a, b));
        }
    }
    void work(Mem& m, const Fft<N>& f, const f4* win, int s, uint32_t now, const Set& c) {
        f4 (*p)[M] = s & 1 ? m.b : m.a, (*q)[M] = s & 1 ? m.a : m.b;
        if (s == 0) load(m, win, now);
        if (s < 5) f.pass(s, p[0], p[1], q[0], q[1]);
        else if (s == 5) f.last(p[0], p[1], q[0], q[1]);
        else if (s == 6) follow(m);
        else if (s == 7) aim(c);
        else if (s == 8) move(m);
        else if (s < 10) return;
        else if (s < 15) f.pass(s - 10, p[1], p[0], q[1], q[0]);
        else { f.last(p[1], p[0], q[1], q[0]); add(m, win, now); }
    }
    void run(Mem& m, const Fft<N>& f, const f4* win, uint32_t t, const f2* x, f2* w, const Set& c, int n) {
        const int o = t & (N - 1), h = t & (H - 1);
        memcpy(m.in + o, x, n * 8);
        memcpy(w, m.out + o, n * 8);
        memset(m.out + o, 0, n * 8);
        for (int s = h * 16 / H; s < (h + n) * 16 / H; ++s) work(m, f, win, s, t + n, c);
    }
};
