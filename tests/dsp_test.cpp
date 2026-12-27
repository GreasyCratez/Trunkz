// Trunkz engine tests: measured, with limits. The numbers go into docs/DESIGN.md. Also writes four demo WAVs.
// SPDX-License-Identifier: MIT
#include "trunkz_engine.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#include <sys/stat.h>
#define MKDIR(p) mkdir(p, 0755)
#endif

using trunkz::Engine;
using trunkz::Settings;
constexpr double FS = 44100.0, PI2 = 6.283185307179586;

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; std::printf("FAIL line %d: ", __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static double db(double a) { return 20.0 * std::log10(std::max(a, 1e-12)); }
static float speedOf(float knob) { return std::pow(12.0f, knob * 0.01f); }

struct Out { std::vector<float> L, R, gl, gr; };

static Out render(const Settings& s, double sec, const std::function<float(int)>& src, int block = 64,
                  const std::function<void(Settings&, int)>& each = nullptr)
{
    Engine e; e.prepare(FS);
    Settings st = s;
    const int total = (int)(sec * FS);
    Out o; o.L.resize((size_t)total); o.R.resize((size_t)total);
    for (int p = 0; p < total; p += block)
    {
        const int n = std::min(block, total - p);
        std::vector<float> l((size_t)n), r((size_t)n);
        for (int i = 0; i < n; ++i) l[(size_t)i] = r[(size_t)i] = src(p + i);
        if (each) each(st, p);
        st.ppq = s.ppq + p * st.bpm / (60.0 * FS);
        e.process(st, l.data(), r.data(), o.L.data() + p, o.R.data() + p, n);
        for (int i = 0; i < n; i += 16) { o.gl.push_back(e.moveGain(0)); o.gr.push_back(e.moveGain(1)); }
    }
    return o;
}

static std::function<float(int)> sine(double hz, double amp) { return [=](int i) { return (float)(amp * std::sin(PI2 * hz * i / FS)); }; }

static double rms(const std::vector<float>& v, size_t a, size_t b)
{
    double s = 0; for (size_t i = a; i < b; ++i) s += (double)v[i] * v[i];
    return std::sqrt(s / (double)(b - a));
}
// amplitude of one frequency (Hann window)
static double tone(const std::vector<float>& v, size_t a, size_t n, double hz)
{
    double re = 0, im = 0, w = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double h = 0.5 - 0.5 * std::cos(PI2 * i / n);
        re += h * v[a + i] * std::cos(PI2 * hz * i / FS); im += h * v[a + i] * std::sin(PI2 * hz * i / FS); w += h;
    }
    return 2.0 * std::sqrt(re * re + im * im) / w;
}

