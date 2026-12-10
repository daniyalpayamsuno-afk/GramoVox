#include "../Sources/PluginProcessor.h"

class NativePreview final : public juce::JUCEApplication,private juce::Timer
{
public:
    const juce::String getApplicationName() override { return "GramoVox Native Preview"; }
    const juce::String getApplicationVersion() override { return "1.0.0"; }
    void initialise(const juce::String&) override
    {
        const auto args=getCommandLineParameterArray();
        if(args.isEmpty())
        {
            std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
            window=std::make_unique<Window>(std::move(editor));
        }
        else
        {
            destination=juce::File::getCurrentWorkingDirectory().getChildFile(args[0]);
            if(destination.createDirectory().failed())
            {
                setApplicationReturnValue(1);
                quit();
                return;
            }
            captureEditor.reset(processor.createEditor());
        }
        processor.prepareToPlay(48000,2048);
        processor.applyFactory(0);
        startTimerHz(30);
    }

    void shutdown() override
    {
        stopTimer();
        window.reset();
        captureEditor.reset();
    }
private:
    struct Window final : juce::DocumentWindow
    {
        explicit Window(std::unique_ptr<juce::AudioProcessorEditor> appEditor)
            : juce::DocumentWindow("GramoVox",juce::Colour(0xff481710),juce::DocumentWindow::closeButton)
        {
            setUsingNativeTitleBar(true);
            setContentOwned(appEditor.release(),true);
            centreWithSize(getWidth(),getHeight());
            setVisible(true);
        }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };

    void timerCallback() override
    {
        juce::MidiBuffer midi;
        auto* left=buffer.getWritePointer(0);
        auto* right=buffer.getWritePointer(1);
        for(int i=0;i<buffer.getNumSamples();++i)
        {
            auto t=static_cast<float>(samples++)/48000.0f;
            const auto mod=.68f+.32f*std::sin(2*gramo::pi*.8f*t);
            left[i]=right[i]=mod*(.15f*std::sin(2*gramo::pi*190*t)+.18f*std::sin(2*gramo::pi*513*t)
                              +.08f*std::sin(2*gramo::pi*1670*t)+.055f*std::sin(2*gramo::pi*4700*t));
        }
        processor.processBlock(buffer,midi);
        if(captureEditor==nullptr || ++frames!=24)
            return;

        const bool ok=snapshot(960,600,"native-960x600.png") && snapshot(640,400,"native-640x400.png");
        setApplicationReturnValue(ok?0:1);
        quit();
    }

    bool snapshot(int width,int height,const char* name)
    {
        captureEditor->setSize(width,height);
        const auto image=captureEditor->createComponentSnapshot(captureEditor->getLocalBounds());
        auto stream=destination.getChildFile(name).createOutputStream();
        if(stream==nullptr || !image.isValid())
            return false;
        stream->setPosition(0);
        if(stream->truncate().failed())
            return false;
        return juce::PNGImageFormat().writeImageToStream(image,*stream);
    }

    GramoProcessor processor;
    juce::AudioBuffer<float> buffer{2,2048};
    int samples=0,frames=0;
    juce::File destination;
    std::unique_ptr<Window> window;
    std::unique_ptr<juce::AudioProcessorEditor> captureEditor;
};

START_JUCE_APPLICATION(NativePreview)
