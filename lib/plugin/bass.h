#pragma once
#include "dsp.h"

struct Bass {
    enum { LO = 18, HI = 9, L = LO * 4, ALL = L + HI * 4, T1 = 64, T2 = 48 };
    struct Set { float note, range, growl, punch, length, glide; };
    template <int K> struct Bank {
        f4 a[K], b[K], g[K], r[3][K], i[3][K], pr[K], pi[K];
        void set(int j, float f, float bw, float q) {
            const float d = expf(-TAU * bw / q), w = TAU * f / q, e = 1.f - d;
            a[j / 4][j & 3] = d * cosf(w);
            b[j / 4][j & 3] = d * sinf(w);
            g[j / 4][j & 3] = 2.f * e * e * e;
        }
        void step(float x) {
            for (int k = 0; k < K; ++k) {
                f4 u = x * g[k], v = {0, 0, 0, 0};
                for (int s = 0; s < 3; ++s) {
                    const f4 c = r[s][k], d = i[s][k];
                    r[s][k] = u += c * a[k] - d * b[k];
                    i[s][k] = v += c * b[k] + d * a[k];
                }
            }
        }
        void mark() { memcpy(pr, r[2], sizeof pr); memcpy(pi, i[2], sizeof pi); }
        void read(float* p) const { for (int k = 0; k < K; ++k) st(p + 4 * k, r[2][k] * r[2][k] + i[2][k] * i[2][k]); }
        float freq(int j, float q) const {
            const int k = j / 4, h = j & 3;
            const float x = r[2][k][h], y = i[2][k][h], u = pr[k][h], v = pi[k][h];
            return atan2f(y * u - x * v, x * u + y * v) * q / TAU;
        }
    };
    Bank<LO> lo;
    Bank<HI> hi;
    float w1[T1], w2[T2], fc[ALL];
    float b1[T1 + NB], b2[T2 + 16];
    float ls, gs, ws, rs, cf, cs, ca, cr, cg, cm, cz, ck, cp, base, wet, dv, bi, nm, mean;
    float ph, at, to, cand, fast, slow, env, pe, rest, zs, zc, amp, hz, wait;
    int n2, tick;
    bool on, known, armed; 

    void fresh() {
        memset(lo.r, 0, (char*)(&lo + 1) - (char*)lo.r);
        memset(hi.r, 0, (char*)(&hi + 1) - (char*)hi.r);
        memset(b1, 0, (char*)(this + 1) - (char*)b1);
    }
    static void sinc(float* w, int n, float c) {
        float s = 0;
        for (int j = 0; j < n; ++j) { const float t = j - (n - 1) * .5f; s += w[j] = (.54f + .46f * cosf(TAU * t / n)) * sinf(TAU * c * t) / t; }
        for (int j = 0; j < n; ++j) w[j] /= s;
    }
    void setup(double sr) {
        const float q = (float)sr / 8;
        sinc(w1, T1, 2600.f / (float)sr);
        sinc(w2, T2, 520.f / q);
        for (int j = 0; j < ALL; ++j) {
            const float f = fc[j] = j < L ? 32.f * exp2f(j / 24.f) : 256.f * exp2f((j - L) / 12.f);
            if (j < L) lo.set(j, f, 3.f + f * .065f, q / 4); else hi.set(j - L, f, f * .075f, q);
        }
    }
    static float add(f4 v) { return v[0] + v[1] + v[2] + v[3]; }
    static float dot(const float* a, const float* b, int n) {
        f4 s = {0, 0, 0, 0};
        for (int j = 0; j < n; j += 4) s += ld(a + j) * ld(b + j);
        return add(s);
    }
    static float near(float x) { return x - floorf(x + .5f); }