// ------------------------------------------------------------------ movement
static void movement()
{
    std::printf("\n== movement (Lamp unless said)\n");
    for (float in : { 0.25f, 0.5f, 1.0f })
    {
        Settings s; s.speedHz = 4.0f; s.intensity = in;
        const Out o = render(s, 6.0, sine(1000, 0.1));
        const size_t a = o.gl.size() / 3, n = o.gl.size();
        float lo = 9, hi = 0, lor = 9, hir = 0, slo = 9, shi = 0;
        for (size_t i = a; i < n; ++i)
        {
            lo = std::min(lo, o.gl[i]); hi = std::max(hi, o.gl[i]); lor = std::min(lor, o.gr[i]); hir = std::max(hir, o.gr[i]);
            slo = std::min(slo, o.gl[i] + o.gr[i]); shi = std::max(shi, o.gl[i] + o.gr[i]);
        }
        // phase of each side at the LFO rate
        const double cps = 4.0 * 16.0 / FS;
        double re[2] = {}, im[2] = {};
        for (size_t i = a; i < n; ++i)
        {
            re[0] += o.gl[i] * std::cos(PI2 * cps * i); im[0] += o.gl[i] * std::sin(PI2 * cps * i);
            re[1] += o.gr[i] * std::cos(PI2 * cps * i); im[1] += o.gr[i] * std::sin(PI2 * cps * i);
        }
        double ph = std::fabs(std::atan2(im[0], re[0]) - std::atan2(im[1], re[1])) * 360.0 / PI2;
        if (ph > 180) ph = 360 - ph;
        const double depth = db(hi / lo), ripple = db(shi / slo);
        std::printf("Intensity %3.0f: L %.1f dB, R %.1f dB, L/R phase %.0f deg, L+R ripple %.2f dB\n",
                    in * 100, depth, db(hir / lor), ph, ripple);
        CHECK(depth > (in < 0.3f ? 1.5 : (in < 0.6f ? 4.0 : 14.0)), "depth %.1f", depth);
        CHECK(std::fabs(depth - db(hir / lor)) < 0.5, "sides differ");
        CHECK(ph > 170, "phase %.0f", ph);
        CHECK(ripple < 2.6, "ripple %.2f", ripple);
    }
    double prevDepth = 99;
    for (double hz : { 2.0, 5.0, 10.0 })
    {
        Settings s; s.speedHz = (float)hz; s.intensity = 1.0f;
        const Out o = render(s, 8.0, sine(1000, 0.05));
        const size_t a = o.gl.size() / 2, n = o.gl.size();
        float lo = 9, hi = 0;
        for (size_t i = a; i < n; ++i) { lo = std::min(lo, o.gl[i]); hi = std::max(hi, o.gl[i]); }
        const float t1 = lo + 0.1f * (hi - lo), t9 = lo + 0.9f * (hi - lo);
        double rise = 0, fall = 0; int nr = 0, nf = 0, from = -1, dir = 0;
        for (size_t i = a + 1; i < n; ++i)
        {
            const float x = o.gl[i], p = o.gl[i - 1];
            if (p <= t1 && x > t1) { from = (int)i; dir = 1; }
            if (p >= t9 && x < t9) { from = (int)i; dir = -1; }
            if (dir == 1 && x >= t9) { rise += (int)i - from; ++nr; dir = 0; }
            if (dir == -1 && x <= t1) { fall += (int)i - from; ++nf; dir = 0; }
        }
        rise *= 16000.0 / FS / std::max(1, nr); fall *= 16000.0 / FS / std::max(1, nf);
        const double depth = db(hi / lo);
        std::printf("%4.1f Hz: gain rise %.0f ms, fall %.0f ms (10-90 %%), depth %.1f dB\n", hz, rise, fall, depth);
        CHECK(nr > 0 && nf > 0, "no edges");
        CHECK(rise > fall * (hz < 3 ? 1.1 : 1.3), "not lopsided: %.1f %.1f", rise, fall);
        CHECK(depth < prevDepth + 0.1, "not softer when faster");
        CHECK(depth > 6.0, "gone at speed");
        prevDepth = depth;
    }
    // Slide dips, Mono moves both sides together
    for (int c : { 0, 1, 2 })
    {
        Settings on; on.circuit = c; on.intensity = 1.0f; on.speedHz = 4.0f; on.bark = 0.0f;
        Settings off = on; off.vibrato = false;
        const Out a = render(on, 6.0, sine(500, 0.1)), b = render(off, 6.0, sine(500, 0.1));
        const size_t x = a.L.size() / 3, y = a.L.size();
        const double side = db(std::sqrt((std::pow(rms(a.L, x, y), 2) + std::pow(rms(a.R, x, y), 2)) / 2) / rms(b.L, x, y));
        std::vector<float> ma(y), mb(y);
        for (size_t i = 0; i < y; ++i) { ma[i] = 0.5f * (a.L[i] + a.R[i]); mb[i] = 0.5f * (b.L[i] + b.R[i]); }
        const double mono = db(rms(ma, x, y) / rms(mb, x, y));
        float hi = 0, lo = 9, hi2 = 0, lo2 = 9;
        for (size_t i = a.gl.size() / 3; i < a.gl.size(); ++i)
        {
            const float sum = 0.5f * (a.gl[i] + a.gr[i]);
            hi = std::max(hi, sum); lo = std::min(lo, sum); hi2 = std::max(hi2, std::fabs(a.gl[i] - a.gr[i])); lo2 = std::min(lo2, a.gl[i]);
        }
        std::printf("%s full vibrato against off: each side %+.1f dB, mono sum %+.1f dB, mono-sum ripple %.1f dB, L-R up to %.2f\n",
                    c == 0 ? "Lamp " : c == 1 ? "Slide" : "Mono ", side, mono, db(hi / lo), hi2);
        CHECK(side > -2.5 && side < 2.5, "level %.1f", side);
        if (c == 0) CHECK(mono > -3.0 && mono < 2.0 && db(hi / lo) < 2.6, "lamp mono");
        if (c == 1) CHECK(db(hi / lo) > 2.0 && mono > -5.0, "slide must dip");
        if (c == 2) CHECK(hi2 < 1e-6f && db(hi / lo) > 14.0, "mono square");
    }
    // Width 0: both sides the same
    Settings s; s.width = 0.0f; s.intensity = 1.0f;
    const Out o = render(s, 3.0, sine(500, 0.1));
    float diff = 0; for (size_t i = 0; i < o.L.size(); ++i) diff = std::max(diff, std::fabs(o.L[i] - o.R[i]));
    std::printf("Width 0: largest L-R difference %g\n", (double)diff);
    CHECK(diff < 1e-6f, "width 0 not mono");
}

