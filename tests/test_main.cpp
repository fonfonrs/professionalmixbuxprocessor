#include "dsp/Biquad.h"
#include "dsp/LevelMeter.h"
#include "dsp/MixBusChain.h"
#include <cmath>
#include <cstdio>
#include <limits>
#include <vector>

static int failures = 0;
#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                 \
        }                                                               \
    } while (0)

static bool near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

static std::vector<float> sineVec(int n, double fs, double f, double amp) {
    std::vector<float> v(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i)
        v[static_cast<size_t>(i)] = static_cast<float>(amp * std::sin(2.0 * mbp::kPi * f * i / fs));
    return v;
}

// ---------- LevelMeter ----------
static void testPeakOfConstantBlock() {
    mbp::LevelMeter m; m.prepare(48000.0);
    std::vector<float> d(512, 0.5f); const float* ch[1] = { d.data() };
    m.process(ch, 1, 512);
    CHECK(near(m.getPeak(), 0.5, 1e-6));
}
static void testRmsConvergesToDc() {
    mbp::LevelMeter m; m.prepare(48000.0);
    std::vector<float> d(512, 0.5f); const float* ch[1] = { d.data() };
    for (int i = 0; i < 400; ++i) m.process(ch, 1, 512);
    CHECK(near(m.getRms(), 0.5, 0.01));
}
static void testNonFiniteIgnored() {
    mbp::LevelMeter m; m.prepare(48000.0);
    std::vector<float> d(64, 0.25f);
    d[10] = std::numeric_limits<float>::quiet_NaN();
    d[20] = std::numeric_limits<float>::infinity();
    const float* ch[1] = { d.data() };
    m.process(ch, 1, 64);
    CHECK(std::isfinite(m.getPeak()) && std::isfinite(m.getRms()));
    CHECK(near(m.getPeak(), 0.25, 1e-6));
}
static void testStereoRms() {
    mbp::LevelMeter m; m.prepare(48000.0);
    std::vector<float> l(512, 0.5f), r(512, 0.0f);
    const float* ch[2] = { l.data(), r.data() };
    for (int i = 0; i < 400; ++i) m.process(ch, 2, 512);
    CHECK(near(m.getRms(), std::sqrt(0.125), 0.01));
}
static void testPeakDecays() {
    mbp::LevelMeter m; m.prepare(48000.0);
    std::vector<float> loud(512, 1.0f), quiet(512, 0.0f);
    const float* a[1] = { loud.data() }; const float* b[1] = { quiet.data() };
    m.process(a, 1, 512);
    for (int i = 0; i < 400; ++i) m.process(b, 1, 512);
    CHECK(m.getPeak() < 0.1f);
}

// ---------- Filtros ----------
static void testShelfGains() {
    const auto lo = mbp::design::lowShelf(48000.0, 120.0, 6.0);
    const double dc = (lo.b0 + lo.b1 + lo.b2) / (1.0 + lo.a1 + lo.a2);
    CHECK(near(dc, std::pow(10.0, 6.0 / 20.0), 1e-6));

    const auto hi = mbp::design::highShelf(48000.0, 8000.0, 6.0);
    const double nyq = (hi.b0 - hi.b1 + hi.b2) / (1.0 - hi.a1 + hi.a2);
    CHECK(near(nyq, std::pow(10.0, 6.0 / 20.0), 1e-6));
}
static void testCrossoverDc() {
    mbp::LR4Splitter s; s.setup(48000.0, 200.0, 2500.0);
    double lo = 0, mi = 0, hi = 0;
    for (int i = 0; i < 20000; ++i) s.process(1.0, lo, mi, hi);
    CHECK(near(lo, 1.0, 1e-3));
    CHECK(near(mi, 0.0, 1e-3));
    CHECK(near(hi, 0.0, 1e-3));
}

