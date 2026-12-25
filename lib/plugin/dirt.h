#pragma once
#include "transform.h"

INL float pole(float f, const Clk& k) { return 1.f - expf(-TAU * f * k.isr); }

struct Level {
    float p;
    float run(const f2* x, const Clk& k, int n) {
        f4 s = {0, 0, 0, 0};
        EACH2 { const f4 v = ld(x + j); s += v * v; }
        const float e = (s[0] + s[1] + s[2] + s[3]) / (2 * n);
        p = p == 0 ? e : e + (p - e) * expf(-k.dt / (e > p ? .002f : .4f));
        return sqrtf(p) + 1e-4f;
    }
};

struct Stage {
    f4 x, r, h, z, u, y;
    template <bool BIAS> void run(f4* v, f4 bias, float slow, float mill, f4 cap, float gain, int n) {
        Keep<Stage> s(*this);
        EACH {
            f4 i = v[j];
            if (BIAS) { s.h += (ab(i) - s.h) * slow; i += s.h * bias; }
            const f4 q = 1.f + i * i, r = q * rsq(q), o = (i + s.x) / (r + s.r);
            s.x = i;
            s.r = r;
            const f4 w = BIAS ? s.z + (o - s.z) * mill : o;
            if (BIAS) s.z = w;
            s.y = (w - s.u) + cap * s.y;
            s.u = w;
            v[j] = s.y * gain;
        }
    }
};

struct Cab {
    Svf p, q;
    f2 last;
    void run(const f4* v, f2* w, const Ramp& g, int n) {
        Duo lp(p, q);
        const float a = g.a, d = g.d(n);
        f2 l = last;
        EACH { const f4 u = lp(two(lower(v[j]) + upper(v[j]), l)); l = lower(u); w[j] = upper(u) * (a + d * j); }
        last = l;
    }
};

struct Drive {
    struct Set { float drive, tone, style; };
    Level lv;
    Stage a, b;
    Cab cab;
    Ramp gl, gh, out;
    f2 lo;
    void run(const f2* x, f2* w, const Set& s, const Clk& k, int n) {
        const float d = s.drive, hard = s.style, l = lv.run(x, k, n), g = 1.4f * exp2f(6.2f * d) / sqrtf(l * 10.f), bi = .42f - .3f * hard, c = pole(200.f + 180.f * hard, k);
        gh.set(g);
        gl.set(powf(g, .92f - .3f * hard) * (1.25f + .15f * hard));
        out.set(l * 1.15f * exp2f(2.05f + d * (2.06f * d - 4.56f + 1.45f * hard) + hard * (.16f * hard - 2.05f)));
        if (gh.a == 0) { gh.a = gh.b; gl.a = gl.b; out.a = out.b; }
        const f4 cap = {.997f, .997f, .991f, .991f}, bias = {bi, bi * .65f, bi, bi * .65f};
        const float dl = gl.d(n), dh = gh.d(n);
        f4 v[NB];
        f2 z = lo;
        EACH { z += (x[j] - z) * c; v[j] = two(z * (gl.a + dl * j), (x[j] - z) * (gh.a + dh * j)); }
        lo = z;
        a.run<true>(v, bias, pole(8, k), pole(6500.f + 5000.f * hard, k), cap, 1.3f + 5.f * hard * hard, n);
        b.run<false>(v, bias, 0, 0, cap, 1, n);
        cab.p.rlp(1300.f * powf(12.f, s.tone), .8f, k);
        cab.q.lp(2100.f * powf(9.f, s.tone), k);
        cab.run(v, w, out, n);
    }
};

struct Fuzz {
    struct Set { float gain, bias, sub, up, tone; };
    struct Pre { f2 in, lo, dc; float ff, at; } pre;
    Level lv;
    Stage a, b;
    Cab cab;
    Svf low;
    Ramp g, out;
    f2 ta, tb;
    void run(const f2* x, f2* w, const Set& c, const Clk& k, int n) {
        const float l = lv.run(x, k, n), B = c.bias * -1.45f;
        g.set(12.f * exp2f(5.f * c.gain) / (l * 10.f));
        out.set(.12f * powf(l * 10.f, .75f) * exp2f(-.36f + c.gain * (.7f * c.gain - 1.15f) + .52f * c.bias * c.bias + c.tone * (.76f - .33f * c.tone)));
        if (g.a == 0) { g.a = g.b; out.a = out.b; pre.at = pre.ff = 1; }
        const f4 cap = {.995f, .995f, .985f, .985f}, bias = {B, B * .85f, B, B * .85f};
        f4 v[NB];
        low.lp(230, k);
        {
            const float ci = pole(5500, k), cl = pole(260, k), cd = pole(30, k), th = l * -.25f, dry = 1.f - c.sub * .5f, wet = c.sub * 2.f, up = c.up, dg = g.d(n);
            Keep<Pre> r(pre);
            Keep<Svf> lp(low);
            EACH {
                const float m = lp(dup(sum(x[j]) * .5f))[0];
                if (m * r.at < th) { r.at = -r.at; if (r.at > 0) r.ff = -r.ff; }
                r.in += (x[j] - r.in) * ci;
                r.lo += (r.in - r.lo) * cl;
                const f2 h = r.in - r.lo, o = ab(h) * 2.f;
                r.dc += (o - r.dc) * cd;
                v[j] = two(r.lo * dry + m * r.ff * wet, h + (o - r.dc - h) * up) * (g.a + dg * j);
            }
        }
        a.run<true>(v, bias, pole(4, k), pole(7000, k), cap, 3, n);
        b.run<false>(v, bias, 0, 0, cap, 1, n);
        const float ca = pole(500, k), cb = pole(1500, k), tl = cosf(c.tone * PI1 * .5f) * 1.8f, th = sinf(c.tone * PI1 * .5f) * 1.8f;
        f2 p = ta, q = tb;
        EACH { const f2 t = lower(v[j]) + upper(v[j]); p += (t - p) * ca; q += (t - q) * cb; v[j] = two(p * tl, (t - q) * th); }
        ta = p; tb = q;
        cab.p.lp(4500.f + 5000.f * c.tone, k);
        cab.q.lp(6500.f + 7000.f * c.tone, k);
        cab.run(v, w, out, n);
    }
};
