// SPDX-License-Identifier: GPL-3.0-only
#include "PluginEditor.h"
#include "BinaryData.h"

using namespace anvil;

namespace {

juce::Image skinImage(const juce::String& file)
{
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
        if (file == BinaryData::originalFilenames[i])
        {
            int size = 0;
            const char* data = BinaryData::getNamedResource(BinaryData::namedResourceList[i], size);
            return juce::ImageCache::getFromMemory(data, size);
        }
    return {};
}

juce::Rectangle<int> parseBounds(const juce::String& s)
{
    const auto t = juce::StringArray::fromTokens(s, " ", "");
    return { t[0].getIntValue(), t[1].getIntValue(), t[2].getIntValue(), t[3].getIntValue() };
}

}  // namespace

// ------------------------------------------------------------------------------------------------ un control
class SkinItem : public juce::Component
{
public:
    enum Kind { Picture, Knob, Button, Value, Program };

    SkinItem(AnvilProcessor& p, AnvilEditor& e, Kind k) : kind(k), proc(p), editor(e) {}

    const Kind kind;
    int index = -1;                               // parametro
    juce::Image image, offImage;
    int frames = 1, buttonId = 0, group = 1;
    int condIndex = -1, condValue = 0;            // imagen visible solo si el parametro condIndex vale condValue
    juce::Font font;
    juce::Colour colour;
    juce::Justification just = juce::Justification::centred;

    // lo que se ve: si cambia, se vuelve a dibujar
    juce::String stateKey() const
    {
        if (kind == Knob) return juce::String(frame());
        if (kind == Button) return isOn() ? "1" : "0";
        if (kind == Value) return proc.valueText(index);
        return {};
    }
    void refresh()
    {
        if (condIndex >= 0) setVisible(proc.choiceIndex(condIndex) == condValue);
        const auto k = stateKey();
        if (k != last) { last = k; repaint(); }
    }

