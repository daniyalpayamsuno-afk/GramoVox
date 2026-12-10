#include "PluginEditor.h"
#include "IvoryLayout.h"
#include <BinaryData.h>

namespace
{
using Rect=juce::Rectangle<float>;
const juce::Colour ink{0xff481710}, ivory{0xffffefce}, oxblood{0xff781b12}, gold{0xffffcf83};

struct Parts
{
    juce::Image socket,shadow,cap,pointer;
};

juce::Image readImage(const char* item)
{
    int bytes=0;
    const auto* data=BinaryData::getNamedResource(item,bytes);
    return data!=nullptr ? juce::ImageCache::getFromMemory(data,bytes) : juce::Image{};
}

Parts readParts(const juce::String& prefix)
{
    return {readImage((prefix+"_socket_png").toRawUTF8()),readImage((prefix+"_shadow_png").toRawUTF8()),
            readImage((prefix+"_cap_png").toRawUTF8()),readImage((prefix+"_pointer_png").toRawUTF8())};
}

void image(juce::Graphics& g,const juce::Image& art,Rect bounds)
{
    g.setOpacity(1);
    g.drawImage(art,bounds);
}

juce::String formatValue(float value,std::size_t control)
{
    auto label=juce::String(value,std::abs(value-std::round(value))<.045f ? 0 : 1)
        .replace("-","\xe2\x88\x92");
    return label+(control==gramo::drive ? " dB" : "%");
}

juce::Font textFont(const juce::Typeface::Ptr& face,float height)
{
    return juce::Font(juce::FontOptions(face).withHeight(height));
}

void centered(juce::Graphics& g,const juce::Typeface::Ptr& face,const juce::String& text,
              Rect rect,float size,juce::Colour colour)
{
    g.setColour(colour);
    g.setFont(textFont(face,size));
    g.drawFittedText(text,rect.toNearestInt(),juce::Justification::centred,1,.76f);
}

class Knob final : public juce::Slider
{
public:
    Knob(std::size_t i,const Parts& p) : index(i), art(p)
    {
        const auto& spec=gramo::parameters[index];
        setName(spec.label);
        setTitle(spec.label);
        setRange(spec.low,spec.high,.1);
        setSliderStyle(RotaryVerticalDrag);
        setTextBoxStyle(NoTextBox,false,0,0);
        setRotaryParameters(gramo::pi*1.25f,gramo::pi*2.75f,true);
        setDoubleClickReturnValue(true,spec.initial);
        setMouseDragSensitivity(index==gramo::era ? 210 : 160);
        setWantsKeyboardFocus(true);
        setTooltip(juce::String(spec.label)+" | Drag, scroll, or use the arrow keys. Double-click to reset.");
    }

    void paint(juce::Graphics& g) override
    {
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        const auto r=ivoryLayout::controls[index].radius;
        const auto centre=getLocalBounds().toFloat().getCentre();
        if(index!=gramo::era)
        {
            g.setColour(ink);
            for(int j=0;j<=12;++j)
            {
                const auto angle=gramo::pi*(-.75f+.125f*static_cast<float>(j));
                const juce::Point<float> axis{std::sin(angle),-std::cos(angle)};
                const auto length=(j==6 && index==gramo::tone) ? 10.f : 8.f;
                g.drawLine({centre+axis*(r+4),centre+axis*(r+length)},j==6 && index==gramo::tone ? 1.65f : 1.25f);
            }
        }
        const auto size=r*2+16;
        const auto bounds=Rect(size,size).withCentre(centre);
        image(g,art.socket,bounds);
        image(g,art.shadow,bounds);
        image(g,art.cap,bounds);
        const auto proportion=static_cast<float>(valueToProportionOfLength(getValue()));
        const auto angle=(-.75f+1.5f*proportion)*gramo::pi;
        if(art.pointer.isValid())
        {
            const auto scale=size/static_cast<float>(art.pointer.getWidth());
            const auto transform=juce::AffineTransform::scale(scale).translated(bounds.getX(),bounds.getY())
                                      .rotated(angle,centre.x,centre.y);
            g.drawImageTransformed(art.pointer,transform,false);
        }
        const bool keyboard=hasKeyboardFocus(true);
        if(keyboard || isMouseOverOrDragging() || isMouseButtonDown())
        {
            g.setColour(isMouseButtonDown() ? oxblood.withAlpha(.74f) : keyboard ? oxblood : gold.withAlpha(.95f));
            const float ring=r+1.5f;
            g.drawEllipse(Rect(ring*2,ring*2).withCentre(centre),keyboard ? 1.7f : 1.2f);
        }
        else if(juce::Time::getMillisecondCounter()-lastExternalChange<180)
        {
            g.setColour(gold.withAlpha(.72f));
            g.drawEllipse(Rect(2*r+2,2*r+2).withCentre(centre),1.0f);
        }
        if(!isEnabled())
        {
            g.setColour(ivory.withAlpha(.35f));
            g.fillEllipse(Rect(2*r,2*r).withCentre(centre));
        }
    }

