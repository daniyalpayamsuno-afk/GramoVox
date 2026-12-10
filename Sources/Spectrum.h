#pragma once

#include "GramoDSP.h"
#include <atomic>
#include <complex>

namespace gramo
{
struct Spectrum
{
    static constexpr int frameSize=2048, displayBins=152;
    using Frame = std::array<float,frameSize>;
    using Curve = std::array<float,displayBins>;

    // Called on the GUI thread or in the offline reference renderer.
    static Curve measure(const Frame& input,float rate)
    {
        rate = normaliseSampleRate(rate);
        std::array<std::complex<float>,frameSize> spectrum;
        float peak=0.0f;
        for (int i=0;i<frameSize;++i)
        {
            const auto sample=input[static_cast<std::size_t>(i)];
            peak=std::max(peak,std::abs(sample));
            const float taper=.5f-.5f*std::cos(2*pi*static_cast<float>(i)/(frameSize-1));
            spectrum[static_cast<std::size_t>(i)]=sample*taper;
        }
        Curve result {};
        if (peak<.000014f)
            return result;
        for (int i=1,j=0;i<frameSize;++i)
        {
            int bit=frameSize>>1;
            for (;j&bit;bit>>=1)
                j^=bit;
            j^=bit;
            if (i<j)
                std::swap(spectrum[static_cast<std::size_t>(i)],spectrum[static_cast<std::size_t>(j)]);
        }
        for (int length=2;length<=frameSize;length*=2)
        {
            const auto phase=-2*pi/static_cast<float>(length);
            const std::complex<float> base {std::cos(phase),std::sin(phase)};
            for (int start=0;start<frameSize;start+=length)
            {
                std::complex<float> rotation {1,0};
                for (int k=0;k<length/2;++k)
                {
                    const auto a=static_cast<std::size_t>(start+k);
                    const auto b=a+static_cast<std::size_t>(length/2);
                    const auto lower=spectrum[b]*rotation;
                    spectrum[b]=spectrum[a]-lower;
                    spectrum[a]+=lower;
                    rotation*=base;
                }
            }
        }
        const float high=std::min(16000.0f,rate*.44f);
        const float ratio=high/55.0f;
        for (int i=0;i<displayBins;++i)
        {
            const float unit=static_cast<float>(i)/(displayBins-1);
            const float center=55.0f*std::pow(ratio,unit)*frameSize/rate;
            const auto first=std::max(1,static_cast<int>(std::floor(center*.80f)));
            const auto last=std::min(frameSize/2-1,static_cast<int>(std::ceil(center*1.25f)));
            float energy=0.0f, weights=0.0f;
            for (int k=first;k<=last;++k)
            {
                const float f=static_cast<float>(k);
                const float weight=std::max(.02f,1-std::abs(f-center)/std::max(2.0f,.26f*center));
                energy+=weight*std::norm(spectrum[static_cast<std::size_t>(k)]);
                weights+=weight;
            }
            const auto amp=std::sqrt(energy/std::max(weights,1.0f))*4.0f/frameSize;
            result[static_cast<std::size_t>(i)]=std::clamp((20*std::log10(std::max(amp,1e-8f))+82)/76,0.0f,1.0f);
        }
        auto smoothed=result;
        for (std::size_t i=2;i+2<result.size();++i)
            smoothed[i]=(.10f*result[i-2]+.22f*result[i-1]+.36f*result[i]+.22f*result[i+1]+.10f*result[i+2]);
        return smoothed;
    }
};

class SpectrumBridge
{
public:
    enum : unsigned { ringSize=8192, mask=ringSize-1 };
    struct Pair { float dry, wet; };

    void enable(bool shouldCapture) { active.store(shouldCapture,std::memory_order_relaxed); }
    bool enabled() const { return active.load(std::memory_order_relaxed); }

    void push(float dry, float wet)
    {
        const auto current=write.load(std::memory_order_relaxed);
        if (current-read.load(std::memory_order_acquire)<ringSize)
        {
            data[current&mask]={dry,wet};
            write.store(current+1,std::memory_order_release);
        }
    }

    bool copyLatest(Spectrum::Frame& dry,Spectrum::Frame& wet)
    {
        const auto current=read.load(std::memory_order_relaxed);
        const auto end=write.load(std::memory_order_acquire);
        if (end-current<static_cast<unsigned>(Spectrum::frameSize))
            return false;
        const auto start=end-Spectrum::frameSize;
        for (unsigned i=0;i<static_cast<unsigned>(Spectrum::frameSize);++i)
        {
            const auto& sample=data[(start+i)&mask];
            dry[i]=sample.dry;
            wet[i]=sample.wet;
        }
        read.store(end,std::memory_order_release);
        return true;
    }

private:
    std::array<Pair,ringSize> data {};
    alignas(64) std::atomic<unsigned> write{0};
    alignas(64) std::atomic<unsigned> read{0};
    std::atomic<bool> active{false};
};
}