    float listen(float q, float& sure, bool& still) {
        float p[ALL], pf[40], pa[40], top = 0;
        lo.read(p);
        hi.read(p + L);
        int n = 0;
        for (int j = 1; j < ALL - 1; ++j) if (p[j] > top) top = p[j];
        if (top < 1e-10f) return 0;
        for (int j = 1; j < ALL - 1 && n < 40; ++j) {
            if (j == L - 1 || j == L || p[j] < top * .01f || p[j] <= p[j - 1] || p[j] < p[j + 1]) continue;
            const float f = j < L ? lo.freq(j, q / 4) : hi.freq(j - L, q);
            if (fabsf(f / fc[j] - 1.f) > (j < L ? .044f : .08f)) continue;
            const float a = sqrtf(sqrtf(p[j] / top));
            int i = 0;
            while (i < n && fabsf(pf[i] / f - 1.f) > .028f) ++i;
            if (i == n) { pf[n] = f; pa[n++] = a; }
            else if (a > pa[i]) { pf[i] = f; pa[i] = a; }
        }
        static const float dec[10] = {1, .65f, .4225f, .274625f, .178506f, .116029f, .075419f, .049022f, .031864f, .020712f};
        float s[40], best = 0, low = 0, flat = 0;
        for (int i = 0; i < n; ++i) {
            s[i] = 0;
            for (int j = 0; j < n; ++j) {
                const float h = pf[j] / pf[i];
                const int k = (int)(h + .5f);
                if (k > 0 && k < 11 && fabsf(h - k) < .0195f * k) s[i] += pa[j] * dec[k - 1];
            }
            best = greater(best, s[i]);
        }
        still = false;
        for (int i = 0; i < n; ++i) {
            if (s[i] >= best * .55f && (low == 0 || pf[i] < low)) low = pf[i];
            still |= s[i] >= best * .4f && fabsf(near(log2f(pf[i]) - to)) < .04f;
        }
        for (int j = 0; j < ALL; j += 4) { const f4 v = log2v(ld(p + j) / top + 1e-9f); flat -= add(v); }
        sure = clip(flat / ALL * .5f - 2.6f, 0, 1);
        return low;
    }

    void feed(const f2* x, const Set& s, const Clk& k, int n) {
        const float q = k.sr / 8;
        if (!on) { on = true; at = to = 5.4f; ls = -1; }
        if (s.length != ls || s.glide != gs || s.growl != ws || s.range != rs) {
            ls = s.length; gs = s.glide; ws = s.growl; rs = s.range;
            const auto c = [&](float t) { return 1.f - expf(-k.dt / t); };
            cf = c(.03f); cs = c(.12f); ca = c(.004f); cr = c(.02f * exp2f(ls * 6.5f)); cg = c(.008f * exp2f(gs * 6.f)); cm = c(.005f); cz = c(.06f); ck = c(.08f);
            cp = expf(-k.dt / .045f);
            base = log2f(rs);
            const float g = ws;
            const f4 q1 = {0, .125f, .25f, .375f};
            wet = lesser(g * 2.f, 1.f); dv = 1.f + 6.f * g * g; bi = .35f * g; nm = wet * 1.1f / tanhf(dv);
            mean = .125f * add(tanh4(dv * (sin1(q1) + bi)) + tanh4(dv * (sin1(q1 + .5f) + bi)));
        }
        f4 e = {0, 0, 0, 0};
        EACH4 {
            const f4 u = ld(x + j), v = ld(x + j + 2);
            st(b1 + T1 - 8 + j, (even(u, v) + odd(u, v)) * .5f);
            e += u * u + v * v;
        }
        for (int j = 0; j < n; j += 8) {
            const float y = dot(b1 + j, w1, T1);
            const bool last = tick + j + 8 >= 512;
            if (last) hi.mark();
            hi.step(y);
            b2[T2 - 4 + n2] = y;
            if (++n2 < 4) continue;
            n2 = 0;
            if (last) lo.mark();
            lo.step(dot(b2, w2, T2));
            memmove(b2, b2 + 4, (T2 - 4) * 4);
        }
        memmove(b1, b1 + n, (T1 - 8) * 4);
        const float r = sqrtf(add(e) / (2 * n));
        fast = r > fast ? r : fast + (r - fast) * cf;
        slow += (fast - slow) * cs;
        env += (r - env) * (r > env ? ca : cr);
        rest += k.dt;
        if (fast < slow * 1.15f) armed = true;
        if (armed && fast > slow * 1.6f && fast > 1e-3f && rest > .09f) { rest = 0; pe = 1; armed = false; }
        pe *= cp;

        if ((tick += n) >= 512) {
            tick = 0;
            float sure = 0;
            bool still = false;
            const float f = s.note > 0 ? 0 : listen(q, sure, still);
            if (f > 0 && sure > 0) {
                const float c = log2f(f), d = near(c - to);
                if (!known) { known = true; to = c; }
                else if (fabsf(d) < .05f) { to += d * .4f * sure; wait = 0; }
                else {
                    wait = fabsf(near(c - cand)) < .05f ? wait + sure * (still ? .4f : 1.f) : 0;
                    cand = c;
                    if (wait >= 3) { to += d; wait = 0; }
                }
            }
        }
        if (s.note > 0) { to = 4.03136f + (s.note - 1.f) / 12.f; known = false; }
        while (to > base + 1.05f) to -= 1.f;
        while (to < base - .05f) to += 1.f;
        at = env < 3e-4f ? to : at + (to - at) * cg;
    }

