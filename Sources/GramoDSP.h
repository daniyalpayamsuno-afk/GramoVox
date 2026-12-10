#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace gramo
{
constexpr float pi = 3.14159265358979323846f;
constexpr std::size_t count = 8;
enum Parameter : std::size_t { era, tone, grain, drive, horn, surface, drift, mix };

struct ParameterInfo
{
    const char* id;
    const char* label;
    const char* unit;
    float low, high, initial;
};

inline constexpr std::array<ParameterInfo, count> parameters {{
    { "era",     "ERA",     "%",  0,   100, 50 },
    { "tone",    "TONE",    "%", -100, 100, -20 },
    { "grain",   "GRAIN",   "%",  0,   100, 25 },
    { "drive",   "DRIVE",   "dB", 0,    24, 6 },
    { "horn",    "HORN",    "%",  0,   100, 40 },
    { "surface", "SURFACE", "%",  0,   100, 10 },
    { "drift",   "DRIFT",   "%",  0,   100, 8 },
    { "mix",     "MIX",     "%",  0,   100, 100 }
}};

using Settings = std::array<float, count>;

inline constexpr Settings defaults {50, -20, 25, 6, 40, 10, 8, 100};
inline constexpr Settings reference {72, -35, 48, 9, 65, 22, 15, 100};
inline float normaliseSampleRate(double rate)
{
    return std::isfinite(rate) ? static_cast<float>(std::clamp(rate, 8000.0, 384000.0)) : 48000.0f;
}
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }

class Engine
{
public:
    void prepare(double rate, const Settings& initial = defaults, bool bypass = false)
    {
        sampleRate = normaliseSampleRate(rate);
        latency = static_cast<int>(std::ceil(sampleRate * .014f));
        delaySize = static_cast<std::size_t>(latency * 2 + 8);
        for (auto& channel : channels)
        {
            channel = {};
            channel.delay.resize(delaySize, 0.0f);
        }
        writePosition = 0;
        fade = alpha(.022f);
        attack = alpha(.007f);
        release = alpha(.085f);
        rumbleCoefficient = alpha(.027f);
        dustCoefficient = alpha(.0004f);
        dcCoefficient = alpha(.030f);
        smooth = target = sanitise(initial);
        bypassGain = bypass ? 0.0f : 1.0f;
        envelope = rumble = dust = crackle = randomMotion = slowPhase = fastPhase = 0.0f;
        randomState = 0x6654829bu;
        untilFilterUpdate = 0;
        updateFilters();
    }

    int latencySamples() const { return latency; }

    void reset(const Settings& initial, bool bypass)
    {
        for (auto& channel : channels)
        {
            std::fill(channel.delay.begin(), channel.delay.end(), 0.0f);
            channel.high.reset();
            channel.low.reset();
            channel.hornLow.reset();
            channel.hornHigh.reset();
            channel.diaphragm.reset();
            channel.dc = 0.0f;
        }
        writePosition = 0;
        smooth = target = sanitise(initial);
        envelope = rumble = dust = crackle = randomMotion = slowPhase = fastPhase = 0.0f;
        bypassGain = bypass ? 0.0f : 1.0f;
        untilFilterUpdate = 0;
        randomState = 0x6654829bu;
        updateFilters();
    }

    void set(const Settings& values) { target = sanitise(values); }