// ------------------------------------------------------------------ tone
static double gainAt(Settings s, double hz, double amp = 0.01)
{
    s.vibrato = false;
    const Out o = render(s, 0.6, sine(hz, amp));
    return db(tone(o.L, 8820, 16384, hz) / amp);
}

static void eqs()
{
    std::printf("\n== EQ (dB, small signal, Bark 0)\n");
    Settings flat; flat.bark = 0;
    const double f[] = { 40, 90, 250, 700, 1000, 2900, 6000, 10000 };
    auto row = [&](const char* name, Settings s) {
        std::printf("%-16s", name);
        for (double h : f) std::printf(" %6.1f", gainAt(s, h));
        std::printf("\n");
    };
    std::printf("%-16s", "Hz"); for (double h : f) std::printf(" %6.0f", h); std::printf("\n");
    for (int c = 0; c < 3; ++c)
    {
        Settings s = flat; s.circuit = c;
        row(c == 0 ? "Lamp flat" : c == 1 ? "Slide flat" : "Mono flat", s);
    }
    Settings s = flat; s.bass = 1; row("Bass 10", s); s.bass = 0; row("Bass 0", s);
    s = flat; s.treble = 1; row("Treble 10", s); s.treble = 0; row("Treble 0", s);
    s = flat; s.mids = 1; row("Mids +", s); s.mids = -1; row("Mids -", s);
    s = flat; s.sparkle = 1; row("Sparkle 100", s);
    s = flat; s.cabinet = 1; row("Cabinet 100", s);
    Settings a = flat, b = flat; a.bass = 1; b.bass = 0;
    const double br = gainAt(a, 40) - gainAt(b, 40);
    a = flat; b = flat; a.treble = 1; b.treble = 0;
    const double tr = gainAt(a, 10000) - gainAt(b, 10000);
    a = flat; b = flat; a.mids = 1; b.mids = -1;
    const double mr = gainAt(a, 700) - gainAt(b, 700);
    std::printf("range: bass %.1f dB at 40 Hz, treble %.1f dB at 10 kHz, mids %.1f dB at 700 Hz\n", br, tr, mr);
    CHECK(br > 22 && br < 32, "bass range");
    CHECK(tr > 20 && tr < 30, "treble range");
    CHECK(mr > 12.5 && mr < 15.5, "mids range");
    CHECK(std::fabs(gainAt(flat, 1000)) < 1.5, "flat gain at 1k %.1f", gainAt(flat, 1000));
}

// ------------------------------------------------------------------ distortion
static double thd(const std::vector<float>& v, double hz)
{
    const double f = tone(v, 8820, 32768, hz);
    double h = 0;
    for (int k = 2; k <= 8; ++k) { const double a = tone(v, 8820, 32768, hz * k); h += a * a; }
    return 100.0 * std::sqrt(h) / f;
}

