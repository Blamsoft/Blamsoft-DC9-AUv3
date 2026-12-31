// Host-free checks for DC-9 render blocks, reset, parameters, and state.
//
// The overdrive DSP runs one sample at a time. Hosts still pass odd block
// sizes and split a block on parameter events. These tests lock:
//   * odd and non-multiple-of-64 blocks match a 1-sample render
//   * a parameter event that splits a block matches applying that event by hand
//   * an event stamped before the buffer does not read past the input
//   * a render larger than maximumFramesToRender is rejected
//   * a mono buffer does not touch a missing right channel
//   * reset() clears delay memory and keeps the host sample rate and parameters
//   * NaN and Inf parameters stay inside the published ranges
//   * parameter snapshots round-trip
//   * 44.1 / 48 / 88.2 / 96 kHz stay finite

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <vector>

#include "DC9DSPKernel.hpp"

static int g_fails = 0;

static void expect(bool ok, const char* msg) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        g_fails++;
    }
}

static void setup(DC9DSPKernel& k, double rate) {
    k.init(2, rate);
    k.maximumFramesToRender = 512;
    k.setParameter(DC9ParamTone, 5.5f);
    k.setParameter(DC9ParamDrive, 5.5f);
    k.setParameter(DC9ParamLevel, 7.5f);
    k.setParameter(DC9ParamMix, 100.0f);
    k.reset();
}

static void makeInput(std::vector<float>& L, std::vector<float>& R, int n, double rate) {
    L.resize(n);
    R.resize(n);
    for (int i = 0; i < n; i++) {
        L[i] = 0.45f * std::sin(2.0 * 3.141592653589793 * 220.0 * i / rate);
        R[i] = 0.30f * std::sin(2.0 * 3.141592653589793 * 330.0 * i / rate);
        if (i % 64 == 0) {
            L[i] = 0.8f;
        }
    }
}

struct Stereo {
    std::vector<float> L, R;
};

static bool finiteStereo(const Stereo& s) {
    for (size_t i = 0; i < s.L.size(); i++) {
        if (!std::isfinite(s.L[i]) || !std::isfinite(s.R[i])) {
            return false;
        }
    }
    return true;
}

static Stereo renderBlocks(const std::vector<float>& inL, const std::vector<float>& inR,
                           const std::vector<int>& blocks, DC9DSPKernel& k) {
    Stereo out;
    out.L.assign(inL.size(), -999.f);
    out.R.assign(inR.size(), -999.f);
    int pos = 0;
    for (int n : blocks) {
        AudioBufferList inSlice, outSlice;
        std::memset(&inSlice, 0, sizeof(inSlice));
        std::memset(&outSlice, 0, sizeof(outSlice));
        inSlice.mNumberBuffers = 2;
        inSlice.mBuffers[0].mNumberChannels = 1;
        inSlice.mBuffers[0].mData = const_cast<float*>(inL.data() + pos);
        inSlice.mBuffers[0].mDataByteSize = (UInt32)(n * sizeof(float));
        inSlice.mBuffers[1] = inSlice.mBuffers[0];
        inSlice.mBuffers[1].mData = const_cast<float*>(inR.data() + pos);
        outSlice.mNumberBuffers = 2;
        outSlice.mBuffers[0].mNumberChannels = 1;
        outSlice.mBuffers[0].mData = out.L.data() + pos;
        outSlice.mBuffers[0].mDataByteSize = (UInt32)(n * sizeof(float));
        outSlice.mBuffers[1] = outSlice.mBuffers[0];
        outSlice.mBuffers[1].mData = out.R.data() + pos;
        k.setBuffers(&inSlice, &outSlice);
        k.process((AUAudioFrameCount)n, 0);
        pos += n;
    }
    return out;
}

static std::vector<int> patternBlocks(int n, const int* pattern, int npat) {
    std::vector<int> blocks;
    int left = n;
    int i = 0;
    while (left > 0) {
        int take = pattern[i % npat];
        if (take > left) {
            take = left;
        }
        blocks.push_back(take);
        left -= take;
        i++;
    }
    return blocks;
}

static void checkIdentical(const Stereo& a, const Stereo& b, const char* name) {
    expect(a.L.size() == b.L.size(), name);
    bool ok = a.L.size() == b.L.size();
    for (size_t i = 0; ok && i < a.L.size(); i++) {
        if (a.L[i] != b.L[i] || a.R[i] != b.R[i]) {
            ok = false;
            std::fprintf(stderr, "  first mismatch at %zu (%g vs %g)\n", i, a.L[i], b.L[i]);
        }
    }
    expect(ok, name);
}

