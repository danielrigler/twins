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
OLD(exp); OLD(expf); OLD(exp2f); OLD(logf); OLD(powf);

typedef float f2 __attribute__((vector_size(8)));
typedef int32_t i2 __attribute__((vector_size(8)));
typedef float f4 __attribute__((vector_size(16)));
typedef int32_t i4 __attribute__((vector_size(16)));
typedef float u4 __attribute__((vector_size(16), aligned(4), may_alias));
typedef float u2 __attribute__((vector_size(8), aligned(4), may_alias));

#define EACH for (int j = 0; j < n; ++j)
#define EACH4 for (int j = 0; j < n; j += 4)
#define INL __attribute__((always_inline)) static inline

static const int NB = 64;
static const float TAU = 6.2831853f, PI1 = 3.1415927f;

INL float fold01(float x) { x -= (int)x; return x < 0 ? x + 1.f : x; }
INL float lesser(float a, float b) { return a < b ? a : b; }
INL float greater(float a, float b) { return a > b ? a : b; }
INL f4 ld(const float* p) { return *(const u4*)p; }
INL void st(float* p, f4 v) { *(u4*)p = v; }
INL f2 ld2(const float* p) { return *(const u2*)p; }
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
    f4 r = t - (__builtin_convertvector(__builtin_convertvector(t + 4096.5f, i4), f4) - 4096.f), a = ab(r);
    f4 h = {.25f, .25f, .25f, .25f};
    a = a > h ? .5f - a : a;
    f4 z = a * a, y = a * (6.2831853f + z * (-41.341702f + z * (81.605249f + z * (-76.70586f + z * 39.5f))));
    return (f4)((i4)y | ((i4)r & (int32_t)0x80000000));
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
    float c1 = .5f * (c - a), c2 = a - 2.5f * b + 2.f * c - .5f * d, c3 = .5f * (d - a) + 1.5f * (b - c);
    return ((c3 * x + c2) * x + c1) * x + b;
}
template <class X, class V> INL V cubic(X x, V a, V b, V c, V d) {
    V c1 = .5f * (c - a), c2 = a - 2.5f * b + 2.f * c - .5f * d, c3 = .5f * (d - a) + 1.5f * (b - c);
    return ((c3 * x + c2) * x + c1) * x + b;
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

struct Sweep : Svf {
    f4 a, b;
    f4 ca() const { return (f4){c1, c2, d, 0}; }
    f4 cb() const { return (f4){k1, p, k2, r}; }
    void hold() { a = ca(); b = cb(); }
    void flat() { a = (f4){0, 0, 1, 0}; b = cb(); }
    void run(f2* x, int n) {
        const f4 da = (ca() - a) / (float)n, db = (cb() - b) / (float)n, m = ab(da) + ab(db);
        if (m[0] + m[1] + m[2] + m[3] == 0) { Keep<Svf> s(*this); EACH x[j] = s(x[j]); return; }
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
    void run(f2* x, int n) { lo.run(x, n); hi.run(x, n); }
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
    bool on() const { return t.on || f.on; }
    void scale(float a) { t.scale(a); f.scale(a); }
    void take(Tone& o, float a) { t.take(o.t, a); f.take(o.f, a); }
    bool like(const Tone& o) const { return t.like(o.t) && f.like(o.f); }
    void run(f2* x, int n) { if (t.on) t.run(x, n); if (f.on) f.run(x, n); }
};

struct Pole {
    f2 y;
    inline f2 operator()(f2 x, float a) { return y = (1.f - a) * x + a * y; }
};

struct Dc {
    f2 x1, y;
    inline f2 operator()(f2 x, float a) { y = (x - x1) + a * y; x1 = x; return y; }
};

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
    inline f2 cub(uint32_t t, f2 d) const {
        const uint32_t i = (uint32_t)d[0], h = (uint32_t)d[1];
        const float *p = b + ((t - i - 2) & (SZ - 1)), *q = b + ((t - h - 2) & (SZ - 1));
        return cubic(d - (f2){(float)i, (float)h}, (f2){p[3], q[3]}, (f2){p[2], q[2]}, (f2){p[1], q[1]}, (f2){p[0], q[0]});
    }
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
    inline f2 cub(uint32_t t, float d) const {
        uint32_t i = (uint32_t)d;
        const f2* p = b + ((t - i - 2) & (SZ - 1));
        return cubic(d - i, p[3], p[2], p[1], p[0]);
    }
};