static void distortion()
{
    std::printf("\n== THD at 220 Hz (%%) against input level (dBFS peak), Bark 25 / 100\n");
    for (int c = 0; c < 3; ++c)
    {
        double at12[2] = {};
        std::printf("%s", c == 0 ? "Lamp " : c == 1 ? "Slide" : "Mono ");
        int bi = 0;
        for (float bark : { 0.25f, 1.0f })
        {
            std::printf("  | bark %3.0f:", bark * 100);
            for (double lv : { -30.0, -18.0, -12.0, -6.0 })
            {
                Settings s; s.circuit = c; s.bark = bark; s.vibrato = false;
                const Out o = render(s, 1.0, sine(220, std::pow(10.0, lv / 20)));
                const double t = thd(o.L, 220);
                std::printf(" %d:%.2f", (int)lv, t);
                if (lv == -12.0) at12[bi] = t;
            }
            ++bi;
        }
        std::printf("\n");
        CHECK(at12[1] > at12[0] * 1.5, "Bark does nothing");
        CHECK(at12[0] < 12.0, "too dirty at Init");
    }
    // alias: a 5 kHz tone, Bark 100; the strongest thing below 4.5 kHz
    for (int c = 0; c < 3; ++c)
    {
        Settings s; s.circuit = c; s.bark = 1; s.vibrato = false;
        const Out o = render(s, 1.0, sine(5000, 0.25));
        double worst = 0;
        for (double h = 200; h < 4500; h += 50) worst = std::max(worst, tone(o.L, 8820, 16384, h));
        const double rel = db(worst / tone(o.L, 8820, 16384, 5000));
        std::printf("alias circuit %d, 5 kHz at -12 dBFS, Bark 100: %.0f dB\n", c, rel);
        CHECK(rel < -55, "alias %.0f", rel);
    }
}

// ------------------------------------------------------------------ clicks, sync, idle, safety
static double step(const std::vector<float>& v, size_t a, size_t b)
{
    double m = 0; for (size_t i = a + 2; i < b; ++i) m = std::max(m, std::fabs((double)v[i] - 2 * v[i - 1] + v[i - 2]));
    return m;
}

static void clicks()
{
    std::printf("\n== clicks: largest second difference on a 110 Hz sine (a clean one is %.5f)\n", 0.2 * std::pow(PI2 * 110 / FS, 2));
    auto run = [&](const char* name, Settings s, const std::function<void(Settings&, int)>& each) {
        const Out o = render(s, 3.0, sine(110, 0.2), 64, each);
        const double d = std::max(step(o.L, 4410, o.L.size()), step(o.R, 4410, o.R.size()));
        std::printf("%-22s %.4f\n", name, d);
        CHECK(d < 0.004, "click: %s", name);
    };
    Settings s; s.bark = 0.1f;
    const auto at = [](int p, double t) { return (int)(p / (FS * t)) & 1; };
    { Settings m = s; m.circuit = 2; m.intensity = 1; m.shape = 1; m.speedHz = 12; run("Mono square 12 Hz", m, nullptr); }
    { Settings m = s; m.intensity = 1; m.shape = 1; m.speedHz = 12; run("Lamp square 12 Hz", m, nullptr); }
    run("Circuit switching", s, [&](Settings& q, int p) { q.circuit = (int)(p / (FS * 0.23)) % 3; });
    run("Vibrato on / off", s, [&](Settings& q, int p) { q.vibrato = at(p, 0.21); });
    run("Engage on / off", s, [&](Settings& q, int p) { q.engage = at(p, 0.19); });
    run("Cabinet / Sparkle jumps", s, [&](Settings& q, int p) { q.cabinet = at(p, 0.17); q.sparkle = at(p, 0.31); });
    run("Bass / Treble jumps", s, [&](Settings& q, int p) { q.bass = at(p, 0.17); q.treble = at(p, 0.29); });
    { Settings m = s; m.key = true; m.intensity = 1; run("Key restarts", m, nullptr); }
}

