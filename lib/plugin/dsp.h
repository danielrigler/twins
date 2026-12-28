#pragma once
#include "SC_PlugIn.h"
#include "keys.h"
#include <math.h>
#include <string.h>

#if defined(__x86_64__)
#define OLD(f) __asm__(".symver " #f "," #f "@GLIBC_2.2.5")
OLD(memcpy);
#elif defined(__aarch64__)
#define OLD(f) __asm__(".symver " #f "," #f "@GLIBC_2.17")
#else
#define OLD(f) __asm__(".symver " #f "," #f "@GLIBC_2.4")
#endif
OLD(exp); OLD(expf); OLD(exp2f); OLD(logf); OLD(log2f); OLD(powf);

typedef float f2 __attribute__((vector_size(8)));
typedef int32_t i2 __attribute__((vector_size(8)));
typedef float f4 __attribute__((vector_size(16)));
typedef int32_t i4 __attribute__((vector_size(16)));
typedef int64_t l1 __attribute__((vector_size(8)));
typedef int64_t l2 __attribute__((vector_size(16)));
typedef float u4 __attribute__((vector_size(16), aligned(4), may_alias));
typedef float u2 __attribute__((vector_size(8), aligned(4), may_alias));

#define EACH for (int j = 0; j < n; ++j)
#define EACH4 for (int j = 0; j < n; j += 4)
#define EACH2 for (int j = 0; j < n; j += 2)
#define INL __attribute__((always_inline)) static inline
#define FN(...) [&](__VA_ARGS__) __attribute__((always_inline))

static const int NB = 64;
static const float TAU = 6.2831853f, PI1 = 3.1415927f;

INL float fold01(float x) { x -= (int)x; return x < 0 ? x + 1.f : x; }
struct f8 { f4 a, b; };

template <int S, class C, class P> INL void pairs(int j, int n, const C& calc, const P& put) {
    for (; j + 2 * S <= n; j += 2 * S) { const auto a = calc(j), b = calc(j + S); put(j, a); put(j + S, b); }
    for (; j < n; j += S) put(j, calc(j));
}

INL float lesser(float a, float b) { return a < b ? a : b; }
INL float greater(float a, float b) { return a > b ? a : b; }
INL f4 ld(const float* p) { return *(const u4*)p; }
INL void st(float* p, f4 v) { *(u4*)p = v; }
INL f2 ld2(const float* p) { return *(const u2*)p; }
INL f4 ld(const f2* p) { return *(const u4*)p; }
INL void st(f2* p, f4 v) { *(u4*)p = v; }
INL f4 two(f2 a, f2 b) {
#ifdef __arm__
    union { f2 h[2]; f4 v; } u;
    u.h[0] = a; u.h[1] = b;
    return u.v;
#else
    return (f4)(l2){((l1)a)[0], ((l1)b)[0]};
#endif
}
INL f2 lower(f4 v) { return (f2){v[0], v[1]}; }
INL f2 upper(f4 v) { return (f2){v[2], v[3]}; }
INL f4 zlo(f4 a, f4 b) { return __builtin_shuffle(a, b, (i4){0, 4, 1, 5}); }
INL f4 zhi(f4 a, f4 b) { return __builtin_shuffle(a, b, (i4){2, 6, 3, 7}); }
INL f4 cross(f4 v) { return __builtin_shuffle(v, (i4){1, 0, 3, 2}); }
INL f4 even(f4 a, f4 b) { return __builtin_shuffle(a, b, (i4){0, 2, 4, 6}); }
INL f4 odd(f4 a, f4 b) { return __builtin_shuffle(a, b, (i4){1, 3, 5, 7}); }
INL f2 ab(f2 v) { return (f2)((i2)v & 0x7fffffff); }
INL f4 ab(f4 v) { return (f4)((i4)v & 0x7fffffff); }
template <class V> INL V vmin(V a, V b) { return a < b ? a : b; }
template <class V> INL V vmax(V a, V b) { return a > b ? a : b; }
INL f2 clip(f2 v, float c) { f2 h = {c, c}; return vmax(-h, vmin(h, v)); }
INL f4 clip(f4 v, float c) { f4 h = {c, c, c, c}; return vmax(-h, vmin(h, v)); }
INL float clip(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
INL f2 swap(f2 v) { return (f2){v[1], v[0]}; }
INL f2 dup(float v) { return (f2){v, v}; }
INL float sum(f2 v) { return v[0] + v[1]; }
template <class V> INL V csoft(V v) { V c = clip(v, 1.f); return c * (1.5f - 0.5f * c * c); }

INL f4 sin1(f4 t) {
    f4 r = t - __builtin_convertvector(__builtin_convertvector(t + 4096.5f, i4) - 4096, f4), a = ab(r);
    f4 h = {.25f, .25f, .25f, .25f};
    a = a > h ? .5f - a : a;
    f4 z = a * a, y = a * (6.2831853f + z * (-41.341702f + z * (81.605249f + z * (-76.70586f + z * 39.5f))));
    return (f4)((i4)y ^ ((i4)r & (int32_t)0x80000000));
}

INL f4 tanh4(f4 x) {
    x = clip(x, 4.97f);
    f4 z = x * x;
    return x * (135135.f + z * (17325.f + z * (378.f + z))) / (135135.f + z * (62370.f + z * (3150.f + z * 28.f)));
}

INL f4 log2v(f4 x) {
    const i4 i = (i4)x;
    const f4 e = __builtin_convertvector((i >> 23) - 127, f4), m = (f4)((i & 0x7fffff) | 0x3f800000) - 1.f;
    return e + m * (1.4423296f + m * (-.7174148f + m * (.4577428f + m * (-.2770143f + m * (.1201487f - m * .0258012f)))));
}

INL f4 exp2v(f4 x) {
    const f4 lo = {-126, -126, -126, -126};
    x = vmax(x, lo);
    const i4 i = __builtin_convertvector(x + 256.f, i4) - 256;
    const f4 f = x - __builtin_convertvector(i, f4);
    return (f4)((i + 127) << 23) * (1.f + f * (.6931472f + f * (.2402265f + f * (.0555041f + f * (.0096181f + f * .0013334f + f * f * .000155f)))));
}

INL void tanhblk(f2* x, int n) {
    float* p = (float*)x;
    for (int j = 0; j < 2 * n; j += 4) st(p + j, tanh4(ld(p + j)));
}

struct Rnd {
    uint32_t s;
    float u() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s >> 8) * 5.9604645e-8f; }
    float b() { return u() * 2.f - 1.f; }
    float r(float lo, float hi) { return lo + u() * (hi - lo); }
    int i(int lo, int hi) { return lo + (int)(u() * (hi - lo + 1)); }
};