    void paint(juce::Graphics& g) override
    {
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        if (kind == Picture)
            g.drawImage(image, getLocalBounds().toFloat());
        else if (kind == Knob)
        {
            const int s = image.getWidth();
            g.drawImage(image, 0, 0, getWidth(), getHeight(), 0, frame() * s, s, s);
        }
        else if (kind == Button)
            g.drawImage(isOn() ? image : offImage, getLocalBounds().toFloat());
        else if (kind == Value)
        {
            g.setColour(colour);
            g.setFont(font);
            g.drawText(proc.valueText(index), getLocalBounds(), just, false);
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (kind == Program) { programMenu(); return; }
        if (kind == Button) { press(); return; }
        if (auto* p = proc.param(index))
        {
            if (kind == Value && !isStepped()) return;
            if (kind == Value && e.mods.isPopupMenu()) return;
            dragging = true;
            moved = false;
            dragStart = p->getValue();
            p->beginChangeGesture();
            if (kind == Knob) editor.showBubble(*this);
        }
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (!dragging) return;
        if (e.getDistanceFromDragStart() > 3) moved = true;
        const float range = e.mods.isShiftDown() ? 1200.0f : 200.0f;
        set(dragStart + (float)(e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / range);
        if (kind == Knob) editor.showBubble(*this);
    }
    void mouseUp(const juce::MouseEvent&) override
    {
        if (kind == Button) { if (held) { held = false; repaint(); } return; }
        editor.hideBubble();
        if (!dragging) return;
        dragging = false;
        proc.param(index)->endChangeGesture();
        if (kind == Value && !moved) choiceMenu();
    }
    void mouseDoubleClick(const juce::MouseEvent&) override
    {
        if (kind != Knob) return;
        if (auto* p = proc.param(index)) oneShot(p->getDefaultValue());
    }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (kind == Program) { proc.loadProgram(juce::jlimit(0, proc.getNumPrograms() - 1, proc.getCurrentProgram() + (w.deltaY > 0 ? -1 : 1))); return; }
        auto* p = proc.param(index);
        if (p == nullptr || (kind != Knob && !(kind == Value && isStepped())) || w.deltaY == 0.0f) return;
        const float dir = w.deltaY > 0 ? 1.0f : -1.0f;
        const float step = isStepped() ? 1.0f / (float)(proc.numChoices(index) - 1) : (e.mods.isShiftDown() ? 0.002f : 0.02f);
        oneShot(p->getValue() + dir * step);
    }

private:
    bool isStepped() const { return proc.numChoices(index) > 1; }
    int frame() const { return juce::jlimit(0, frames - 1, juce::roundToInt(proc.normalised(index) * (float)(frames - 1))); }
    bool isMomentary() const { return index == kTrigger || index == kAdvance; }
    bool isOn() const
    {
        if (isMomentary()) return held;
        if (group == 1) return proc.normalised(index) > 0.5f;
        return proc.choiceIndex(index) == buttonId;
    }
    void set(float n)
    {
        auto* p = proc.param(index);
        n = juce::jlimit(0.0f, 1.0f, n);
        n = p->convertTo0to1(p->convertFrom0to1(n));       // los selectores saltan de posicion en posicion
        if (n != p->getValue()) p->setValueNotifyingHost(n);
    }
    void oneShot(float n)
    {
        auto* p = proc.param(index);
        p->beginChangeGesture();
        set(n);
        p->endChangeGesture();
    }
    void press()
    {
        if (isMomentary()) { held = true; proc.pressKey(index); repaint(); return; }
        if (group == 1) oneShot(proc.normalised(index) > 0.5f ? 0.0f : 1.0f);
        else oneShot((float)buttonId / (float)(group - 1));
    }
    void choiceMenu()
    {
        juce::PopupMenu m;
        const int n = proc.numChoices(index), cur = proc.choiceIndex(index);
        auto* p = proc.param(index);
        for (int i = 0; i < n; ++i)
            m.addItem(i + 1, p->getText((float)i / (float)(n - 1), 64), true, i == cur);
        juce::Component::SafePointer<SkinItem> self(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withParentComponent(&editor),
                        [self, n](int r) { if (self != nullptr && r > 0) self->oneShot((float)(r - 1) / (float)(n - 1)); });
    }
    void programMenu()
    {
        juce::PopupMenu m;
        for (int i = 0; i < proc.getNumPrograms(); ++i)
        {
            if (i > 0 && i % 17 == 0) m.addColumnBreak();
            m.addItem(i + 1, proc.getProgramName(i), true, i == proc.getCurrentProgram());
        }
        juce::Component::SafePointer<SkinItem> self(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withParentComponent(&editor),
                        [self](int r) { if (self != nullptr && r > 0) self->proc.loadProgram(r - 1); });
    }

    AnvilProcessor& proc;
    AnvilEditor& editor;
    juce::String last;
    bool held = false, dragging = false, moved = false;
    float dragStart = 0;
};

// ------------------------------------------------------------------------------------------------ modulo de presets (flechas + nombre + menu)
class PresetModule : public juce::Component
{
public:
    PresetModule(AnvilProcessor& p, juce::Component& menuParent) : proc(p), parent(menuParent) { setSize(358, 28); }

    void refresh()
    {
        const auto k = juce::String(proc.getCurrentProgram()) + "|" + proc.getProgramName(proc.getCurrentProgram());
        if (k != last) { last = k; repaint(); }
    }

