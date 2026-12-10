#pragma once

#include "PluginProcessor.h"

class GramoEditor final : public juce::AudioProcessorEditor
{
public:
    explicit GramoEditor(GramoProcessor&);
    ~GramoEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    class Panel;
    std::unique_ptr<Panel> panel;
};