template <class T> struct Keep : T {
    T& ref;
    explicit Keep(T& x) : T(x), ref(x) {}
    ~Keep() { ref = *this; }
};

struct Fade {
    f4 v, d;
    Fade(f2 a, f2 s) : v(two(a, a + s)), d(two(s + s, s + s)) {}
    Fade(float a, float s) : Fade((f2){a, a}, (f2){s, s}) {}
    __attribute__((always_inline)) inline f4 operator()() { const f4 r = v; v += d; return r; }
};

INL void gain(f2* x, float a, float d, int n) {
    Fade g(a, d);
    EACH2 st(x + j, ld(x + j) * g());
}
INL void blend(f2* x, const f2* w, float a, float da, float b, float db, int n) {
    Fade g(a, da), h(b, db);
    EACH2 st(x + j, ld(x + j) * g() + ld(w + j) * h());
}
INL void lay(f2* x, const float* y, f2 a, f2 d, int n) {
    Fade g(a, d);
    pairs<4>(0, n, FN(int j) {
        const f4 v = ld(y + j), a = ld(x + j) + zlo(v, v) * g(), b = ld(x + j + 2) + zhi(v, v) * g();
        return (f8){a, b};
    }, FN(int j, const f8& v) { st(x + j, v.a); st(x + j + 2, v.b); });
}

INL void lay(f2* x, const float* l, const float* r, f2 a, f2 d, int n) {
    Fade g(a, d);
    pairs<4>(0, n, FN(int j) {
        const f4 u = ld(l + j), v = ld(r + j), a = ld(x + j) + zlo(u, v) * g(), b = ld(x + j + 2) + zhi(u, v) * g();
        return (f8){a, b};
    }, FN(int j, const f8& v) { st(x + j, v.a); st(x + j + 2, v.b); });
}
INL void unweave(const f2* x, float* l, float* r, float g, int n) {
    EACH4 { const f4 a = ld(x + j) * g, b = ld(x + j + 2) * g; st(l + j, even(a, b)); st(r + j, odd(a, b)); }
}

struct Clk { float sr, isr, dt, cr; };