    void play(f2* x, const Set& s, float a, float b, float lv, const Clk& k, int n) {
        const float dep = s.punch * pe * pe, f0 = hz, am0 = amp;
        hz = exp2f(at + dep * 1.7f) * (float)k.isr;
        const float d0 = f0 > 0 ? f0 : hz, d1 = (hz - d0) * .5f / n;
        const f4 jv = {0, 1, 2, 3};
        const float v = greater(env / .063f, 1e-6f), A = sqrtf(zs * zs + zc * zc), want = .35f * powf(v, .65f) * lesser(env * 5000.f, 1) * (1.f + .6f * dep), B = A / greater(lv, 1e-4f);
        amp += (greater(want - .5f * B, .35f * want) - amp) * cm;
        float m[NB];
        Fade ga(a * lv * am0, (b * amp - a * am0) * lv / n);
        EACH4 {
            const f4 t = jv + (float)j, y = sin1(ph + t * (d0 + t * d1)), o = y * (1.f - wet) + (tanh4(dv * (y + bi)) - mean) * nm, u = ld(x + j), w = ld(x + j + 2);
            st(m + j, u + w);
            st(x + j, u + zlo(o, o) * ga());
            st(x + j + 2, w + zhi(o, o) * ga());
        }
        f4 S = {0, 0, 0, 0}, C = S;
        for (int j = 0; j < n / 4; j += 4) {
            const f4 t = (jv + (float)j) * 4.f + 1.5f, p = ph + t * (d0 + t * d1), h = ld(m + 4 * j) , h2 = ld(m + 4 * j + 4), h3 = ld(m + 4 * j + 8), h4 = ld(m + 4 * j + 12), g1 = even(h, h2) + odd(h, h2), g2 = even(h3, h4) + odd(h3, h4), y = even(g1, g2) + odd(g1, g2);
            S += y * sin1(p);
            C += y * sin1(p + .25f);
        }
        ph = fold01(ph + n * (d0 + n * d1));
        zs += (add(S) / n - zs) * cz;
        zc += (add(C) / n - zc) * cz;
        if (pe > .15f || fabsf(to - at) > .02f || A < 1e-5f) return;
        const float r = atan2f(zc, zs) * A / (A + .25f * want * lv + 1e-6f) * ck, r2 = 1.f - .5f * r * r, y = zs * r2 + zc * r;
        zc = zc * r2 - zs * r;
        zs = y;
        ph = fold01(ph + r / TAU);
    }
};