// ---------- Cadeia ----------
static void testNeutralIsIdentity(double fs) {
    mbp::MixBusChain ch; ch.prepare(fs);
    mbp::ChainSettings s; s.amount = 0.0f; s.multibandOn = false; s.limiterOn = false; s.width = 1.0f;
    ch.setSettings(s);
    const int n = 4096;
    auto L = sineVec(n, fs, 1000.0, 0.5), R = sineVec(n, fs, 700.0, 0.3);
    const auto inL = L, inR = R;
    ch.process(L.data(), R.data(), nullptr, nullptr, n);
    const int la = ch.latencySamples();
    double err = 0.0;
    for (int i = la; i < n; ++i) {
        err = std::max(err, std::fabs(double(L[i]) - double(inL[i - la])));
        err = std::max(err, std::fabs(double(R[i]) - double(inR[i - la])));
    }
    CHECK(err < 1e-5);
}
static void testAmountChangesSignal() {
    mbp::MixBusChain ch; ch.prepare(48000.0);
    mbp::ChainSettings s; s.amount = 1.0f; s.multibandOn = false; s.limiterOn = false;
    ch.setSettings(s);
    const int n = 4800;
    auto L = sineVec(n, 48000.0, 1000.0, 0.8), R = L;
    const auto inL = L;
    ch.process(L.data(), R.data(), nullptr, nullptr, n);
    double diff = 0.0;
    for (int i = 0; i < n - ch.latencySamples(); ++i)
        diff = std::max(diff, std::fabs(double(L[i + ch.latencySamples()]) - double(inL[i])));
    CHECK(diff > 0.01);
}
static void testWidthZeroIsMono() {
    mbp::MixBusChain ch; ch.prepare(48000.0);
    mbp::ChainSettings s; s.amount = 1.0f; s.width = 0.0f; s.multibandOn = false; s.limiterOn = false;
    ch.setSettings(s);
    const int n = 2048;
    auto L = sineVec(n, 48000.0, 1000.0, 0.5);
    auto R = sineVec(n, 48000.0, 2000.0, 0.3);
    ch.process(L.data(), R.data(), nullptr, nullptr, n);
    double maxDiff = 0.0;
    for (int i = 0; i < n; ++i) maxDiff = std::max(maxDiff, std::fabs(double(L[i]) - double(R[i])));
    CHECK(maxDiff < 1e-6);
}
static void testMonoCorrelation() {
    mbp::MixBusChain ch; ch.prepare(48000.0);
    mbp::ChainSettings s; s.amount = 0.0f; s.multibandOn = false; s.limiterOn = false;
    ch.setSettings(s);
    const int n = 48000;
    auto L = sineVec(n, 48000.0, 440.0, 0.3), R = L;
    ch.process(L.data(), R.data(), nullptr, nullptr, n);
    CHECK(ch.correlation() > 0.99f);
}
static void testMultibandBandsRespondToFrequency() {
    mbp::MixBusChain ch; ch.prepare(48000.0);
    mbp::ChainSettings s; s.amount = 2.0f; s.multibandOn = true; s.limiterOn = false;
    ch.setSettings(s);
    const int n = 48000;
    auto L = sineVec(n, 48000.0, 100.0, 0.5), R = L;
    ch.process(L.data(), R.data(), nullptr, nullptr, n);
    CHECK(ch.bandGainReductionDb(0) > 1.0f);   // LOW reage a 100 Hz
    CHECK(ch.bandGainReductionDb(2) < 0.5f);   // HIGH não reage
}
static void testSidechainExternalControlsDetection() {
    const int n = 48000;
    const double fs = 48000.0;
    // (a) INT: sinal principal baixo, sem gain reduction
    {
        mbp::MixBusChain ch; ch.prepare(fs);
        mbp::ChainSettings s; s.amount = 2.0f; s.multibandOn = true; s.limiterOn = false; s.sidechainExt = false;
        ch.setSettings(s);
        auto L = sineVec(n, fs, 100.0, 0.01), R = L;
        ch.process(L.data(), R.data(), nullptr, nullptr, n);
        CHECK(ch.bandGainReductionDb(0) < 0.5f);
    }
    // (b) EXT com sidechain alto: o detector reage mesmo com o principal baixo
    {
        mbp::MixBusChain ch; ch.prepare(fs);
        mbp::ChainSettings s; s.amount = 2.0f; s.multibandOn = true; s.limiterOn = false; s.sidechainExt = true;
        ch.setSettings(s);
        auto L = sineVec(n, fs, 100.0, 0.01), R = L;
        auto scL = sineVec(n, fs, 100.0, 0.5), scR = scL;
        ch.process(L.data(), R.data(), scL.data(), scR.data(), n);
        CHECK(ch.bandGainReductionDb(0) > 1.0f);
    }
    // (c) EXT com sidechain silencioso: principal alto não é comprimido
    {
        mbp::MixBusChain ch; ch.prepare(fs);
        mbp::ChainSettings s; s.amount = 2.0f; s.multibandOn = true; s.limiterOn = false; s.sidechainExt = true;
        ch.setSettings(s);
        auto L = sineVec(n, fs, 100.0, 0.5), R = L;
        std::vector<float> z(static_cast<size_t>(n), 0.0f);
        ch.process(L.data(), R.data(), z.data(), z.data(), n);
        CHECK(ch.bandGainReductionDb(0) < 0.5f);
    }
}
static void testLimiterCeiling() {
    mbp::MixBusChain ch; ch.prepare(48000.0);
    mbp::ChainSettings s; s.amount = 0.0f; s.multibandOn = false; s.limiterOn = true; s.limiterGainDb = 0.0f;
    ch.setSettings(s);
    const int n = 48000;
    auto L = sineVec(n, 48000.0, 1000.0, 2.0), R = L;
    ch.process(L.data(), R.data(), nullptr, nullptr, n);
    const double ceiling = mbp::dbToLin(mbp::MixBusChain::kCeilingDb);
    double maxOut = 0.0;
    for (int i = 0; i < n; ++i) maxOut = std::max(maxOut, std::fabs(double(L[i])));
    CHECK(maxOut <= ceiling + 1e-6);
    CHECK(ch.limiterGainReductionDb() > 3.0f);
}
static void testLimiterTransparentOnQuietDc() {
    mbp::MixBusChain ch; ch.prepare(48000.0);
    mbp::ChainSettings s; s.amount = 0.0f; s.multibandOn = false; s.limiterOn = true;
    ch.setSettings(s);
    const int n = 4800;
    std::vector<float> L(static_cast<size_t>(n), 0.5f), R = L;
    ch.process(L.data(), R.data(), nullptr, nullptr, n);
    CHECK(near(L[static_cast<size_t>(n - 1)], 0.5, 1e-3));
}
static void testNanInputIsSanitized() {
    mbp::MixBusChain ch; ch.prepare(48000.0);
    mbp::ChainSettings s; s.amount = 1.0f;
    ch.setSettings(s);
    std::vector<float> L(1024, 0.2f), R(1024, 0.2f);
    L[5] = std::numeric_limits<float>::quiet_NaN();
    R[7] = std::numeric_limits<float>::infinity();
    ch.process(L.data(), R.data(), nullptr, nullptr, 1024);
    bool finite = true;
    for (int i = 0; i < 1024; ++i) finite = finite && std::isfinite(L[i]) && std::isfinite(R[i]);
    CHECK(finite);
}

int main() {
    testPeakOfConstantBlock();
    testRmsConvergesToDc();
    testNonFiniteIgnored();
    testStereoRms();
    testPeakDecays();
    testShelfGains();
    testCrossoverDc();
    testNeutralIsIdentity(44100.0);
    testNeutralIsIdentity(48000.0);
    testNeutralIsIdentity(96000.0);
    testAmountChangesSignal();
    testWidthZeroIsMono();
    testMonoCorrelation();
    testMultibandBandsRespondToFrequency();
    testSidechainExternalControlsDetection();
    testLimiterCeiling();
    testLimiterTransparentOnQuietDc();
    testNanInputIsSanitized();

    if (failures == 0) { std::printf("All DSP tests passed\n"); return 0; }
    std::printf("%d test(s) failed\n", failures);
    return 1;
}