    void valueChanged() override
    {
        if(!isMouseButtonDown() && !hasKeyboardFocus(true))
            lastExternalChange=juce::Time::getMillisecondCounter();
        repaint();
    }

    void updateAutomationPulse()
    {
        if(lastExternalChange!=0 && juce::Time::getMillisecondCounter()-lastExternalChange>=180)
        {
            lastExternalChange=0;
            repaint();
        }
    }

    bool keyPressed(const juce::KeyPress& key) override
    {
        const auto code=key.getKeyCode();
        const double step=index==gramo::drive ? .5 : 1.0;
        if(code==juce::KeyPress::homeKey || code==juce::KeyPress::endKey)
            setValue(code==juce::KeyPress::homeKey ? getMinimum() : getMaximum(),juce::sendNotificationSync);
        else if(code==juce::KeyPress::leftKey || code==juce::KeyPress::downKey)
            setValue(getValue()-step,juce::sendNotificationSync);
        else if(code==juce::KeyPress::rightKey || code==juce::KeyPress::upKey)
            setValue(getValue()+step,juce::sendNotificationSync);
        else
            return juce::Slider::keyPressed(key);
        return true;
    }
    void focusGained(FocusChangeType) override { repaint(); }
    void focusLost(FocusChangeType) override { repaint(); }
    void mouseEnter(const juce::MouseEvent& e) override { juce::Slider::mouseEnter(e); repaint(); }
    void mouseExit(const juce::MouseEvent& e) override { juce::Slider::mouseExit(e); repaint(); }
private:
    std::size_t index;
    const Parts& art;
    juce::uint32 lastExternalChange=0;
};

class Action final : public juce::Button
{
public:
    explicit Action(const char* label) : juce::Button(label)
    {
        setWantsKeyboardFocus(true);
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        setTooltip(label);
    }

    void paintButton(juce::Graphics& g,bool hovered,bool pressed) override
    {
        if(hovered || pressed)
        {
            g.setColour((pressed ? ink : gold).withAlpha(pressed ? .28f : .19f));
            g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(1),5);
        }
        if(hasKeyboardFocus(true))
        {
            g.setColour(gold);
            g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(2),5,1.4f);
        }
    }
};

