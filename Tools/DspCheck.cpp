#include "../Sources/FactoryPresets.h"
#include "../Sources/Spectrum.h"
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>

namespace
{
void require(bool condition,const char* message)
{
    if(!condition) throw std::runtime_error(message);
}

float rmsAt(float frequency,const gramo::Settings& setting)
{
    gramo::Engine engine;
    engine.prepare(48000,setting);
    double sum=0;
    for(int i=0;i<24000;++i)
    {
        float l=0,r=0;
        const auto x=.2f*std::sin(2*gramo::pi*frequency*static_cast<float>(i)/48000.0f);
        engine.tick(x,x,1,false,l,r);
        if(i>=12000)
            sum+=l*l;
    }
    return static_cast<float>(std::sqrt(sum/12000));
}

void checkAudio()
{
    for(const double sampleRate : {8000.0,44100.0,48000.0,96000.0,192000.0})
    for(int variant=0;variant<3;++variant)
    {
        auto values=gramo::reference;
        values[gramo::surface]=100;
        if(variant==0) values[gramo::era]=0;
        if(variant==1) values[gramo::mix]=0;
        gramo::Engine engine;
        engine.prepare(sampleRate,values,variant==2);
        for(int i=0;i<engine.latencySamples()+250;++i)
        {
            float l=0,r=0;
            engine.tick(i==0?.33f:0.0f,i==0?-.11f:0.0f,2,variant==2,l,r);
            require(l==(i==engine.latencySamples()?.33f:0.0f),"Dry/bypass latency or noise mismatch (left)");
            require(r==(i==engine.latencySamples()?-.11f:0.0f),"Dry/bypass latency or noise mismatch (right)");
        }
    }
    const gramo::Settings maximum {100,100,100,24,100,100,100,100};
    for(double sampleRate : {8000.0,44100.0,48000.0,96000.0,192000.0})
    {
        gramo::Engine engine;
        engine.prepare(sampleRate,maximum);
        for(int i=0;i<65536;++i)
        {
            if(i==24000) engine.set(gramo::defaults);
            const auto v=i>48000?0.0f:.72f*std::sin(static_cast<float>(i)*.1449f);
            float l=0,r=0;
            engine.tick(v,-.2f*v,2,false,l,r);
            require(std::isfinite(l) && std::isfinite(r) && std::abs(l)<2.0f && std::abs(r)<2.0f,
                    "Unbounded output during extreme processing or automation");
        }
    }
    auto narrowed=gramo::reference;
    narrowed[gramo::surface]=0;
    const auto mid=rmsAt(900,narrowed);
    const auto highs=rmsAt(13000,narrowed);
    const auto lows=rmsAt(35,narrowed);
    require(mid>.04f && highs<mid*.30f && lows<mid*.30f,"Expected historical band limiting");
    auto warm=narrowed;
    warm[gramo::tone]=-100;
    auto bright=warm;
    bright[gramo::tone]=100;
    require(rmsAt(6500,bright)>rmsAt(6500,warm)*1.6f,"Tone polarity incorrect");
    auto unhorned=narrowed;
    unhorned[gramo::horn]=0;
    auto horned=unhorned;
    horned[gramo::horn]=100;
    require(rmsAt(845,horned)>rmsAt(845,unhorned)*1.13f,"Horn resonance should raise presence");
    gramo::Engine clean,noisy;
    auto surface=narrowed;
    surface[gramo::surface]=100;
    clean.prepare(48000,narrowed);
    noisy.prepare(48000,surface);
    float difference=0,l=0,r=0,n=0,q=0;
    for(int i=0;i<80000;++i)
    {
        const auto v=i<40000 ? .2f*std::sin(.076f*static_cast<float>(i)) : 0.0f;
        clean.tick(v,v,1,false,l,r);
        noisy.tick(v,v,1,false,n,q);
        if(i<40000) difference+=std::abs(l-n);
    }
    require(difference>.1f,"Surface should generate audible texture under signal");
    require(std::abs(l-n)<1e-8f,"Surface should close on silence");
    std::set<std::string> names;
    std::set<gramo::Settings> patches;
    for(const auto& preset : gramo::factory)
    {
        require(names.insert(preset.name).second,"Duplicate preset name");
        require(patches.insert(preset.values).second,"Duplicate preset values");
        for(std::size_t k=0;k<gramo::count;++k)
            require(preset.values[k]>=gramo::parameters[k].low && preset.values[k]<=gramo::parameters[k].high,
                    "Preset value outside parameter range");
    }
    gramo::SpectrumBridge capture;
    gramo::Spectrum::Frame a {},b {};
    for(unsigned i=0;i<gramo::SpectrumBridge::ringSize+3;++i)
        capture.push(static_cast<float>(i),-static_cast<float>(i));
    require(capture.copyLatest(a,b),"FFT ring did not transfer a frame");
    require(a.back()==8191 && b.back()==-8191,"FFT ring returned wrong or torn samples");
    require(!capture.copyLatest(a,b),"FFT ring replayed a frame");
    std::cout<<"Dry null, aligned bypass, mono/stereo extremes, bandwidth, Tone, Horn, surface, 50 presets and FFT FIFO passed\n";
    std::cout<<"RMS at 35 / 900 / 13000 Hz: "<<lows<<" / "<<mid<<" / "<<highs<<"\n";
}

void checkSampleRateHandling()
{
    const auto infinity=std::numeric_limits<double>::infinity();
    for(const auto rate : {std::numeric_limits<double>::quiet_NaN(),infinity,-infinity})
    {
        require(gramo::normaliseSampleRate(rate)==48000.0f,"Invalid sample rate must fall back to 48 kHz");
        gramo::Engine engine;
        engine.prepare(rate);
        require(engine.latencySamples()==672,"Invalid sample rate produced an incorrect latency");
        for(int i=0;i<=engine.latencySamples();++i)
        {
            float left=0,right=0;
            engine.tick(i==0?.25f:0.0f,i==0?-.25f:0.0f,2,false,left,right);
            require(std::isfinite(left)&&std::isfinite(right),"Invalid sample rate produced non-finite audio");
        }
    }

    gramo::Spectrum::Frame impulse {};
    impulse[0]=1.0f;
    for(const auto rate : {std::numeric_limits<float>::quiet_NaN(),
                           std::numeric_limits<float>::infinity(),
                           -std::numeric_limits<float>::infinity()})
        for(const auto value : gramo::Spectrum::measure(impulse,rate))
            require(std::isfinite(value),"Invalid sample rate produced a non-finite spectrum");

    std::cout<<"Non-finite sample-rate fallback passed\n";
}

void exportSpectra(const char* destination,const gramo::Settings& settings)
{
    // Recorded evidence of the engine, excited by a reproducible broadband two-formant source.
    constexpr int n=gramo::Spectrum::frameSize;
    gramo::Spectrum::Frame dry {}, wet {};
    for(int k=3;k<700;++k)
    {
        const float f=48000.0f*static_cast<float>(k)/n;
        const float logf=std::log(f);
        const auto formant=[logf](float center,float width)
        {
            const auto d=(logf-std::log(center))/width;
            return std::exp(-.5f*d*d);
        };
        const auto amp=(.006f*formant(148,.32f)+.035f*formant(338,.34f)+.015f*formant(645,.27f)
                      +.061f*formant(1980,.32f)+.012f*formant(3790,.28f)+.009f*formant(6450,.36f)
                      +.004f*formant(10900,.48f))*(.72f+.28f*std::sin(static_cast<float>(k)*3.212f));
        const float phase=std::sin(static_cast<float>(k)*137.51f)*gramo::pi;
        for(int i=0;i<n;++i)
            dry[static_cast<std::size_t>(i)]+=amp*std::sin(2*gramo::pi*static_cast<float>(k*i)/n+phase);
    }
    float maximum=0;
    for(auto x : dry) maximum=std::max(maximum,std::abs(x));
    for(auto& x : dry) x*=.78f/maximum;
    gramo::Engine engine;
    engine.prepare(48000,settings);
    for(int a=0;a<12;++a)
    for(int i=0;i<n;++i)
    {
        float l=0,r=0;
        const auto x=dry[static_cast<std::size_t>(i)];
        engine.tick(x,x,1,false,l,r);
        wet[static_cast<std::size_t>(i)]=l;
    }
    const auto before=gramo::Spectrum::measure(dry,48000);
    const auto after=gramo::Spectrum::measure(wet,48000);
    std::ofstream out(destination);
    require(static_cast<bool>(out),"Cannot open preview spectrum file");
    const auto emit=[&out](const auto& spectrum)
    {
        out<<'[';
        for(std::size_t i=0;i<spectrum.size();++i)
        {
            if(i!=0) out<<',';
            out<<spectrum[i];
        }
        out<<']';
    };
    out<<"{\"in\":";
    emit(before);
    out<<",\"out\":";
    emit(after);
    out<<"}\n";
    require(static_cast<bool>(out),"Cannot write preview spectrum file");
}
}

int main(int argc,char** argv)
{
    try
    {
        checkAudio();
        checkSampleRateHandling();
        if(argc>=2)
            exportSpectra(argv[1],gramo::reference);
        if(argc>=3)
            exportSpectra(argv[2],{100,100,100,24,100,100,100,100});
        return 0;
    }
    catch(const std::exception& failure)
    {
        std::cerr<<failure.what()<<'\n';
        return 1;
    }
}