static void rest()
{
    std::printf("\n== tempo, keys, idle, safety\n");
    {   // tempo lock over 60 s, 1/4 at 97.3 BPM, transport playing
        Settings s; s.sync = true; s.playing = true; s.bpm = 97.3; s.divQuarters = 1.0; s.intensity = 1;
        Engine e; e.prepare(FS);
        std::vector<float> l(256), r(256);
        double worst = 0;
        for (int p = 0; p < (int)(60 * FS); p += 256)
        {
            s.ppq = p * s.bpm / (60 * FS);
            std::fill(l.begin(), l.end(), 0.1f); r = l;
            e.process(s, l.data(), r.data(), l.data(), r.data(), 256);
            const double want = (p + 240) * s.bpm / (60 * FS);
            double d = e.lfoPhase() - (want - std::floor(want));
            d -= std::floor(d + 0.5);
            worst = std::max(worst, std::fabs(d));
        }
        std::printf("synced 1/4 at 97.3 BPM, 60 s: worst phase error %.5f of a turn\n", worst);
        CHECK(worst < 0.002, "drift");
    }
    {   // Key: a hit restarts the movement
        Settings s; s.key = true; s.speedHz = 3; s.intensity = 1;
        Engine e; e.prepare(FS);
        std::vector<float> l(64), r(64);
        double after = 9;
        for (int p = 0; p < 44100 * 2; p += 64)
        {
            const bool hit = p >= 50000;
            for (int i = 0; i < 64; ++i) l[(size_t)i] = r[(size_t)i] = hit ? 0.3f * std::sin((p + i) * 0.05f) : 0.0f;
            e.process(s, l.data(), r.data(), l.data(), r.data(), 64);
            if (p == 50000 / 64 * 64 + 6 * 64) after = e.lfoPhase();
        }
        std::printf("Key: phase 9 ms after a hit %.3f\n", after);
        CHECK(after < 0.04, "no restart");
    }
    {   // idle
        Settings s; const Out o = render(s, 2.0, [](int) { return 0.0f; });
        double pk = 0; for (size_t i = 0; i < o.L.size(); ++i) pk = std::max(pk, (double)std::fabs(o.L[i]));
        s.bark = 1; s.sparkle = 1; s.treble = 1;
        const Out q = render(s, 2.0, [](int) { return 0.0f; });
        double pk2 = 0; for (size_t i = 0; i < q.L.size(); ++i) pk2 = std::max(pk2, (double)std::fabs(q.L[i]));
        s.noise = 1; const Out n = render(s, 2.0, [](int) { return 0.0f; });
        std::printf("idle: Init %.0f dBFS, all bright %.0f dBFS, Noise 100 %.0f dBFS rms\n", db(pk), db(pk2), db(rms(n.L, 4410, n.L.size())));
        CHECK(pk < 1e-5 && pk2 < 1e-4, "idle noise");
    }
    {   // engage off is bit exact; Bend down changes nothing
        Settings s; s.engage = false;
        const Out o = render(s, 0.5, sine(333, 0.9));
        bool same = true; for (size_t i = 0; i < o.L.size(); ++i) same = same && o.L[i] == sine(333, 0.9)((int)i) && o.R[i] == o.L[i];
        CHECK(same, "bypass not bit exact");
        Settings a; a.bark = 0.5f; Settings b = a; b.hop = b.stuck = b.loose = b.audioLamp = b.mains = b.starve = 1; b.caps = 2;
        const Out x = render(a, 2.0, sine(333, 0.4)), y = render(b, 2.0, sine(333, 0.4));
        CHECK(x.L == y.L && x.R == y.R, "Bend down is not identical");
        std::printf("bypass bit exact, Bend down identical: checked\n");
    }
    {   // DC
        Settings s; s.bark = 1; const Out o = render(s, 4.0, sine(200, 0.5));
        double m = 0; for (size_t i = o.L.size() / 2; i < o.L.size(); ++i) m += o.L[i];
        m /= (double)(o.L.size() / 2);
        std::printf("DC at Bark 100: %.5f\n", m);
        CHECK(std::fabs(m) < 0.003, "DC");
    }
    {   // random stress, odd block sizes, rates, NaN in
        unsigned r = 7;
        auto rnd = [&]() { r = r * 1103515245u + 12345u; return (float)((r >> 8) & 0xffff) / 65535.0f; };
        Engine e; bool finite = true; double pk = 0;
        for (double fs : { 44100.0, 48000.0, 96000.0 })
        {
            e.prepare(fs);
            std::vector<float> l(512), rr(512);
            Settings s;
            for (int k = 0; k < 3000; ++k)
            {
                if (k % 7 == 0)
                {
                    s.treble = rnd(); s.bass = rnd(); s.speedHz = 1 + 11 * rnd(); s.intensity = rnd(); s.volume = 2 * rnd(); s.level = 4 * rnd();
                    s.vibrato = rnd() > .3f; s.engage = rnd() > .1f; s.circuit = (int)(rnd() * 2.99f); s.bark = rnd(); s.mids = 2 * rnd() - 1;
                    s.sparkle = rnd(); s.width = rnd(); s.shape = rnd(); s.cabinet = rnd(); s.sync = rnd() > .7f; s.playing = rnd() > .5f;
                    s.key = rnd() > .7f; s.noise = rnd(); s.mix = rnd(); s.bend = rnd() > .5f; s.hop = rnd(); s.stuck = rnd();
                    s.loose = rnd(); s.audioLamp = rnd(); s.mains = rnd(); s.starve = rnd(); s.caps = (int)(rnd() * 2.99f);
                }
                const int n = 1 + (int)(rnd() * 511);
                for (int i = 0; i < n; ++i) l[(size_t)i] = rr[(size_t)i] = k % 500 == 3 ? NAN : (rnd() - .5f) * 3.0f;
                e.process(s, l.data(), rr.data(), l.data(), rr.data(), n);
                for (int i = 0; i < n; ++i) if (s.engage) { finite = finite && std::isfinite(l[(size_t)i]) && std::isfinite(rr[(size_t)i]); if (finite && k % 7 > 2) pk = std::max(pk, (double)std::fabs(l[(size_t)i])); }
            }
        }
        std::printf("stress: finite %d, peak %.2f (input noise is +/-1.5)\n", (int)finite, pk);
        CHECK(finite, "not finite");
    }
    {   // CPU
        Settings s; s.cabinet = 1; s.sparkle = 1; s.mids = .5f; s.noise = .5f; s.intensity = 1; s.bark = .6f; s.key = true; s.bend = true; s.mains = .5f; s.loose = .5f;
        double best = 1e9; // best of several short runs, so a busy PC does not fail it
        for (int run = 0; run < 8; ++run)
        {
            const auto t0 = std::chrono::steady_clock::now();
            render(s, 4.0, sine(220, 0.3), 128);
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / 4.0);
        }
        std::printf("CPU, everything on: %.2f %% of one PC core at 44.1 kHz (best of 8)\n", best * 100);
        CHECK(best < 0.03, "CPU");
    }
}