struct Lag {
    float y, b, t;
    float to(float x, float s, const Clk& c) {
        if (s != t) { if (t == 0) y = x; t = s; b = s > 0 ? expf(-6.9077553f * c.dt / s) : 0; }
        return y = x + b * (y - x);
    }
};

struct Ramp2 {
    f2 a, d;
    Ramp2(const struct Ramp& x, const struct Ramp& y, int n);
    inline f2 operator[](int j) const { return a + d * (float)j; }
};

struct LagUD {
    float y;
    float to(float x, float bu, float bd) { return y = x + (x > y ? bu : bd) * (y - x); }
};

struct Ramp {
    float a, b, t, bc;
    void to(float x, float s, const Clk& c) {
        if (s != t) { t = s; bc = s > 0 ? expf(-6.9077553f * c.dt / s) : 0; }
        a = b;
        b = x + bc * (b - x);
    }
    void set(float x) { a = b; b = x; }
    float d(int n) const { return (b - a) / n; }
};

inline Ramp2::Ramp2(const Ramp& x, const Ramp& y, int n) : a{x.a, y.a}, d{x.d(n), y.d(n)} {}

struct Noise1 {
    float y, d; int c;
    float to(float f, Rnd& r, const Clk& k) {
        if (--c <= 0) { c = (int)(k.cr / (f > .001f ? f : .001f)); if (c < 1) c = 1; d = (r.b() - y) / c; }
        return y += d;
    }
};

struct Noise2 {
    float y, v, a, nx, nm; int c;
    float to(float f, Rnd& r, const Clk& k) {
        if (--c <= 0) {
            c = (int)(k.cr / (f > .001f ? f : .001f));
            if (c < 2) c = 2;
            float x = nx, l = c;
            nx = r.b();
            y = nm;
            nm = (nx + x) * .5f;
            a = 2.f * (nm - y - l * v) / (l * l + l);
        }
        return y += v += a;
    }
};

struct Noise3 {
    float p, a, b, c, d;
    float to(float f, Rnd& r, const Clk& k);
};

struct Osc {
    float p;
    float to(float f, const Clk& c) { float o = p; p = fold01(p + f * c.dt); return o; }
};

INL float cubic(float x, float a, float b, float c, float d) {
    const float t = c - b, u = c - a, v = (d - a) - 3.f * t;
    return b + .5f * x * (u + x * ((t + t - u - v) + x * v));
}
template <class X, class V> INL V cubic(X x, V a, V b, V c, V d) {
    const V t = c - b, u = c - a, v = (d - a) - 3.f * t;
    return b + .5f * x * (u + x * ((t + t - u - v) + x * v));
}

inline float Noise3::to(float f, Rnd& r, const Clk& k) {
    p -= f * k.dt;
    if (p < 0) { p = p + 1.f < 0 ? 0 : p + 1.f; a = b; b = c; c = d; d = r.b() * .8f; }
    return cubic(1.f - p, a, b, c, d);
}

struct Svf {
    f2 z1, z2;
    float a1, a2, a3, m0, m1, m2, f, q, g, k1, p, k2, r, c1, c2, d;
    bool same(float nf, float nq, float ng) {
        if (nf == f && nq == q && ng == g) return true;
        f = nf; q = nq; g = ng;
        return false;
    }
    void co(float t, float k, float x0, float x1, float x2) {
        a1 = 1.f / (1.f + t * (t + k));
        a2 = t * a1;
        a3 = t * a2;
        m0 = x0; m1 = x1; m2 = x2;
        k1 = 2.f * a1 - 1.f; p = 2.f * a2; k2 = 1.f - 2.f * a3; r = 2.f * a3;
        c1 = m1 * a1 + m2 * a2; c2 = m2 * (1.f - a3) - m1 * a2; d = m0 + m1 * a2 + m2 * a3;
    }
    static float tn(float f, const Clk& c) { return tanf(PI1 * clip(f * c.isr, 1e-6f, .4999f)); }
    void lp(float nf, const Clk& c) { if (!same(nf, 0, 1)) co(tn(nf, c), 1.4142135f, 0, 0, 1); }
    void hp(float nf, const Clk& c) { if (!same(nf, 0, 1)) co(tn(nf, c), 1.4142135f, 1, -1.4142135f, -1); }
    void bp(float nf, float rq, const Clk& c) {
        if (same(nf, rq, 1)) return;
        float t = tn(nf, c), k = (1.f + t * t) * tanf(rq * PI1 * nf * c.isr) / t;
        co(t, k, 0, k, 0);
    }
    void rlp(float nf, float rq, const Clk& c) {
        if (same(nf, rq, 1)) return;
        float t = tn(nf, c), k = (1.f + t * t) * tanf(rq * PI1 * nf * c.isr) / t;
        co(t, k, 0, 0, 1);
    }
    void ap(float nf, float rq, const Clk& c) { if (!same(nf, rq, 1)) co(tn(nf, c), rq, 1, -2.f * rq, 0); }
    void ls(float nf, float rs, float db, const Clk& c) {
        if (same(nf, rs, db)) return;
        float A = powf(10.f, db * .025f), k = sqrtf((A + 1.f / A) * (rs - 1.f) + 2.f);
        co(tn(nf, c) / sqrtf(A), k, 1, k * (A - 1.f), A * A - 1.f);
    }
    void hs(float nf, float rs, float db, const Clk& c) {
        if (same(nf, rs, db)) return;
        float A = powf(10.f, db * .025f), k = sqrtf((A + 1.f / A) * (rs - 1.f) + 2.f);
        co(tn(nf, c) * sqrtf(A), k, A * A, k * (1.f - A) * A, 1.f - A * A);
    }
    void pk(float nf, float rq, float db, const Clk& c) {
        if (same(nf, rq, db)) return;
        float A = powf(10.f, db * .025f), k = rq / A;
        co(tn(nf, c), k, 1, k * (A * A - 1.f), 0);
    }
    inline f2 operator()(f2 x) {
        const f2 y = (c1 * z1 + c2 * z2) + d * x, t = (k1 * z1 - p * z2) + p * x;
        z2 = (p * z1 + k2 * z2) + r * x;
        z1 = t;
        return y;
    }
};