static void testOddBlocks() {
    const int N = 512;
    std::vector<float> inL, inR;
    makeInput(inL, inR, N, 44100.0);
    DC9DSPKernel reference;
    setup(reference, 44100.0);
    Stereo one = renderBlocks(inL, inR, std::vector<int>(N, 1), reference);
    expect(finiteStereo(one), "1-sample reference stays finite");

    const int sizes[8] = {1, 7, 13, 63, 64, 65, 137, 511};
    DC9DSPKernel k;
    setup(k, 44100.0);
    Stereo host = renderBlocks(inL, inR, patternBlocks(N, sizes, 8), k);
    expect(finiteStereo(host), "odd blocks stay finite");
    checkIdentical(one, host, "odd blocks match 1-sample reference");
}

struct Ev {
    int sample;
    AUParameterAddress address;
    float value;
    AUAudioFrameCount ramp;
};

static Stereo renderEvents(const std::vector<float>& inL, const std::vector<float>& inR,
                           const std::vector<int>& blocks, const std::vector<Ev>& events,
                           DC9DSPKernel& k) {
    Stereo out;
    out.L.assign(inL.size(), -999.f);
    out.R.assign(inR.size(), -999.f);
    int pos = 0;
    for (int n : blocks) {
        AURenderEvent storage[8];
        std::memset(storage, 0, sizeof(storage));
        int ne = 0;
        for (const Ev& e : events) {
            bool inBlock = e.sample >= pos && e.sample < pos + n;
            bool beforeFirst = pos == 0 && e.sample < 0;
            if ((inBlock || beforeFirst) && ne < 8) {
                storage[ne].parameter.head.eventType = AURenderEventParameterRamp;
                storage[ne].parameter.head.eventSampleTime = e.sample;
                storage[ne].parameter.parameterAddress = e.address;
                storage[ne].parameter.value = e.value;
                storage[ne].parameter.rampDurationSampleFrames = e.ramp;
                ne++;
            }
        }
        for (int i = 0; i < ne; i++) {
            storage[i].parameter.head.next = (i + 1 < ne) ? &storage[i + 1] : nullptr;
        }
        AudioBufferList inSlice, outSlice;
        std::memset(&inSlice, 0, sizeof(inSlice));
        std::memset(&outSlice, 0, sizeof(outSlice));
        inSlice.mNumberBuffers = 2;
        inSlice.mBuffers[0].mNumberChannels = 1;
        inSlice.mBuffers[0].mData = const_cast<float*>(inL.data() + pos);
        inSlice.mBuffers[0].mDataByteSize = (UInt32)(n * sizeof(float));
        inSlice.mBuffers[1] = inSlice.mBuffers[0];
        inSlice.mBuffers[1].mData = const_cast<float*>(inR.data() + pos);
        outSlice.mNumberBuffers = 2;
        outSlice.mBuffers[0].mNumberChannels = 1;
        outSlice.mBuffers[0].mData = out.L.data() + pos;
        outSlice.mBuffers[0].mDataByteSize = (UInt32)(n * sizeof(float));
        outSlice.mBuffers[1] = outSlice.mBuffers[0];
        outSlice.mBuffers[1].mData = out.R.data() + pos;
        k.setBuffers(&inSlice, &outSlice);
        AudioTimeStamp ts;
        std::memset(&ts, 0, sizeof(ts));
        ts.mSampleTime = pos;
        k.processWithEvents(&ts, (AUAudioFrameCount)n, ne ? &storage[0] : nullptr);
        pos += n;
    }
    return out;
}

static void testEvents() {
    const int N = 256;
    std::vector<float> inL, inR;
    makeInput(inL, inR, N, 44100.0);
    std::vector<Ev> events = {
        {10, DC9ParamMix, 0.f, 0},
        {13, DC9ParamDrive, 0.f, 0},
        {65, DC9ParamTone, 8.f, 32},
        {137, DC9ParamLevel, 2.f, 16},
    };
    DC9DSPKernel whole;
    setup(whole, 44100.0);
    Stereo one = renderEvents(inL, inR, {N}, events, whole);

    const int mixPat[4] = {1, 7, 13, 65};
    DC9DSPKernel split;
    setup(split, 44100.0);
    Stereo host = renderEvents(inL, inR, patternBlocks(N, mixPat, 4), events, split);
    expect(finiteStereo(host), "automation splits stay finite");
    checkIdentical(one, host, "odd blocks with sample-accurate events match one render");
    expect(whole.getParameter(DC9ParamLevel) == 2.f, "last automation value is the parameter goal");
}