    void tick(float left, float right, int numChannels, bool bypass, float& outL, float& outR)
    {
        if (delaySize == 0)
        {
            outL = left;
            outR = right;
            return;
        }

        for (std::size_t i = 0; i < count; ++i)
        {
            smooth[i] += fade * (target[i] - smooth[i]);
            if (std::abs(target[i] - smooth[i]) < .00004f)
                smooth[i] = target[i];
        }
        const float bypassTarget = bypass ? 0.0f : 1.0f;
        bypassGain += fade * (bypassTarget - bypassGain);
        if (std::abs(bypassTarget - bypassGain) < .00004f)
            bypassGain = bypassTarget;

        if (--untilFilterUpdate <= 0)
        {
            updateFilters();
            untilFilterUpdate = 16;
        }

        const float intensity = smooth[era] * .01f;
        const float dryAmount = 1.0f-intensity;
        const float wetMix = smooth[mix] * .01f * (1.0f-dryAmount*dryAmount*dryAmount) * bypassGain;
        const float speed = smooth[drift] * .01f;
        const float spread = .91f * intensity * intensity;

        slowPhase = advance(slowPhase, .62f);
        fastPhase = advance(fastPhase, 5.37f);
        const float rnd = randomBipolar();
        randomMotion += (1.6f / sampleRate) * (rnd-randomMotion);
        const float motion = .7f*std::sin(slowPhase) + .18f*std::sin(fastPhase)
                           + .12f*std::sin(2.0f*slowPhase+.8f) + .9f*randomMotion;
        const float driftOffset = .0042f * sampleRate * (speed*speed) * intensity * motion;

        channels[0].delay[writePosition] = left;
        channels[1].delay[writePosition] = right;
        const float dryL = read(channels[0], static_cast<float>(latency));
        const float dryR = numChannels == 2 ? read(channels[1], static_cast<float>(latency)) : dryL;
        const float movedL = read(channels[0], static_cast<float>(latency) + driftOffset);
        const float movedR = numChannels == 2 ? read(channels[1], static_cast<float>(latency) + driftOffset) : movedL;
        const float mid = (movedL+movedR) * .5f;
        writePosition = (writePosition+1) % delaySize;

        const float signal = std::max(std::abs(movedL), std::abs(movedR));
        envelope += (signal>envelope ? attack : release) * (signal-envelope);
        dust += dustCoefficient * (rnd-dust);
        rumble += rumbleCoefficient * (rnd-rumble);
        crackle *= static_cast<float>(1.0 - 720.0 / sampleRate);
        const float surfaceAmount = smooth[surface] * .01f;
        const float chance = (2.0f+17.0f*surfaceAmount) / sampleRate;
        if (randomBipolar() > 1.0f-2.0f*chance)
            crackle += randomBipolar() * (.006f+.026f*surfaceAmount);
        const bool mayGenerate = !bypass && target[era] > 0 && target[surface] > 0 && target[mix] > 0;
        const float noiseGate = std::clamp((envelope-.0002f)*15.0f,0.0f,1.0f);
        const float texture = mayGenerate
            ? intensity*surfaceAmount*noiseGate*(.010f*dust+.17f*rumble+crackle) : 0.0f;
        if (!mayGenerate || noiseGate <= 0.0f)
            crackle = 0.0f;

        const float wetL = colour(channels[0],lerp(movedL,mid,spread), rnd)+texture;
        const float wetR = numChannels==2 ? colour(channels[1],lerp(movedR,mid,spread), rnd)+texture : wetL;
        outL = wetMix == 0.0f ? dryL : lerp(dryL,wetL,wetMix);
        outR = wetMix == 0.0f ? dryR : lerp(dryR,wetR,wetMix);
    }

private:
    struct SVF
    {
        float c1 = 1, c2 = 0, c3 = 0, k = 1, z1 = 0, z2 = 0;
        struct Outputs { float low, band, high; };

        void configure(float frequency, float damping, float sampleRate)
        {
            const auto g = std::tan(pi*std::min(frequency, sampleRate*.44f)/sampleRate);
            k = damping;
            c1 = 1.0f/(1.0f+g*(g+k));
            c2 = g*c1;
            c3 = g*c2;
        }
        void reset() { z1 = z2 = 0.0f; }

        Outputs step(float input)
        {
            const auto delta = input-z2;
            const auto band = c1*z1+c2*delta;
            const auto low = z2+c2*z1+c3*delta;
            z1 = 2*band-z1;
            z2 = 2*low-z2;
            return {low,band,input-k*band-low};
        }
    };