struct Duo {
    Svf &a, &b;
    f4 z1, z2, c1, c2, d, k1, p, k2, r;
    static f4 two(float x, float y) { return (f4){x, x, y, y}; }
    Duo(Svf& u, Svf& v) : a(u), b(v), z1{u.z1[0], u.z1[1], v.z1[0], v.z1[1]}, z2{u.z2[0], u.z2[1], v.z2[0], v.z2[1]}, c1(two(u.c1, v.c1)), c2(two(u.c2, v.c2)), d(two(u.d, v.d)), k1(two(u.k1, v.k1)), p(two(u.p, v.p)), k2(two(u.k2, v.k2)), r(two(u.r, v.r)) {}
    ~Duo() { a.z1 = (f2){z1[0], z1[1]}; a.z2 = (f2){z2[0], z2[1]}; b.z1 = (f2){z1[2], z1[3]}; b.z2 = (f2){z2[2], z2[3]}; }
    __attribute__((always_inline)) inline f4 operator()(f4 x) {
        const f4 y = (c1 * z1 + c2 * z2) + d * x, t = (k1 * z1 - p * z2) + p * x;
        z2 = (p * z1 + k2 * z2) + r * x;
        z1 = t;
        return y;
    }
};

struct Sweep : Svf {
    f4 a, b;
    f4 ca() const { return (f4){c1, c2, d, 0}; }
    f4 cb() const { return (f4){k1, p, k2, r}; }
    void hold() { a = ca(); b = cb(); }
    void flat() { a = (f4){0, 0, 1, 0}; b = cb(); }
    bool rest(int n) const {
        const f4 m = ab(ca() - a) + ab(cb() - b);
        return m[0] + m[1] + m[2] + m[3] == 0;
    }
    void run(f2* x, int n) {
        const f4 da = (ca() - a) / (float)n, db = (cb() - b) / (float)n;
        if (rest(n)) { Keep<Svf> s(*this); EACH x[j] = s(x[j]); return; }
        f2 s1 = z1, s2 = z2;
        f4 u = a, v = b;
        EACH {
            u += da;
            v += db;
            const f2 i = x[j], t = (v[0] * s1 - v[1] * s2) + v[1] * i;
            x[j] = (u[0] * s1 + u[1] * s2) + u[2] * i;
            s2 = (v[1] * s1 + v[2] * s2) + v[3] * i;
            s1 = t;
        }
        z1 = s1; z2 = s2;
        hold();
    }
};