    void paint(juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        for (int side = 0; side < 2; ++side)
        {
            const auto r = arrowArea(side).toFloat();
            const bool down = pressed == side + 1, over = hover == side + 1;
            g.setGradientFill(juce::ColourGradient(juce::Colour(down ? 0xff1c1f25 : over ? 0xff4a515e : 0xff3b414c), 0, r.getY(),
                                                   juce::Colour(down ? 0xff262a31 : 0xff262a31), 0, r.getBottom(), false));
            g.fillRoundedRectangle(r, 4.0f);
            g.setColour(juce::Colour(0xff5b6372)); g.drawRoundedRectangle(r.reduced(0.5f), 4.0f, 1.0f);
            juce::Path t;
            const auto c = r.getCentre(); const float h = 6.0f, w = 5.0f;
            if (side == 0) t.addTriangle(c.x + w * 0.5f, c.y - h, c.x + w * 0.5f, c.y + h, c.x - w, c.y);
            else           t.addTriangle(c.x - w * 0.5f, c.y - h, c.x - w * 0.5f, c.y + h, c.x + w, c.y);
            g.setColour(juce::Colour(over || down ? 0xffffffff : 0xffc4cad6)); g.fillPath(t);
        }
        // pantalla tipo LCD
        const auto lcd = lcdArea().toFloat();
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff050505), 0, lcd.getY(), juce::Colour(0xff111317), 0, lcd.getBottom(), false));
        g.fillRoundedRectangle(lcd, 4.0f);
        g.setColour(hover == 3 ? juce::Colour(0xff6aa3e8) : juce::Colour(0xff4a5160)); g.drawRoundedRectangle(lcd.reduced(0.5f), 4.0f, 1.0f);
        const auto txt = proc.getProgramName(proc.getCurrentProgram());
        g.setFont(juce::Font(juce::Font::getDefaultMonospacedFontName(), 15.0f, juce::Font::bold));
        g.setColour(juce::Colours::white.withAlpha(0.22f));
        g.drawText(txt.toUpperCase(), lcdArea().reduced(8, 0).translated(1, 1), juce::Justification::centred, true);
        g.setColour(juce::Colours::white);
        g.drawText(txt.toUpperCase(), lcdArea().reduced(8, 0), juce::Justification::centred, true);
        juce::ignoreUnused(b);
    }

    void mouseMove(const juce::MouseEvent& e) override { setHover(hit(e.getPosition())); }
    void mouseExit(const juce::MouseEvent&) override { setHover(0); }
    void mouseDown(const juce::MouseEvent& e) override
    {
        pressed = hit(e.getPosition());
        if (pressed == 1) step(-1);
        else if (pressed == 2) step(1);
        else if (pressed == 3) menu();
        repaint();
    }
    void mouseUp(const juce::MouseEvent&) override { pressed = 0; repaint(); }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        if (w.deltaY != 0.0f) step(w.deltaY > 0 ? -1 : 1);
    }

private:
    juce::Rectangle<int> arrowArea(int side) const { return side == 0 ? juce::Rectangle<int>(0, 0, 30, 28) : juce::Rectangle<int>(getWidth() - 30, 0, 30, 28); }
    juce::Rectangle<int> lcdArea() const { return { 34, 0, getWidth() - 68, 28 }; }
    int hit(juce::Point<int> p) const { return arrowArea(0).contains(p) ? 1 : arrowArea(1).contains(p) ? 2 : lcdArea().contains(p) ? 3 : 0; }
    void setHover(int h) { if (h != hover) { hover = h; setMouseCursor(h ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); repaint(); } }

    void step(int d)
    {
        const int n = proc.getNumPrograms();
        if (n > 0) proc.loadProgram((proc.getCurrentProgram() + d + n) % n);
        refresh();
    }
    void menu()
    {
        juce::PopupMenu m;
        for (int i = 0; i < proc.getNumPrograms(); ++i)
        {
            if (i > 0 && i % 17 == 0) m.addColumnBreak();
            m.addItem(i + 1, proc.getProgramName(i), true, i == proc.getCurrentProgram());
        }
        juce::Component::SafePointer<PresetModule> self(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withParentComponent(&parent),
                        [self](int r) { if (self != nullptr && r > 0) { self->proc.loadProgram(r - 1); self->refresh(); } });
    }

    AnvilProcessor& proc;
    juce::Component& parent;
    juce::String last;
    int hover = 0, pressed = 0;
};

