#pragma once
#include "dirt.h"
#include "remap.h"
#include "tuned.h"

template <class V> INL V soft(V y) {
    const V q = ab(y), m = vmax(q, V{} + .5f);
    return q <= .5f ? y : y * (q - .25f) / (m * m);
}

template <int S> static uint32_t seek(const Line2<S>& l, uint32_t a, uint32_t b, int m, int z) {
    float o[64], q[64 + 136], e = 1e-12f, best = 0;
    uint32_t at = b;
    for (int j = 0; j < 64; ++j) o[j] = sum(*l.get(a + z * j, 0));
    b -= z * m;
    for (int j = 0; j < 72 + m; ++j) q[j] = sum(*l.get(b + z * j, 0));
    for (int j = 0; j < 64; ++j) e += q[j] * q[j];
    for (int c = 0; c < m; c += 8) {
        f4 u = {0, 0, 0, 0}, v = u;
        for (int j = 0; j < 64; ++j) { const f4 h = {o[j], o[j], o[j], o[j]}; u += h * ld(q + c + j); v += h * ld(q + c + j + 4); }
        float s[8];
        st(s, u); st(s + 4, v);
        for (int i = c; i < c + 8 && i < m; ++i) {
            const float x = s[i - c] * fabsf(s[i - c]) / e;
            if (x > best) { best = x; at = b + z * i; }
            e += q[i + 64] * q[i + 64] - q[i] * q[i];
        }
    }
    return at;
}

struct Hits {
    enum { N = 16 };
    uint32_t at[N];
    int left[N], hold;
    float due, past;
    void add(uint32_t t, int times) {
        int z = 0;
        for (int i = 0; i < N; ++i) {
            if (left[i] > 0 && abs((int)(t - at[i])) < 480) { z = i; break; }
            if (left[i] < left[z]) z = i;
        }
        at[z] = t;
        left[z] = times;
    }
    void step(uint32_t t, float d, int n) {
        due = 1e9f;
        past = lesser(past + n, 1e6f);
        for (int i = 0; i < N; ++i) if (left[i] > 0) {
            float u = d - (float)(int)(t - at[i]);
            if (u <= 0) { past = -u; at[i] += (int)d; u += d; if (--left[i] <= 0) continue; }
            due = lesser(due, greater(u, 0));
        }
    }
};

struct Reader {
    double a, b;
    float w, dw;
    template <int S> static void head(const Line2<S>& l, uint32_t t, double& d, float r, float g0, float g1, f2* o, int n) {
        const float s = 1.f - r;
        const int i = (int)(s < 0 ? d + (double)s * (n - 1) : d);
        const f4 v = {0, 1, 2, 3};
        Fade g(g0, (g1 - g0) / n);
        const float f = (float)(d - i);
        EACH4 {
            f4 p, q;
            l.pick(t + j - i, f + s * (v + (float)j), p, q);
            st(o + j, ld(o + j) + p * g());
            st(o + j + 2, ld(o + j + 2) + q * g());
        }
        d += (double)s * n;
    }
    template <int S> void run(const Line2<S>& l, uint32_t t, float d, float r, const Hits& h, f2* o, const Clk& k, int n) {
        const float s = fabsf(1.f - r), win = lesser(.055f * k.sr, d * .3f), due = h.due;
        if (b == 0) { a = b = d; w = 1; }
        const float off = (float)(b - d), gap = off + due, miss = gap - r * due, aim = due * (r - 1.f);
        if (w >= 1.f && (off * (r - 1.f) < -win * s || fabsf(off) > win * 1.5f || (fabsf(miss) > 64.f && (due < 320.f || (miss < 0 && gap < 256.f * r))))) {
            const float to = d + (s < 1e-4f ? 0 : clip(aim, -win, clip(h.past - 420.f, 0, win)));
            a = b;
            b = to;
            if (fabsf(aim) > win) b = t - seek(l, t - (uint32_t)a, t - (uint32_t)to + 256, 128, 4) + (a - (uint32_t)a);
            w = 0;
            dw = n / clip(lesser(win * .8f / greater(s, .01f), lesser(gap / r, due)), 128, 960);
        }
        if (w < 1.f) {
            const float x = w, y = w = lesser(w + dw, 1), p = x * x * (3.f - 2.f * x), q = y * y * (3.f - 2.f * y);
            head(l, t, a, r, 1.f - p, 1.f - q, o, n);
            head(l, t, b, r, p, q, o, n);
        } else head(l, t, b, r, 1, 1, o, n);
    }
};