struct Chain {
    Svf* f[8];
    int c;
    Chain() : c(0) {}
    void add(Svf& s) { f[c++] = &s; }
    void add(Sweep& s, f2* x, int n) {
        if (s.rest(n)) { add(s); return; }
        run(x, n);
        s.run(x, n);
    }
    template <int N> static void go(Svf** f, f2* x, int n) {
        f2 h[N];
        for (int s = 0; s < N - 1; ++s) for (int i = s; i >= 0; --i) h[i] = (*f[i])(i ? h[i - 1] : x[s]);
        if (N == 2) {
            Duo a(*f[0], *f[1]);
            f2 p = h[0];
            for (int j = 1; j < n; ++j) { const f4 v = a(two(x[j], p)); p = lower(v); x[j - 1] = upper(v); }
            h[0] = p;
        } else {
            Duo a(*f[0], *f[1]), b(*f[2], *f[N - 1]);
            f2 p = h[0], q = h[1], r = h[2];
            for (int j = 3; j < n; ++j) { const f4 v = a(two(x[j], p)), w = b(two(q, r)); p = lower(v); q = upper(v); r = lower(w); x[j - 3] = upper(w); }
            h[0] = p; h[1] = q; h[2] = r;
        }
        for (int s = 1; s < N; ++s) {
            for (int i = N - 1; i >= s; --i) h[i] = (*f[i])(h[i - 1]);
            x[n - N + s] = h[N - 1];
        }
    }
    void run(f2* x, int n) {
        for (int i = 0; i < c;) {
            if (c - i >= 4) { go<4>(f + i, x, n); i += 4; }
            else if (c - i >= 2) { go<2>(f + i, x, n); i += 2; }
            else { Keep<Svf> s(*f[i++]); EACH x[j] = s(x[j]); }
        }
        c = 0;
    }
};

struct Tilt {
    Sweep lo, hi;
    Lag l;
    int on;
    bool to(float db, const Clk& c) {
        const float t = l.to(db, .05f, c);
        if (fabsf(t) <= 1e-3f) { if (on) { on = 0; scale(0); } return false; }
        lo.ls(800, 1, -t, c);
        hi.hs(800, 1, t, c);
        if (!on) { on = 1; lo.flat(); hi.flat(); }
        return true;
    }
    void off() { on = 0; l.y = 0; scale(0); }
    void scale(float a) { lo.z1 *= a; lo.z2 *= a; hi.z1 *= a; hi.z2 *= a; }
    void take(Tilt& o, float a) {
        lo.z1 += o.lo.z1 * a; lo.z2 += o.lo.z2 * a; hi.z1 += o.hi.z1 * a; hi.z2 += o.hi.z2 * a;
        o.scale(1.f - a);
    }
    bool like(const Tilt& o) const { return on == o.on && (!on || fabsf(l.y - o.l.y) < 1e-4f); }
    void add(Chain& c, f2* x, int n) { c.add(lo, x, n); c.add(hi, x, n); }
    void run(f2* x, int n) { Chain c; add(c, x, n); c.run(x, n); }
};