// ------------------------------------------------------------------------------------------------ la ventana
AnvilEditor::AnvilEditor(AnvilProcessor& p) : juce::AudioProcessorEditor(p), proc_(p)
{
    addAndMakeVisible(content_);
    content_.setSize(kW, kH + kBar);
    buildPages();

    const char* names[] = {"PANEL", "SEQUENCER", "PATCH 1-3", "PATCH 4-6", "SETUP", "EFFECTS"};
    for (int i = 0; i < pages_.size() && i < 6; ++i)
    {
        auto* b = tabs_.add(new juce::TextButton(names[i]));
        b->setBounds(8 + i * 132, 4, 126, kBar - 8);
        b->setColour(juce::TextButton::buttonColourId, juce::Colour(0xff262a31));
        b->setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff3d78c4));
        b->setColour(juce::TextButton::textColourOffId, juce::Colour(0xffa4abb8));
        b->setColour(juce::TextButton::textColourOnId, juce::Colours::white);
        b->setConnectedEdges(juce::Button::ConnectedOnLeft | juce::Button::ConnectedOnRight);
        b->onClick = [this, i] { showPage(i); };
        content_.addAndMakeVisible(b);
    }

    laf_.setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xf2171a1f));
    laf_.setColour(juce::PopupMenu::textColourId, juce::Colour(0xffd4d9e2));
    laf_.setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xff3d78c4));
    laf_.setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setLookAndFeel(&laf_);

    preset_ = std::make_unique<PresetModule>(proc_, *this);
    preset_->setTopLeftPosition(8 + 6 * 132 + 4, 4);
    content_.addAndMakeVisible(preset_.get());

    bubble_.setColour(juce::Label::backgroundColourId, juce::Colour(0xf0171a1f));
    bubble_.setColour(juce::Label::textColourId, juce::Colour(0xffe8ecf2));
    bubble_.setColour(juce::Label::outlineColourId, juce::Colour(0xff4a5160));
    bubble_.setFont(juce::Font(14.0f, juce::Font::bold));
    bubble_.setJustificationType(juce::Justification::centred);
    bubble_.setInterceptsMouseClicks(false, false);
    content_.addChildComponent(bubble_);

    showPage(proc_.uiPage);
    savedScale_ = proc_.uiScale;
    setResizable(true, true);
    setResizeLimits(kW / 2, (kH + kBar) / 2, kW * 2, (kH + kBar) * 2);
    getConstrainer()->setFixedAspectRatio((double)kW / (double)(kH + kBar));
    setSize(juce::roundToInt(kW * savedScale_), juce::roundToInt((kH + kBar) * savedScale_));
    startTimerHz(30);
}

AnvilEditor::~AnvilEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
    const auto f = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Anvil").getChildFile("zoom.txt");
    f.getParentDirectory().createDirectory();
    f.replaceWithText(juce::String(proc_.uiScale, 3));
}

