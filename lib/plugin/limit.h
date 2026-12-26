#pragma once
#include "dsp.h"

struct Limiter {
    f2 b[512];
    float g, lv, sl, mx, pm;
    int p, pos, hold;
    void run(f2* x, int n, const Clk& k) {
        const int W = sc_min((int)(.0005f * k.sr) * 4, 256);
        if (g <= 0) g = lv = 1;
        f4 pk = {0, 0, 0, 0};
        for (int o = 0, m; o < n; o += m) {
            m = sc_min(n - o, W - pos);
            Fade v(lv, sl);
            f2 *s = x + o, *d = b + p;
            for (int j = 0; j < m; j += 2) {
                const f4 in = ld(s + j);
                pk = vmax(pk, ab(in));
                st(s + j, ld(d + j) * v());
                st(d + j, in);
            }
            lv += sl * m;
            pos += m;
            p = (p + m) % (2 * W);
            if (pos < W) continue;
            const float now = greater(mx, greater(greater(pk[0], pk[1]), greater(pk[2], pk[3]))), top = greater(pm, now), need = top > .97f ? .97f / top : 1;
            lv = g;
            if (need <= g) { g = need; hold = 5; }
            else if (hold > 0) --hold;
            else g = lesser(need, g + (1.0001f - g) * (1.f - expf(-W / (.08f * (float)k.sr))));
            sl = (g - lv) / W;
            pm = now;
            mx = 0;
            pos = 0;
            pk = (f4){0, 0, 0, 0};
        }
        mx = greater(mx, greater(greater(pk[0], pk[1]), greater(pk[2], pk[3])));
    }
};
