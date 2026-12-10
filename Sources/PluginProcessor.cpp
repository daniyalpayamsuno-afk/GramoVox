#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
constexpr auto stateType="GramoVoxState";
constexpr auto presetKey="presetName";
constexpr auto bypassId="bypass";
}

GramoProcessor::GramoProcessor()
    : AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true)
                                     .withOutput("Output",juce::AudioChannelSet::stereo(),true)),
      parameters(*this,nullptr,stateType,makeLayout())
{
    for (std::size_t i=0;i<raw.size();++i)
        raw[i]=parameters.getRawParameterValue(gramo::parameters[i].id);
    bypass=parameters.getRawParameterValue(bypassId);
}

juce::AudioProcessorValueTreeState::ParameterLayout GramoProcessor::makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& p : gramo::parameters)
    {
        const auto unit=juce::String(p.unit);
        auto attributes=juce::AudioParameterFloatAttributes()
            .withLabel(unit)
            .withStringFromValueFunction([unit](float value,int length)
            {
                auto result=juce::String(value, std::abs(value-std::round(value))<.045f ? 0 : 1)
                    +(unit=="%" ? "" : " ")+unit;
                return length>0 ? result.substring(0,length) : result;
            })
            .withValueFromStringFunction([](const juce::String& value) { return value.getFloatValue(); });
        layout.add(std::make_unique<juce::AudioParameterFloat>
            (juce::ParameterID{p.id,1},p.label,juce::NormalisableRange<float>(p.low,p.high,.1f),p.initial,attributes));
    }
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{bypassId,1},"Bypass",false));
    return layout;
}

bool GramoProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto out=layouts.getMainOutputChannelSet();
    return out==layouts.getMainInputChannelSet() &&
        (out==juce::AudioChannelSet::stereo() || out==juce::AudioChannelSet::mono());
}

gramo::Settings GramoProcessor::currentValues() const noexcept
{
    gramo::Settings result {};
    for (std::size_t i=0;i<raw.size();++i)
        result[i]=raw[i]->load(std::memory_order_relaxed);
    return result;
}

void GramoProcessor::prepareToPlay(double rate,int)
{
    const auto safeRate=gramo::normaliseSampleRate(rate);
    engine.prepare(safeRate,currentValues(),isBypassed());
    setLatencySamples(engine.latencySamples());
    telemetrySampleRate.store(safeRate,std::memory_order_relaxed);
    displayBypassed.store(isBypassed(),std::memory_order_relaxed);
}

void GramoProcessor::reset()
{
    engine.reset(currentValues(),isBypassed());
}

void GramoProcessor::processBlock(juce::AudioBuffer<float>& buffer,juce::MidiBuffer&)
{
    run(buffer,isBypassed());
}

void GramoProcessor::processBlockBypassed(juce::AudioBuffer<float>& buffer,juce::MidiBuffer&)
{
    run(buffer,true);
}

void GramoProcessor::run(juce::AudioBuffer<float>& buffer,bool bypassed)
{
    juce::ScopedNoDenormals noDenormals;
    const auto n=std::min(buffer.getNumChannels(),getTotalNumInputChannels());
    if(n==0)
    {
        buffer.clear();
        return;
    }

    engine.set(currentValues());
    const bool capture=telemetry.enabled();
    displayBypassed.store(bypassed,std::memory_order_relaxed);
    auto* l=buffer.getWritePointer(0);
    auto* r=n>1 ? buffer.getWritePointer(1) : nullptr;
    for(int i=0;i<buffer.getNumSamples();++i)
    {
        const auto inL=std::isfinite(l[i]) ? std::clamp(l[i],-64.0f,64.0f) : 0.0f;
        const auto inR=r!=nullptr && std::isfinite(r[i]) ? std::clamp(r[i],-64.0f,64.0f) : inL;
        float outL=0,outR=0;
        engine.tick(inL,inR,r!=nullptr ? 2 : 1,bypassed,outL,outR);
        l[i]=outL;
        if(r!=nullptr)
            r[i]=outR;
        if(capture)
            telemetry.push(bypassed ? 0.0f : .5f*(inL+inR),bypassed ? 0.0f : .5f*(outL+outR));
    }
    for(int channel=n;channel<buffer.getNumChannels();++channel)
        buffer.clear(channel,0,buffer.getNumSamples());
}