struct Spiral {
    struct Set { float time, feedback, ratio, glide, span, tone, spin; };
    Reader sh[2];
    Svf p, q;
    Pole lo, dc;
    Ramp pan[2];
    float fast, slow, since, turn, duck;
    int dir;
    Hits hits;
    void run(Line2<131072>& l, uint32_t t, const f2* x, f2* w, const Set& s, const Clk& k, int n) {
        const float d = clip(s.time * k.sr, .035f * k.sr, 2.6f * k.sr);
        const int way = s.ratio > 1.001f ? 1 : s.ratio < .999f ? -1 : 0, up = dir;
        const float g0 = duck, g1 = duck = way == dir;
        dir = way;
        f4 e = {0, 0, 0, 0};
        EACH2 { const f4 v = ld(x + j); e += v * v; }
        const float now = (e[0] + e[1] + e[2] + e[3]) / (2 * n);
        fast = now > fast ? now : now + (fast - now) * (1.f - k.dt * 33.f);
        slow = fast + (slow - fast) * (1.f - k.dt * 8.3f);
        if ((since += n / d) >= 4.f) since -= 4.f;
        if ((hits.hold -= n) <= 0 && fast > slow * 2.5f + 1e-6f) {
            hits.add(t - 2 * n, 2 + (int)(s.feedback * s.feedback * s.feedback * 30.f));
            hits.hold = (int)(.08f * k.sr);
            since = 0;
        }
        hits.step(t, d, n);
        const float r = clip(s.ratio * exp2f((up < 0 ? -.25f : .25f) * s.glide * since), .25f, 4);
        f2 a[NB] = {}, b[NB] = {};
        sh[0].run(l, t, d, r, hits, a, k, n);
        const float fold = (float)(4 << (int)(s.span * 2.99f)), top = 2000.f * exp2f(2.3f * s.span), low = 300.f * exp2f(-2.3f * s.span);
        if (up != 0) sh[1].run(l, t, d, up > 0 ? r / fold : r * 4.f, hits, b, k, n);
        if (up > 0) { p.lp(top, k); q.hp(top / fold, k); }
        else if (up < 0) { p.hp(low, k); q.lp(low * 4.f, k); }
        else { p.lp(18000, k); q.lp(18000, k); }
        const float fb = s.feedback * (1.3f - .29f * s.feedback), lift = sqrtf(1.f - .6f * fb * fb);
        turn = fold01(turn + n / (4.f * d));
        const float th = PI1 * .25f * (1.f + s.spin * sinf(TAU * turn));
        pan[0].set(1.4142f * cosf(th) * lift);
        pan[1].set(1.4142f * sinf(th) * lift);
        const float tn = expf(-TAU * 2000.f * exp2f(3.17f * s.tone) * k.isr);
        Fade g((f2){pan[0].a, pan[1].a}, (f2){pan[0].d(n), pan[1].d(n)});
        if (g0 + g1 < 2.f) { gain(a, g0, (g1 - g0) / n, n); gain(b, g0, (g1 - g0) / n, n); }
        Duo f(p, q);
        Pole u = lo, v = dc;
        EACH {
            const f4 y = f(two(a[j], b[j]));
            const f2 z = u(lower(y) + upper(y), tn);
            w[j] = z - v(z, .9935f);
        }
        lo = u; dc = v;
        EACH2 st(a + j, ld(x + j) + soft(ld(w + j) * fb));
        l.put(t, a, n);
        EACH2 st(w + j, ld(w + j) * g());
    }
};