static void testPastEventDoesNotReadPastBlock() {
    const int N = 37;
    std::vector<float> inL, inR;
    makeInput(inL, inR, N, 44100.0);
    DC9DSPKernel k;
    setup(k, 44100.0);
    std::vector<Ev> events = {
        {-5, DC9ParamMix, 0.f, 0},
    };
    Stereo host = renderEvents(inL, inR, {N}, events, k);
    expect(finiteStereo(host), "event stamped before the buffer stays inside the block");
    expect(k.getParameter(DC9ParamMix) == 0.f, "past event is still applied");
}

static void testRejectsTooManyFrames() {
    DC9DSPKernel k;
    setup(k, 44100.0);
    k.maximumFramesToRender = 512;
    std::vector<float> inL(513), inR(513), outL(513, 42.f), outR(513, 42.f);
    for (int i = 0; i < 513; i++) {
        inL[i] = 0.2f;
        inR[i] = -0.2f;
    }
    AudioBufferList inBl, outBl;
    std::memset(&inBl, 0, sizeof(inBl));
    std::memset(&outBl, 0, sizeof(outBl));
    inBl.mNumberBuffers = 2;
    inBl.mBuffers[0].mNumberChannels = 1;
    inBl.mBuffers[0].mData = inL.data();
    inBl.mBuffers[0].mDataByteSize = 513 * sizeof(float);
    inBl.mBuffers[1] = inBl.mBuffers[0];
    inBl.mBuffers[1].mData = inR.data();
    outBl.mNumberBuffers = 2;
    outBl.mBuffers[0].mNumberChannels = 1;
    outBl.mBuffers[0].mData = outL.data();
    outBl.mBuffers[0].mDataByteSize = 513 * sizeof(float);
    outBl.mBuffers[1] = outBl.mBuffers[0];
    outBl.mBuffers[1].mData = outR.data();
    k.setBuffers(&inBl, &outBl);
    k.process(513, 0);
    expect(k.testExceeded(), "frameCount above maximumFramesToRender is rejected");
    expect(outL[0] == 42.f && outR[0] == 42.f, "rejected render does not write output");
}

static void testMonoBuffer() {
    DC9DSPKernel k;
    setup(k, 44100.0);
    const int N = 32;
    std::vector<float> inL(N), outL(N, -1.f);
    for (int i = 0; i < N; i++) {
        inL[i] = 0.25f;
    }
    AudioBufferList inBl, outBl;
    std::memset(&inBl, 0, sizeof(inBl));
    std::memset(&outBl, 0, sizeof(outBl));
    inBl.mNumberBuffers = 1;
    inBl.mBuffers[0].mNumberChannels = 1;
    inBl.mBuffers[0].mData = inL.data();
    inBl.mBuffers[0].mDataByteSize = (UInt32)(N * sizeof(float));
    outBl.mNumberBuffers = 1;
    outBl.mBuffers[0].mNumberChannels = 1;
    outBl.mBuffers[0].mData = outL.data();
    outBl.mBuffers[0].mDataByteSize = (UInt32)(N * sizeof(float));
    k.setBuffers(&inBl, &outBl);
    k.process((AUAudioFrameCount)N, 0);
    bool finite = true;
    bool wrote = false;
    for (int i = 0; i < N; i++) {
        if (!std::isfinite(outL[i])) {
            finite = false;
        }
        if (outL[i] != -1.f) {
            wrote = true;
        }
    }
    expect(finite, "mono render stays finite");
    expect(wrote, "mono render writes the left channel");
}

static float peakAbs(const std::vector<float>& samples) {
    float peak = 0.f;
    for (float sample : samples) {
        float mag = std::fabs(sample);
        if (mag > peak) {
            peak = mag;
        }
    }
    return peak;
}