// ------------------------------------------------------------------ demos: a decaying-sine electric piano
static void wav(const std::string& path, const Out& o)
{
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) { CHECK(false, "cannot write %s", path.c_str()); return; }
    const uint32_t n = (uint32_t)o.L.size(), bytes = n * 4;
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fputs("RIFF", f); u32(36 + bytes); std::fputs("WAVEfmt ", f); u32(16); u16(1); u16(2); u32(44100); u32(44100 * 4); u16(4); u16(16);
    std::fputs("data", f); u32(bytes);
    for (uint32_t i = 0; i < n; ++i)
        for (float v : { o.L[i], o.R[i] }) u16((uint16_t)(int16_t)std::lround(std::max(-1.0f, std::min(1.0f, v)) * 32767.0f));
    std::fclose(f);
}

static float piano(int i)
{
    static const double chords[4][4] = { { 146.83, 261.63, 349.23, 440.0 }, { 98.0, 246.94, 349.23, 440.0 },
                                         { 130.81, 246.94, 329.63, 392.0 }, { 110.0, 261.63, 329.63, 392.0 } };
    const int each = 88200;
    const int c = (i / each) % 4;
    const double t = (i % each) / FS;
    double v = 0;
    for (int k = 0; k < 4; ++k)
    {
        const double f = chords[c][k], e = std::exp(-t * (1.2 + f / 600));
        v += e * (std::sin(PI2 * f * t) + 0.35 * std::exp(-t * 3) * std::sin(PI2 * f * 2 * t) + 0.18 * std::exp(-t * 30) * std::sin(PI2 * f * 7.1 * t));
    }
    return (float)(v * 0.11 * std::min(1.0, t / 0.003) * std::min(1.0, (2.0 - t) / 0.02));
}

static void demos()
{
    MKDIR("build"); MKDIR("build/demos");
    Settings a; a.speedHz = speedOf(58);
    Settings b; b.speedHz = speedOf(62); b.intensity = .8f; b.bark = .6f; b.cabinet = .7f; b.bass = .58f;
    Settings c; c.circuit = 1; c.sparkle = .8f; c.speedHz = speedOf(40); c.intensity = .5f;
    Settings d; d.circuit = 2; d.intensity = .8f; d.speedHz = speedOf(70); d.cabinet = 1; d.bark = .4f;
    wav("build/demos/1_lamp.wav", render(a, 8.0, piano));
    wav("build/demos/2_lamp_bark_cabinet.wav", render(b, 8.0, piano));
    wav("build/demos/3_slide_sparkle.wav", render(c, 8.0, piano));
    wav("build/demos/4_mono_sixties.wav", render(d, 8.0, piano));
    std::printf("four demos in build/demos/\n");
}

int main()
{
    movement();
    eqs();
    distortion();
    clicks();
    rest();
    demos();
    std::printf(fails ? "dsp_test: %d FAILURES\n" : "dsp_test: all passed\n", fails);
    return fails ? 1 : 0;
}