void chevron(juce::Graphics& g,float x,float y,float direction)
{
    juce::Path p;
    p.startNewSubPath(x-direction*2.2f,y-4.3f);
    p.lineTo(x+direction*2.2f,y);
    p.lineTo(x-direction*2.2f,y+4.3f);
    g.strokePath(p,juce::PathStrokeType(1.7f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
}
}

class GramoEditor::Panel final : public juce::Component, private juce::Timer
{
public:
    explicit Panel(GramoProcessor& p) : processor(p),
          clean(readImage("clean_png")), logo(readImage("logo_png")), glass(readImage("glass_png")),
          presetBed(readImage("preset_png")), bypassOff(readImage("off_png")), bypassOn(readImage("on_png")),
          era(readParts("era")), standard(readParts("standard")), compact(readParts("compact")),
          face(juce::Typeface::createSystemTypefaceFor(BinaryData::sourcesans3bold_ttf,BinaryData::sourcesans3bold_ttfSize))
    {
        setOpaque(true);
        setSize(768,480);
        for(std::size_t i=0;i<knobs.size();++i)
        {
            const auto& spec=ivoryLayout::controls[i];
            const auto pad=spec.radius+11.0f;
            const auto& parts=i==gramo::era ? era : i<=gramo::drive ? standard : compact;
            auto knob=std::make_unique<Knob>(i,parts);
            knob->setBounds(Rect(2*pad,2*pad).withCentre({spec.x,spec.y}).toNearestInt());
            addAndMakeVisible(*knob);
            attach[i]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>
                (processor.parameters,gramo::parameters[i].id,*knob);
            knob->onValueChange=[this,i] { repaint(ivoryLayout::controls[i].value.toNearestInt().expanded(3)); };
            knobs[i]=std::move(knob);
        }
        previous.setBounds(498,41,31,33);
        chooser.setBounds(529,41,120,33);
        next.setBounds(649,41,18,33);
        dropdown.setBounds(667,41,23,33);
        bypass.setBounds(699,33,56,44);
        for(auto* control : {&previous,&chooser,&next,&dropdown,&bypass})
            addAndMakeVisible(*control);
        previous.onClick=[this] { processor.stepPreset(-1); repaintPreset(); };
        next.onClick=[this] { processor.stepPreset(1); repaintPreset(); };
        chooser.onClick=[this] { menu(chooser); };
        dropdown.onClick=[this] { menu(dropdown); };
        bypass.setClickingTogglesState(true);
        bypassAttachment=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.parameters,"bypass",bypass);
        bypass.onStateChange=[this] { repaint(bypass.getBounds()); };
        buttonStyle.setColour(juce::PopupMenu::backgroundColourId,juce::Colour(0xffffe3ac));
        buttonStyle.setColour(juce::PopupMenu::textColourId,ink);
        buttonStyle.setColour(juce::PopupMenu::highlightedBackgroundColourId,oxblood);
        buttonStyle.setColour(juce::PopupMenu::highlightedTextColourId,ivory);
        processor.telemetry.enable(true);
        repaintPreset();
        startTimerHz(30);
    }

    ~Panel() override
    {
        stopTimer();
        processor.telemetry.enable(false);
    }

    void paint(juce::Graphics& g) override
    {
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.fillAll(juce::Colour(0xfff8d9a1));
        image(g,clean,{0,0,768,480});
        image(g,logo,{11,3,369,117});
        image(g,glass,{12,118,744,75});
        image(g,presetBed,{496,40,196,35});
        g.setColour(ivory);
        chevron(g,514,57,-1);
        chevron(g,658,57,1);
        juce::Path arrow;
        arrow.addTriangle(672,54,681,54,676.5f,60);
        g.fillPath(arrow);
        centered(g,face,shownPreset,{525,44,125,27},15,ivory);
        g.setColour(ink.withAlpha(.8f));
        g.drawRoundedRectangle(Rect(699,33,56,44),8,.8f);
        centered(g,face,"BYPASS",{700,35,54,15},10.8f,ink);
        const bool bypassed=bypass.getToggleState();
        image(g,bypassed ? bypassOn : bypassOff,{704,51,46,20});
        centered(g,face,bypassed ? "ON" : "OFF",{704,52,46,18},12,bypassed ? ivory : juce::Colour(0xff5c4230));

        drawGroup(g,{11,231,269,194},{54,222,188,23},"RECORDING CHARACTER",18);
        drawGroup(g,{517,210,239,117},{552,201,175,21},"ACOUSTIC REPRODUCTION",17);
        drawGroup(g,{517,340,239,122},{552,330,175,21},"MECHANICAL & OUTPUT",17);
        for(std::size_t i=0;i<knobs.size();++i)
        {
            const auto& spec=ivoryLayout::controls[i];
            const auto& parameter=gramo::parameters[i];
            const float radius=i==gramo::era ? 19 : 5;
            centered(g,face,parameter.label,spec.label,i==gramo::era ? 32.f : (i<=gramo::drive ? 17.f : 15.f),ink);
            g.setGradientFill(juce::ColourGradient(juce::Colour(0xff69160b),spec.value.getX(),spec.value.getY(),
                                                  oxblood,spec.value.getRight(),spec.value.getBottom(),false));
            g.fillRoundedRectangle(spec.value,radius);
            if(i==gramo::era)
            {
                g.setColour(gold);
                g.drawRoundedRectangle(spec.value.reduced(.7f),radius,2);
            }
            centered(g,face,formatValue(static_cast<float>(knobs[i]->getValue()),i),spec.value,
                     i==gramo::era ? 32.f : 17.f,ivory);
        }
        renderTrace(g,input,juce::Colour(0xffffedc5),1.45f);
        renderTrace(g,output,juce::Colour(0xffffac28),1.2f);
    }

private:
    void drawGroup(juce::Graphics& g,Rect bounds,Rect label,const char* text,float fontSize)
    {
        {
            juce::Graphics::ScopedSaveState state(g);
            g.excludeClipRegion(label.reduced(0,5).toNearestInt());
            g.setColour(oxblood);
            g.drawRoundedRectangle(bounds,12,1.2f);
        }
        centered(g,face,text,label,fontSize,ink);
    }

    void renderTrace(juce::Graphics& g,const gramo::Spectrum::Curve& levels,juce::Colour color,float width)
    {
        if(*std::max_element(levels.begin(),levels.end())<.008f)
            return;
        juce::Graphics::ScopedSaveState state(g);
        g.reduceClipRegion(18,123,732,65);
        juce::Path p;
        p.preallocateSpace(static_cast<int>(levels.size())*3);
        for(std::size_t i=0;i<levels.size();++i)
        {
            const auto x=18+732*static_cast<float>(i)/static_cast<float>(levels.size()-1);
            const auto y=187-63*levels[i];
            if(i==0)
                p.startNewSubPath(x,y);
            else
                p.lineTo(x,y);
        }
        for(const auto aura : {8.f,5.f,3.f})
        {
            g.setColour(color.withAlpha(.055f));
            g.strokePath(p,juce::PathStrokeType(aura,juce::PathStrokeType::curved));
        }
        g.setColour(color);
        g.strokePath(p,juce::PathStrokeType(width,juce::PathStrokeType::curved));
    }

    void timerCallback() override
    {
        if(shownPreset!=processor.displayedPreset())
            repaintPreset();
        const bool currentBypass=processor.displayBypassed.load(std::memory_order_relaxed) || processor.isBypassed();
        gramo::Spectrum::Frame a {}, b {};
        const auto updated=processor.telemetry.copyLatest(a,b);
        gramo::Spectrum::Curve nextIn {},nextOut {};
        if(updated && !currentBypass)
        {
            const auto rate=processor.telemetrySampleRate.load(std::memory_order_relaxed);
            nextIn=gramo::Spectrum::measure(a,rate);
            nextOut=gramo::Spectrum::measure(b,rate);
        }
        bool dirty=false;
        for(std::size_t i=0;i<input.size();++i)
        {
            const float newIn=gramo::lerp(input[i],nextIn[i],nextIn[i]>input[i] ? .57f : .20f);
            const float newOut=gramo::lerp(output[i],nextOut[i],nextOut[i]>output[i] ? .57f : .20f);
            dirty|=std::max({newIn,input[i],newOut,output[i]})>.007f;
            input[i]=newIn;
            output[i]=newOut;
        }
        if(dirty)
            repaint(12,118,744,75);
        for(auto& knob : knobs)
            knob->updateAutomationPulse();
    }

    void repaintPreset()
    {
        shownPreset=processor.displayedPreset();
        chooser.setTitle("Current preset "+shownPreset);
        repaint(496,40,196,35);
    }

    void menu(Action& button)
    {
        juce::PopupMenu popup;
        popup.setLookAndFeel(&buttonStyle);
        juce::PopupMenu factoryMenu;
        for(std::size_t i=0;i<gramo::factory.size();++i)
            factoryMenu.addItem(100+static_cast<int>(i),gramo::factory[i].name,true,shownPreset==gramo::factory[i].name);
        popup.addSubMenu("Factory presets",factoryMenu);
        const auto user=processor.userPresets();
        if(!user.isEmpty())
        {
            juce::PopupMenu userMenu;
            for(int i=0;i<user.size();++i)
                userMenu.addItem(1000+i,user[i].getFileNameWithoutExtension(),true,shownPreset==user[i].getFileNameWithoutExtension());
            popup.addSubMenu("User presets",userMenu);
        }
        popup.addSeparator();
        popup.addItem(1,"Save user preset...");
        const juce::Component::SafePointer<Panel> safe(this);
        popup.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(button),[safe,user](int id)
        {
            if(safe==nullptr || id==0)
                return;
            if(id==1)
                safe->saveDialog();
            else if(id>=1000 && id<1000+user.size())
            {
                if(!safe->processor.loadUserPreset(user[id-1000]))
                    safe->error("The user preset could not be loaded.");
            }
            else if(id>=100)
                safe->processor.applyFactory(id-100);
            safe->repaintPreset();
        });
    }

    void saveDialog()
    {
        auto* dialog=new juce::AlertWindow("GramoVox","Name this user preset.",juce::MessageBoxIconType::NoIcon);
        dialog->addTextEditor("name",shownPreset,"Name");
        dialog->addButton("Save",1,juce::KeyPress(juce::KeyPress::returnKey));
        dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
        const juce::Component::SafePointer<Panel> safe(this);
        const juce::Component::SafePointer<juce::AlertWindow> window(dialog);
        dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,window](int result)
        {
            if(result!=1 || safe==nullptr || window==nullptr)
                return;
            if(!safe->processor.storePreset(window->getTextEditorContents("name")))
                safe->error("Choose a valid preset name and confirm the preset folder is writable.");
            safe->repaintPreset();
        }),true);
    }

    void error(const juce::String& message)
    {
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"GramoVox",message);
    }

    GramoProcessor& processor;
    juce::Image clean,logo,glass,presetBed,bypassOff,bypassOn;
    Parts era,standard,compact;
    juce::Typeface::Ptr face;
    juce::LookAndFeel_V4 buttonStyle;
    std::array<std::unique_ptr<Knob>,gramo::count> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,gramo::count> attach;
    Action previous{"Previous preset"},chooser{"Choose preset"},next{"Next preset"},
        dropdown{"Open preset menu"},bypass{"Bypass"};
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;
    juce::String shownPreset;
    gramo::Spectrum::Curve input {},output {};
};

GramoEditor::GramoEditor(GramoProcessor& processor)
    : juce::AudioProcessorEditor(processor), panel(std::make_unique<Panel>(processor))
{
    addAndMakeVisible(*panel);
    setResizable(true,true);
    setResizeLimits(640,400,1600,1000);
    getConstrainer()->setFixedAspectRatio(1.6);
    setSize(960,600);
}

GramoEditor::~GramoEditor() = default;

void GramoEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff75271a));
}

void GramoEditor::resized()
{
    const auto fit=std::min(static_cast<float>(getWidth())/768.0f,static_cast<float>(getHeight())/480.0f);
    panel->setTransform(juce::AffineTransform::scale(fit)
        .translated((static_cast<float>(getWidth())-768*fit)*.5f,(static_cast<float>(getHeight())-480*fit)*.5f));
}