static void testResetKeepsRateAndParameters() {
    const int N = 128;
    std::vector<float> inL, inR;
    makeInput(inL, inR, N, 48000.0);
    DC9DSPKernel k;
    setup(k, 48000.0);
    k.setParameter(DC9ParamDrive, 9.0f);
    Stereo loud = renderBlocks(inL, inR, {N}, k);
    expect(finiteStereo(loud), "pre-reset render stays finite");
    expect(peakAbs(loud.L) > 0.01f, "pre-reset render is not silent");

    k.reset();
    expect(k.testSampleRate() == 48000.f, "reset keeps the host sample rate");
    expect(k.getParameter(DC9ParamDrive) == 9.0f, "reset keeps the drive parameter");
    expect(k.getParameter(DC9ParamTone) == 5.5f, "reset keeps the tone parameter");

    std::vector<float> silentL(N, 0.f), silentR(N, 0.f);
    Stereo after = renderBlocks(silentL, silentR, {N}, k);
    expect(finiteStereo(after), "post-reset silence stays finite");
    expect(peakAbs(after.L) < 0.05f && peakAbs(after.R) < 0.05f, "reset clears delay energy");
}

static void testSampleRates() {
    const double rates[] = {44100.0, 48000.0, 88200.0, 96000.0};
    for (double rate : rates) {
        const int N = 128;
        std::vector<float> inL, inR;
        makeInput(inL, inR, N, rate);
        DC9DSPKernel k;
        setup(k, rate);
        Stereo out = renderBlocks(inL, inR, {N}, k);
        expect(finiteStereo(out), "sample rate render stays finite");
        expect(k.testSampleRate() == (float)rate, "init keeps the requested sample rate");
        k.reset();
        expect(k.testSampleRate() == (float)rate, "reset keeps the requested sample rate");
    }
}

static void testNonFiniteParameters() {
    DC9DSPKernel k;
    setup(k, 44100.0);
    k.setParameter(DC9ParamTone, std::numeric_limits<float>::quiet_NaN());
    k.setParameter(DC9ParamDrive, std::numeric_limits<float>::infinity());
    k.setParameter(DC9ParamLevel, -std::numeric_limits<float>::infinity());
    k.setParameter(DC9ParamMix, std::numeric_limits<float>::quiet_NaN());
    expect(k.getParameter(DC9ParamTone) == 0.f, "NaN tone clamps to the low bound");
    expect(k.getParameter(DC9ParamDrive) == 11.f, "Inf drive clamps to the high bound");
    expect(k.getParameter(DC9ParamLevel) == 0.f, "-Inf level clamps to the low bound");
    expect(k.getParameter(DC9ParamMix) == 0.f, "NaN mix clamps to the low bound");

    const int N = 64;
    std::vector<float> inL, inR;
    makeInput(inL, inR, N, 44100.0);
    Stereo out = renderBlocks(inL, inR, {N}, k);
    expect(finiteStereo(out), "render after non-finite parameters stays finite");
}

static void testParameterSnapshot() {
    DC9DSPKernel k;
    setup(k, 44100.0);
    k.setParameter(DC9ParamTone, 2.0f);
    k.setParameter(DC9ParamDrive, 8.0f);
    k.setParameter(DC9ParamLevel, 3.0f);
    k.setParameter(DC9ParamMix, 40.0f);
    float tone = k.getParameter(DC9ParamTone);
    float drive = k.getParameter(DC9ParamDrive);
    float level = k.getParameter(DC9ParamLevel);
    float mix = k.getParameter(DC9ParamMix);

    k.setParameter(DC9ParamTone, 11.0f);
    k.setParameter(DC9ParamDrive, 0.0f);
    k.setParameter(DC9ParamLevel, 11.0f);
    k.setParameter(DC9ParamMix, 0.0f);
    k.setParameter(DC9ParamTone, tone);
    k.setParameter(DC9ParamDrive, drive);
    k.setParameter(DC9ParamLevel, level);
    k.setParameter(DC9ParamMix, mix);

    expect(k.getParameter(DC9ParamTone) == 2.0f, "tone snapshot restores");
    expect(k.getParameter(DC9ParamDrive) == 8.0f, "drive snapshot restores");
    expect(k.getParameter(DC9ParamLevel) == 3.0f, "level snapshot restores");
    expect(k.getParameter(DC9ParamMix) == 40.0f, "mix snapshot restores");
}

int main() {
    testOddBlocks();
    testEvents();
    testPastEventDoesNotReadPastBlock();
    testRejectsTooManyFrames();
    testMonoBuffer();
    testResetKeepsRateAndParameters();
    testSampleRates();
    testNonFiniteParameters();
    testParameterSnapshot();
    if (g_fails) {
        std::fprintf(stderr, "%d kernel checks failed\n", g_fails);
        return 1;
    }
    std::printf("all kernel block checks passed\n");
    return 0;
}