    struct Channel
    {
        std::vector<float> delay;
        SVF high, low, hornLow, hornHigh, diaphragm;
        float dc = 0.0f;
    };

    Settings sanitise(Settings values)
    {
        for (std::size_t i=0;i<count;++i)
            values[i] = std::isfinite(values[i])
                ? std::clamp(values[i],parameters[i].low,parameters[i].high) : parameters[i].initial;
        return values;
    }

    float alpha(float seconds) const { return 1-std::exp(-1/(seconds*sampleRate)); }
    float advance(float phase,float hz) const
    {
        phase += 2*pi*hz/sampleRate;
        return phase >= 2*pi ? phase-2*pi : phase;
    }
    float randomBipolar()
    {
        randomState ^= randomState << 13;
        randomState ^= randomState >> 17;
        randomState ^= randomState << 5;
        return static_cast<float>(randomState >> 8) * (2.0f / 16777215.0f)-1.0f;
    }
    float read(const Channel& channel, float delay) const
    {
        const auto whole=static_cast<std::size_t>(delay);
        const auto a=(writePosition+delaySize-whole)%delaySize;
        const auto b=a==0 ? delaySize-1 : a-1;
        return lerp(channel.delay[a],channel.delay[b],delay-static_cast<float>(whole));
    }
    void updateFilters()
    {
        const float e = smooth[era]*.01f;
        const float t = smooth[tone]*.01f;
        const float h = smooth[horn]*.01f;
        const float cutLow = lerp(22.0f, 228.0f, std::pow(e,.9f))*(1.0f+.08f*t);
        const float cutHigh = 18700.0f*std::pow(.155f,e) * std::pow(1.63f,t*e);
        saturationGain = std::pow(10.0f,smooth[drive]*e*.05f);
        const float push = smooth[drive]/24.0f;
        preCompressor = .21f*e+.32f*push*e;
        saturationBlend = e*(.20f+.66f*push);
        hornBlend = h*e;
        warmth = e*t;
        for (auto& channel : channels)
        {
            channel.high.configure(cutLow,1.414f,sampleRate);
            channel.low.configure(cutHigh,1.32f,sampleRate);
            channel.hornLow.configure(845+205*t, .82f, sampleRate);
            channel.hornHigh.configure(1880+320*t,1.14f,sampleRate);
            channel.diaphragm.configure(2260+290*t,1.35f,sampleRate);
        }
    }
    float colour(Channel& channel, float input, float noise)
    {
        auto x = channel.high.step(input).high;
        x = channel.low.step(x).low;
        const auto chest = channel.hornLow.step(x).band;
        const auto bell = channel.hornHigh.step(x).band;
        x += hornBlend*(.85f*chest+.52f*bell)+warmth*(.32f*bell-.26f*chest);
        const float micro = smooth[grain]*.01f*smooth[era]*.01f;
        const float diaphragm = channel.diaphragm.step(x).band;
        x += micro * ((.08f*noise+.15f*std::tanh(diaphragm*7.0f))*diaphragm);
        x /= 1.0f+preCompressor*envelope;
        const float biased = .17f*saturationBlend;
        const float shaped = (std::tanh(x*saturationGain+biased)-std::tanh(biased))
                           / std::sqrt(saturationGain);
        const float out = lerp(x,shaped,saturationBlend);
        channel.dc += dcCoefficient*(out-channel.dc);
        return out-channel.dc;
    }

    std::array<Channel,2> channels;
    Settings smooth = defaults, target = defaults;
    float sampleRate=48000, fade=0, attack=0, release=0, rumbleCoefficient=0,
          dustCoefficient=0, dcCoefficient=0, bypassGain=1, envelope=0, rumble=0,
          dust=0, crackle=0, randomMotion=0, slowPhase=0, fastPhase=0,
          saturationGain=1, preCompressor=0, saturationBlend=0, hornBlend=0, warmth=0;
    std::uint32_t randomState=0x6654829bu;
    std::size_t delaySize=0, writePosition=0;
    int latency=0, untilFilterUpdate=0;
};
}