struct Filt {
    Svf hp;
    f2 z[4];
    Lag cut;
    Ramp mx, res;
    int on;
    float g;
    bool to(const float* V, bool want, const Clk& c) {
        const float lc = logf(greater(V[V_cutoff], 20));
        want = want && (V[V_cutoff] < 19990 || V[V_hpf] > 20.5f || V[V_lpf_gain] > 0);
        if (!want && !on) return false;
        if (!on) { on = 1; cut.y = lc; }
        mx.to(want, .03f, c);
        g = tanf(PI1 * lesser(expf(cut.to(lc, .08f, c)) * c.isr, .4999f));
        res.set(clip(V[V_lpf_gain], 0, 4));
        hp.hp(V[V_hpf], c);
        if (!want && mx.b < 1e-5f) { off(); return false; }
        return true;
    }
    void off() { on = 0; mx.b = 0; quiet(); }
    void quiet() { scale(0); }
    void scale(float a) { hp.z1 *= a; hp.z2 *= a; for (int i = 0; i < 4; ++i) z[i] *= a; }
    void take(Filt& o, float a) {
        hp.z1 += o.hp.z1 * a; hp.z2 += o.hp.z2 * a;
        for (int i = 0; i < 4; ++i) z[i] += o.z[i] * a;
        o.scale(1.f - a);
    }
    bool like(const Filt& o) const {
        return on == o.on && (!on || (fabsf(g - o.g) <= 1e-6f * g && hp.f == o.hp.f && res.a == o.res.a && res.b == o.res.b && mx.a == o.mx.a && mx.b == o.mx.b));
    }
    template <class V> static V step(V i, V* s, float b0, float a1, float b4, float k, float q) {
        const V y = (b4 * i + s[3] + b0 * (s[2] + b0 * (s[1] + b0 * s[0]))) * q;
        V u = i - k * y;
        for (int c = 0; c < 3; ++c) { const V f = b0 * u + s[c]; s[c] = b0 * u - a1 * f; u = f; }
        s[3] = b0 * u - a1 * y;
        return y;
    }
    void ladder(f2* x, int n) {
        const float b0 = g / (1.f + g), a1 = (g - 1.f) / (g + 1.f), b4 = b0 * b0 * b0 * b0, k = res.b, q = 1.f / (1.f + b4 * k);
        f4 r[4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
        float b[4] = {0, 0, 0, 0};
        const f4 cy = step<f4>((f4){0, 0, 0, 0}, r, b0, a1, b4, k, q);
        const float d = step<float>(1, b, b0, a1, b4, k, q);
        const f4 t0 = zlo(r[0], r[2]), t1 = zlo(r[1], r[3]), t2 = zhi(r[0], r[2]), t3 = zhi(r[1], r[3]);
        const f4 c0 = zlo(t0, t1), c1 = zhi(t0, t1), c2 = zlo(t2, t3), c3 = zhi(t2, t3), cb = ld(b);
        f4 l = {z[0][0], z[1][0], z[2][0], z[3][0]}, m = {z[0][1], z[1][1], z[2][1], z[3][1]};
        EACH {
            const f4 u = l * cy, v = m * cy, w = zlo(u, v) + zhi(u, v);
            const f2 i = x[j];
            x[j] = lower(w) + upper(w) + d * i;
            l = (l[0] * c0 + l[1] * c1) + (l[2] * c2 + l[3] * c3) + i[0] * cb;
            m = (m[0] * c0 + m[1] * c1) + (m[2] * c2 + m[3] * c3) + i[1] * cb;
        }
        for (int c = 0; c < 4; ++c) z[c] = (f2){l[c], m[c]};
    }
    void add(Chain& c, f2* x, int n) {
        if (res.a != res.b || mx.a < .99999f || mx.b < .99999f) { c.run(x, n); run(x, n); return; }
        c.add(hp);
        c.run(x, n);
        ladder(x, n);
    }
    void run(f2* x, int n) {
        const float b0 = g / (1.f + g), a1 = (g - 1.f) / (g + 1.f), b4 = b0 * b0 * b0 * b0, dk = res.d(n), dm = mx.d(n);
        f2 s1 = z[0], s2 = z[1], s3 = z[2], s4 = z[3];
        EACH {
            const float k = res.a + dk * j;
            const f2 i = hp(x[j]), y = (b4 * i + s4 + b0 * (s3 + b0 * (s2 + b0 * s1))) / (1.f + b4 * k);
            f2 u = i - k * y, f = b0 * u + s1;
            s1 = b0 * u - a1 * f; u = f;
            f = b0 * u + s2; s2 = b0 * u - a1 * f; u = f;
            f = b0 * u + s3; s3 = b0 * u - a1 * f;
            s4 = b0 * f - a1 * y;
            x[j] += (y - x[j]) * (mx.a + dm * j);
        }
        z[0] = s1; z[1] = s2; z[2] = s3; z[3] = s4;
    }
};

struct Tone {
    Tilt t;
    Filt f;
    bool to(const float* V, bool pt, bool pf, const Clk& c) { const bool a = t.to(pt ? V[V_eq_tilt] : 0, c), b = f.to(V, pf, c); return a || b; }
    void scale(float a) { t.scale(a); f.scale(a); }
    void take(Tone& o, float a) { t.take(o.t, a); f.take(o.f, a); }
    bool like(const Tone& o) const { return t.like(o.t) && f.like(o.f); }
    void run(f2* x, int n) { Chain c; if (t.on) t.add(c, x, n); if (f.on) f.add(c, x, n); c.run(x, n); }
};

struct Band {
    f2 z1, z2, c1, c2, d, k1, p, k2, r;
    float last, hz, lz;
    void set(float h, float l, const Clk& c) {
        if (h == hz && l == lz) return;
        Svf a = {}, b = {};
        hz = h; lz = l;
        a.hp(h, c); b.lp(l, c);
        c1 = (f2){a.c1, b.c1}; c2 = (f2){a.c2, b.c2}; d = (f2){a.d, b.d}; k1 = (f2){a.k1, b.k1}; p = (f2){a.p, b.p}; k2 = (f2){a.k2, b.k2}; r = (f2){a.r, b.r};
    }
    void run(const f2* x, float* o, int n) {
        Keep<Band> s(*this);
        EACH {
            const f2 i = {sum(x[j]) * .5f, s.last}, y = (s.c1 * s.z1 + s.c2 * s.z2) + s.d * i, t = (s.k1 * s.z1 - s.p * s.z2) + s.p * i;
            s.z2 = (s.p * s.z1 + s.k2 * s.z2) + s.r * i;
            s.z1 = t;
            s.last = y[0];
            o[j] = y[1];
        }
    }
};

struct Pole {
    f2 y;
    inline f2 operator()(f2 x, float a) { return y = (1.f - a) * x + a * y; }
};

struct Dc {
    f2 x1, y;
    inline f2 operator()(f2 x, float a) { y = (x - x1) + a * y; x1 = x; return y; }
};

INL int still(float f, float d, int n) {
    return d == 0 ? n : (int)lesser(((d > 0) - f) / d, n) & ~3;
}

template <int SZ> struct Line {
    float b[SZ + NB];
    void put(uint32_t t, const float* x, int n) {
        uint32_t w = t & (SZ - 1);
        memcpy(b + w, x, n * 4);
        if (w < (uint32_t)NB) memcpy(b + SZ + w, x, n * 4);
    }
    float* at(uint32_t t) { return b + (t & (SZ - 1)); }
    void seal(uint32_t t, int n) { const uint32_t w = t & (SZ - 1); if (w < (uint32_t)NB) memcpy(b + SZ + w, b + w, n * 4); }
    const float* get(uint32_t t, uint32_t d) const { return b + ((t - d) & (SZ - 1)); }
    inline float lin(uint32_t t, float d) const {
        uint32_t i = (uint32_t)d;
        const float *p = b + ((t - i - 1) & (SZ - 1));
        return p[1] + (d - i) * (p[0] - p[1]);
    }
    inline float cub(uint32_t t, float d) const {
        uint32_t i = (uint32_t)d;
        const float* p = b + ((t - i - 2) & (SZ - 1));
        return cubic(d - i, p[3], p[2], p[1], p[0]);
    }
    template <bool C> void sweep(uint32_t t, const Ramp& r, float* o, int n) const {
        const float a = r.a, d = r.d(n);
        const f4 v = d * (f4){0, 1, 2, 3};
        for (int j = 0; j < n; j += 4) {
            const float x = a + d * j;
            const int i = (int)x, z = (t + j - i - 1 - C) & (SZ - 1), e = j + sc_min(still(x - i, d, n - j), (SZ + NB - 1 - 2 * C - z) & ~3);
            const float* p = b + z - j;
            f4 f = x - i + v;
            pairs<4>(j, e, FN(int j) {
                const f4 u = ld(p + j), w = ld(p + j + 1), y = C ? cubic(f, ld(p + j + 3), ld(p + j + 2), w, u) : w + f * (u - w);
                f += 4 * d;
                return y;
            }, FN(int j, f4 v) { st(o + j, v); });
            j = e;
            if (j < n) for (int k = j; k < j + 4; ++k) o[k] = C ? cub(t + k, a + d * k) : lin(t + k, a + d * k);
        }
    }
};

struct Ear {
    float x, y, z;
    Ramp near, far, d;
    Line<256> l;
    void run(uint32_t t, const float* in, float w, float* nr, float* fr, const Clk& k, int n) {
        const float tk = k.sr / 3920.f, di = 1.f / (tk + 1.f), kk = 1.2566f * tk * di, cc = .3889f * tk * di, c = (tk - 1.f) * di, c2 = c * c;
        const f4 s = sin1((f4){.55f - w * .3f, .55f + w * .3f, w * .25f, 0}), cv = {c, c2, c2 * c, c2 * c2}, jv = {0, 1, 2, 3}, no = {0, 0, 0, 0};
        near.set(s[0] * kk + cc);
        far.set(s[1] * kk + cc);
        d.set((w * (PI1 * .5f) + s[2]) * .000255f * k.sr + 1.f);
        if (d.a == 0) { near.a = near.b; far.a = far.b; d.a = d.b; }
        const float dn = near.d(n), df = far.d(n);
        f4 i = {0, 0, 0, x}, h = {0, 0, 0, y};
        nr[0] = z;
        EACH4 {
            const f4 p = jv + (float)j, q = i;
            i = ld(in + j);
            f4 v = i - __builtin_shuffle(q, i, (i4){3, 4, 5, 6});
            v += c * __builtin_shuffle(no, v, (i4){3, 4, 5, 6});
            v += c2 * __builtin_shuffle(no, v, (i4){2, 3, 4, 5});
            h = v + cv * h[3];
            st(nr + 1 + j, h * (near.a + dn * p) + i);
            st(fr + j, h * (far.a + df * p) + i);
        }
        x = i[3]; y = h[3]; z = nr[n];
        l.put(t, fr, n);
        l.sweep<false>(t, d, fr, n);
    }
};

template <int SZ> struct Line2 {
    f2 b[SZ + NB];
    void put(uint32_t t, const f2* x, int n) {
        uint32_t w = t & (SZ - 1);
        memcpy(b + w, x, n * 8);
        if (w < (uint32_t)NB) memcpy(b + SZ + w, x, n * 8);
    }
    const f2* get(uint32_t t, uint32_t d) const { return b + ((t - d) & (SZ - 1)); }
    inline f2 lin(uint32_t t, f2 d) const {
        const uint32_t i = (uint32_t)d[0], h = (uint32_t)d[1];
        const f2 *p = b + ((t - i - 1) & (SZ - 1)), *q = b + ((t - h - 1) & (SZ - 1));
        const f2 u = {p[1][0], q[1][1]}, v = {p[0][0], q[0][1]};
        return u + (d - (f2){(float)i, (float)h}) * (v - u);
    }
    inline f2 cub(uint32_t t, f2 d) const {
        const uint32_t i = (uint32_t)d[0], h = (uint32_t)d[1];
        const f2 *p = b + ((t - i - 2) & (SZ - 1)), *q = b + ((t - h - 2) & (SZ - 1));
        return cubic(d - (f2){(float)i, (float)h}, (f2){p[3][0], q[3][1]}, (f2){p[2][0], q[2][1]}, (f2){p[1][0], q[1][1]}, (f2){p[0][0], q[0][1]});
    }
    inline f2 lin(uint32_t t, float d) const {
        uint32_t i = (uint32_t)d;
        const f2* p = b + ((t - i - 1) & (SZ - 1));
        return p[1] + (d - i) * (p[0] - p[1]);
    }
    inline void pick(uint32_t t, f4 d, f4& u, f4& v) const {
        const i4 i = __builtin_convertvector(d, i4), a = ((int)t + (i4){0, 1, 2, 3} - i - 1) & (SZ - 1);
        const f4 f = d - __builtin_convertvector(i, f4), p = ld(b + a[0]), q = ld(b + a[1]), r = ld(b + a[2]), s = ld(b + a[3]);
        const f4 x = two(upper(p), upper(q)), y = two(upper(r), upper(s));
        u = x + zlo(f, f) * (two(lower(p), lower(q)) - x);
        v = y + zhi(f, f) * (two(lower(r), lower(s)) - y);
    }
    template <bool C> void sweep(uint32_t t, const Ramp& l, const Ramp& r, f2* o, int n) const {
        const f2 a = {l.a, r.a}, d = {l.d(n), r.d(n)};
        const f4 v = two(dup(0), d), d2 = 2.f * two(d, d);
        for (int j = 0; j < n; j += 4) {
            const f2 x = a + d * (float)j;
            const int i = (int)x[0], h = (int)x[1], y0 = (t + j - i - 1 - C) & (SZ - 1), y1 = (t + j - h - 1 - C) & (SZ - 1);
            const int e = j + sc_min(sc_min(still(x[0] - i, d[0], n - j), still(x[1] - h, d[1], n - j)), (SZ + NB - 1 - 2 * C - sc_max(y0, y1)) & ~3);
            const float *p = (const float*)(b + y0 - j), *q = (const float*)(b + y1 - j);
            const f2 y = x - (f2){(float)i, (float)h};
            f4 f = two(y, y) + v;
            const i4 m = {0, 5, 2, 7};
            pairs<2>(j, e, FN(int j) {
                const float *a = p + 2 * j, *c = q + 2 * j;
                const f4 u = __builtin_shuffle(ld(a), ld(c), m), w = __builtin_shuffle(ld(a + 2), ld(c + 2), m);
                const f4 y = C ? cubic(f, __builtin_shuffle(ld(a + 6), ld(c + 6), m), __builtin_shuffle(ld(a + 4), ld(c + 4), m), w, u) : w + f * (u - w);
                f += d2;
                return y;
            }, FN(int j, f4 v) { st(o + j, v); });
            j = e;
            if (j < n) for (int k = j; k < j + 4; ++k) o[k] = C ? cub(t + k, a + d * (float)k) : lin(t + k, a + d * (float)k);
        }
    }
};
