#include "voice.h"
#include "effects.h"

static InterfaceTable* ft;

static_assert(sizeof(Voice) + 64 <= VOX * 4 && sizeof(Fx) + 64 <= MEM * 4, "raise mem in engine_twins.sc");

template <class T> static T* place(Unit* unit, int in) {
    const int b = (int)IN0(in);
    World* w = unit->mWorld;
    if (b < 0 || b >= (int)w->mNumSndBufs) return 0;
    const SndBuf& s = w->mSndBufs[b];
    if (!s.data || (size_t)s.samples * 4 < sizeof(T) + 64) return 0;
    return (T*)(((size_t)s.data + 63) & ~(size_t)63);
}

static void silent(Unit* unit, int n) { ClearUnitOutputs(unit, n); }
static void thru(Unit* unit, int n) { memcpy(OUT(0), IN(0), n * 4); memcpy(OUT(1), IN(1), n * 4); }

struct TwinVoice : Unit { Voice* v; };
struct TwinFx : Unit { Fx* f; };

static void TwinVoice_next(TwinVoice* unit, int N) {
    const float *V = unit->mWorld->mControlBus + (int)IN0(3), *G = unit->mWorld->mControlBus + (int)IN0(4);
    float* S = unit->mWorld->mControlBus + (int)IN0(4) + NG;
    float a[NB], b[NB];
    for (int o = 0; o < N; o += NB) {
        const int n = sc_min(N - o, NB);
        memcpy(a, IN(0) + o, n * 4);
        memcpy(b, IN(1) + o, n * 4);
        float* out[4] = {OUT(0) + o, OUT(1) + o, OUT(2) + o, OUT(3) + o};
        unit->v->next(unit->mWorld, a, b, out, V, G, S + (int)IN0(2) * NST, S[2 * NST], n);
    }
}

static void TwinVoice_Ctor(TwinVoice* unit) {
    unit->v = place<Voice>(unit, 5);
    if (!unit->v) { SETCALC(silent); silent(unit, 1); return; }
    unit->v->reset(SAMPLERATE, sc_min(BUFLENGTH, NB));
    SETCALC(TwinVoice_next);
    for (int i = 0; i < 4; ++i) OUT0(i) = 0;
}

static void TwinFx_next(TwinFx* unit, int N) {
    float* C = unit->mWorld->mControlBus + (int)IN0(6);
    float* S = C + NG;
    Fx& f = *unit->f;
    f.G = C;
    for (int v = 0; v < 2; ++v) f.V[v] = unit->mWorld->mControlBus + (int)IN0(7) + v * NV;
    for (int o = 0; o < N; o += NB) {
        const int n = f.n;
        f2 x[NB] __attribute__((aligned(16)));
        const float *a = IN(0) + o, *b = IN(1) + o;
        const float *c = IN(2) + o, *d = IN(3) + o, *e = IN(4) + o, *h = IN(5) + o;
        EACH { x[j] = (f2){a[j], b[j]}; f.dry[0][j] = (f2){c[j], d[j]}; f.dry[1][j] = (f2){e[j], h[j]}; }
        f.next(x);
        float *p = OUT(0) + o, *q = OUT(1) + o;
        EACH { p[j] = x[j][0]; q[j] = x[j][1]; }
    }
    if ((f.rep += N * f.k.isr * clip(C[G_report_rate], 1, 60)) >= 1.f) {
        f.rep = f.rep >= 2.f ? 0 : f.rep - 1.f;
        S[2 * NST + 1] = f.duck;
        SendNodeReply(&unit->mParent->mNode, 0, "/twst", 2 * NST + 2, S);
        S[2 * NST] = f.tick = f.tick >= 1e6f ? 0 : f.tick + 1.f;
    }
}

static void TwinFx_Ctor(TwinFx* unit) {
    unit->f = place<Fx>(unit, 8);
    if (!unit->f) { SETCALC(thru); silent(unit, 1); return; }
    unit->f->reset(SAMPLERATE, sc_min(BUFLENGTH, NB));
    SETCALC(TwinFx_next);
    OUT0(0) = OUT0(1) = 0;
}

static void peaks(World* w, SndBuf* buf, sc_msg_iter* msg) {
    const int b = msg->geti(), cols = msg->geti(30);
    if (b < 0 || b >= (int)w->mNumSndBufs || !buf->data) return;
    const SndBuf& s = w->mSndBufsNonRealTimeMirror[b];
    for (int c = 0; c < cols && c < buf->samples; ++c) {
        float m = 0;
        if (s.data) {
            const int64 a = (int64)c * s.frames / cols * s.channels, e = (int64)(c + 1) * s.frames / cols * s.channels;
            for (int64 i = a; i < e; ++i) { const float v = fabsf(s.data[i]); if (v > m) m = v; }
        }
        buf->data[c] = m;
    }
}

PluginLoad(Twins) {
    ft = inTable;
    initWin();
    DefineSimpleCantAliasUnit(TwinVoice);
    DefineSimpleCantAliasUnit(TwinFx);
    DefineBufGen("twpeaks", peaks);
}