juce::AudioProcessorParameter* GramoProcessor::getBypassParameter() const
{
    return parameters.getParameter(bypassId);
}

void GramoProcessor::applyFactory(int index)
{
    if(index<0 || index>=static_cast<int>(gramo::factory.size()))
        return;
    const auto& preset=gramo::factory[static_cast<std::size_t>(index)];
    for(std::size_t i=0;i<gramo::count;++i)
    {
        auto* p=parameters.getParameter(gramo::parameters[i].id);
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(preset.values[i]));
        p->endChangeGesture();
    }
    setPreset(preset.name);
}

void GramoProcessor::setPreset(juce::String name)
{
    const juce::ScopedLock lock(presetMutex);
    presetName=name.isNotEmpty() ? name.substring(0,80) : juce::String("DEFAULT");
}

juce::String GramoProcessor::displayedPreset() const
{
    const juce::ScopedLock lock(presetMutex);
    return presetName;
}

juce::ValueTree GramoProcessor::snapshot(juce::String name)
{
    auto tree=parameters.copyState();
    tree.setProperty(presetKey,name,nullptr);
    tree.setProperty("schemaVersion",1,nullptr);
    return tree;
}

bool GramoProcessor::applyState(juce::ValueTree tree)
{
    if(!tree.hasType(stateType) || static_cast<int>(tree.getProperty("schemaVersion",1))!=1)
        return false;
    for(const auto& child : tree)
    {
        if(child.hasProperty("value") && !std::isfinite(static_cast<double>(child.getProperty("value"))))
            return false;
    }
    parameters.replaceState(tree);
    setPreset(tree.getProperty(presetKey,"DEFAULT").toString());
    return true;
}

void GramoProcessor::getStateInformation(juce::MemoryBlock& destination)
{
    const auto xml=snapshot(displayedPreset()).createXml();
    copyXmlToBinary(*xml,destination);
}

void GramoProcessor::setStateInformation(const void* bytes,int size)
{
    if(const auto xml=getXmlFromBinary(bytes,size))
        applyState(juce::ValueTree::fromXml(*xml));
}

juce::File GramoProcessor::presetDirectory()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("D.A PRODUCTION").getChildFile("GramoVox").getChildFile("Presets");
}

juce::Array<juce::File> GramoProcessor::userPresets() const
{
    auto files=presetDirectory().findChildFiles(juce::File::findFiles,false,"*.gramovox-preset");
    files.sort();
    return files;
}

bool GramoProcessor::storePreset(const juce::String& requested)
{
    const auto name=juce::File::createLegalFileName(requested.trim().substring(0,64));
    const auto folder=presetDirectory();
    if(name.isEmpty() || folder.createDirectory().failed())
        return false;
    const auto file=folder.getNonexistentChildFile(name,".gramovox-preset",false);
    const auto actualName=file.getFileNameWithoutExtension();
    const auto xml=snapshot(actualName).createXml();
    if(!file.replaceWithText(xml->toString()))
        return false;
    setPreset(actualName);
    return true;
}

bool GramoProcessor::loadUserPreset(const juce::File& file)
{
    if(!file.existsAsFile() || file.getSize()>65536)
        return false;
    const auto xml=juce::XmlDocument::parse(file);
    return xml!=nullptr && applyState(juce::ValueTree::fromXml(*xml));
}

void GramoProcessor::stepPreset(int delta)
{
    const auto name=displayedPreset();
    const auto user=userPresets();
    const auto count=static_cast<int>(gramo::factory.size());
    const auto total=count+user.size();
    int current=delta>0 ? -1 : 0;
    for(int i=0;i<count;++i)
        if(name==gramo::factory[static_cast<std::size_t>(i)].name)
            current=i;
    for(int i=0;i<user.size();++i)
        if(name==user[i].getFileNameWithoutExtension())
            current=count+i;
    const auto next=(current+delta+total)%total;
    if(next<count)
        applyFactory(next);
    else
        loadUserPreset(user[next-count]);
}

juce::AudioProcessorEditor* GramoProcessor::createEditor()
{
    return new GramoEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GramoProcessor; }