void AnvilEditor::buildPages()
{
    const auto root = juce::JSON::parse(juce::String::fromUTF8(BinaryData::TUI_json, BinaryData::TUI_jsonSize));
    const auto data = root["pageData"];

    std::map<juce::String, juce::var> defs;
    if (const auto* list = data["componentDefinitions"]["localComponentDefinitions"].getArray())
        for (const auto& d : *list) defs[d["key"].toString()] = d["value"];

    const auto* tabList = data["tabs"].getArray();
    if (tabList == nullptr) return;

    for (const auto& tab : *tabList)
    {
        auto* page = pages_.add(new juce::Component());
        page->setBounds(0, kBar, kW, kH);
        page->setInterceptsMouseClicks(false, true);
        content_.addChildComponent(page);

        const auto* list = tab["componentDefinition"]["componentsData"].getArray();
        if (list == nullptr) continue;
        for (const auto& entry : *list)
        {
            const auto cd = entry["componentData"];
            const auto type = cd["type"].toString();
            const auto bounds = entry["bounds"];
            const auto rect = parseBounds(bounds["bounds"].toString());

            int index = -1;
            if (const auto* map = entry["handle remapping"]["map"].getArray())
                if (!map->isEmpty())
                    index = map->getReference(0)["value"].toString().fromLastOccurrenceOf(" ", false, false).getIntValue();

            std::unique_ptr<SkinItem> item;
            if (type == "Image")
            {
                item = std::make_unique<SkinItem>(proc_, *this, SkinItem::Picture);
                item->image = skinImage(cd["data"]["image"].toString());
                item->setInterceptsMouseClicks(false, false);
                // "IndexedEnabling/k/n/Parameter p": visible cuando el parametro p esta en la posicion k
                if (const auto* h = bounds["additionalInvalidatingHandles"].getArray())
                    if (!h->isEmpty())
                    {
                        const auto t = juce::StringArray::fromTokens(h->getReference(0).toString(), "/", "");
                        item->condValue = t[1].getIntValue();
                        item->condIndex = t[3].fromLastOccurrenceOf(" ", false, false).getIntValue();
                    }
            }
            else if (type.startsWith("program_touch"))
                item = std::make_unique<SkinItem>(proc_, *this, SkinItem::Program);
            else if (index >= 0 && defs.count(type) != 0)
            {
                const auto* parts = defs[type]["componentsData"].getArray();
                if (parts == nullptr) continue;
                for (const auto& part : *parts)
                {
                    const auto pc = part["componentData"];
                    const auto t = pc["type"].toString();
                    const auto pd = pc["data"];
                    if (t == "Knob")
                    {
                        item = std::make_unique<SkinItem>(proc_, *this, SkinItem::Knob);
                        item->image = skinImage(pd["filmStrip"].toString());
                        item->frames = (int)pd["numFrames"];
                    }
                    else if (t == "Button")
                    {
                        item = std::make_unique<SkinItem>(proc_, *this, SkinItem::Button);
                        item->image = skinImage(pd["onImage"].toString());
                        item->offImage = skinImage(pd["offImage"].toString());
                        item->buttonId = (int)pd["buttonId"];
                        item->group = (int)pd["numButtonsInGroup"];
                    }
                    else if (t == "Label")
                    {
                        item = std::make_unique<SkinItem>(proc_, *this, SkinItem::Value);
                        const auto style = pd["textStyle"];
                        item->font = juce::Font((float)style["font"]["height"] * 1.15f, juce::Font::bold);
                        item->colour = juce::Colour::fromString(style["colour"].toString());
                        const auto j = style["justification"].toString();
                        item->just = j == "left" ? juce::Justification::centredLeft : juce::Justification::centred;
                        item->setInterceptsMouseClicks(proc_.numChoices(index) > 1 && index != kProgramView, false);
                    }
                }
            }
            if (item == nullptr) continue;          // los recuadros de foco de la MPC no hacen falta

            item->index = index;
            item->setBounds(rect);
            if (item->kind != SkinItem::Picture && item->kind != SkinItem::Value)
                item->setMouseCursor(juce::MouseCursor::PointingHandCursor);
            page->addAndMakeVisible(item.get());
            item->refresh();
            items_.add(item.release());
        }
    }
}

void AnvilEditor::showPage(int i)
{
    proc_.uiPage = juce::jlimit(0, juce::jmax(0, pages_.size() - 1), i);
    for (int k = 0; k < pages_.size(); ++k) pages_[k]->setVisible(k == proc_.uiPage);
    for (int k = 0; k < tabs_.size(); ++k) tabs_[k]->setToggleState(k == proc_.uiPage, juce::dontSendNotification);
    hideBubble();
}

void AnvilEditor::showBubble(SkinItem& item)
{
    bubble_.setText(proc_.paramName(item.index) + ":  " + proc_.valueText(item.index), juce::dontSendNotification);
    const auto r = content_.getLocalArea(&item, item.getLocalBounds());
    const int w = 240, h = 24;
    bubble_.setBounds(juce::jlimit(0, kW - w, r.getCentreX() - w / 2), r.getY() > 70 ? r.getY() - h - 4 : r.getBottom() + 4, w, h);
    bubble_.setVisible(true);
    bubble_.toFront(false);
}

void AnvilEditor::timerCallback()
{
    for (auto* item : items_) item->refresh();
    if (preset_ != nullptr) preset_->refresh();
}

void AnvilEditor::paint(juce::Graphics& g)
{
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff141416), 0.0f, 0.0f, juce::Colour(0xff070708), 0.0f, (float)getHeight(), false));
    g.fillAll();
}

void AnvilEditor::resized()
{
    const float s = (float)getWidth() / (float)kW;
    content_.setTransform(juce::AffineTransform::scale(s));
    if (savedScale_ > 0.0f) proc_.uiScale = s;
}
