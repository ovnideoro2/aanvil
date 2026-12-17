// SPDX-License-Identifier: GPL-3.0-only
#include "PluginEditor.h"
#include "BinaryData.h"
#include "PanelView.h"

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
    bool black = false;                           // perilla negra tomada de la foto del diseno
    int condIndex = -1, condValue = 0;            // imagen visible solo si el parametro condIndex vale condValue
    juce::Font font;
    juce::Colour colour;
    juce::Justification just = juce::Justification::centred;

    // lo que se ve: si cambia, se vuelve a dibujar
    juce::String stateKey() const
    {
        if (kind == Knob) return juce::String(frame());
        if (kind == Button) return isOn() ? "1" : "0";
        if (kind == Value) return text();
        return {};
    }
    juce::String text() const { return index == kProgramView ? proc.currentName() : proc.valueText(index); }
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
        else if (kind == Knob && black)
        {
            // perilla del paso 1 de la foto: centro (464,552), radio 22, linea dibujada a -40 grados
            const auto mid = getLocalBounds().toFloat().getCentre();
            const float deg = -135.0f + 270.0f * proc.normalised(index);
            juce::Path disc; disc.addEllipse(mid.x - 27.0f, mid.y - 27.0f, 54.0f, 54.0f);
            g.reduceClipRegion(disc);
            g.drawImageTransformed(image, juce::AffineTransform::translation(-464.0f, -552.0f)
                                              .rotated(juce::degreesToRadians(deg + 40.0f))
                                              .scaled(27.0f / 22.0f).translated(mid.x, mid.y));
        }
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
            g.drawText(text(), getLocalBounds(), just, false);
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (kind == Program) { editor.openPresets(); return; }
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
        if (kind == Program) { proc.stepPreset(w.deltaY > 0 ? -1 : 1); return; }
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
    AnvilProcessor& proc;
    AnvilEditor& editor;
    juce::String last;
    bool held = false, dragging = false, moved = false;
    float dragStart = 0;
};

// ------------------------------------------------------------------------------------------------ modulo de presets en la barra (flechas + nombre)
class PresetModule : public juce::Component
{
public:
    PresetModule(AnvilProcessor& p, std::function<void()> openFn) : proc(p), openCb(std::move(openFn)) { setSize(272, 28); }

    void refresh()
    {
        const auto k = juce::String(proc.currentKind()) + "|" + proc.currentName();
        if (k != last) { last = k; repaint(); }
    }

    void paint(juce::Graphics& g) override
    {
        const auto r = lcdArea().reduced(3, 3);
        g.setColour(juce::Colour(0xff17120c)); g.fillRect(r);
        g.setColour(juce::Colour(0xfff3dfb4)); g.setFont(juce::Font(14.0f, juce::Font::bold));
        g.drawFittedText(proc.currentName(), r, juce::Justification::centred, 1);
    }

    void mouseMove(const juce::MouseEvent& e) override { setHover(hit(e.getPosition())); }
    void mouseExit(const juce::MouseEvent&) override { setHover(0); }
    void mouseDown(const juce::MouseEvent& e) override
    {
        pressed = hit(e.getPosition());
        if (pressed == 1) { proc.stepPreset(-1); refresh(); }
        else if (pressed == 2) { proc.stepPreset(1); refresh(); }
        else if (pressed == 3 && openCb) openCb();
        repaint();
    }
    void mouseUp(const juce::MouseEvent&) override { pressed = 0; repaint(); }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        if (w.deltaY != 0.0f) { proc.stepPreset(w.deltaY > 0 ? -1 : 1); refresh(); }
    }

private:
    juce::Rectangle<int> arrowArea(int side) const { return side == 0 ? juce::Rectangle<int>(0, 0, 30, 28) : juce::Rectangle<int>(getWidth() - 30, 0, 30, 28); }
    juce::Rectangle<int> lcdArea() const { return { 34, 0, getWidth() - 68, 28 }; }
    int hit(juce::Point<int> p) const { return arrowArea(0).contains(p) ? 1 : arrowArea(1).contains(p) ? 2 : lcdArea().contains(p) ? 3 : 0; }
    void setHover(int h) { if (h != hover) { hover = h; setMouseCursor(h ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); repaint(); } }

    AnvilProcessor& proc;
    std::function<void()> openCb;
    juce::String last;
    int hover = 0, pressed = 0;
};

// ------------------------------------------------------------------------------------------------ panel de presets (dentro de la ventana)
class PresetPanel : public juce::Component, private juce::ListBoxModel, private juce::Timer
{
public:
    PresetPanel(AnvilProcessor& p, std::function<void()> closeFn)
        : proc(p), closeCb(std::move(closeFn)), list("presets", this)
    {
        setWantsKeyboardFocus(true);
        list.setRowHeight(22);
        list.setColour(juce::ListBox::backgroundColourId, juce::Colour(0xff0b0c0e));
        list.setColour(juce::ListBox::outlineColourId, juce::Colour(0xff3a4150));
        list.setOutlineThickness(1);
        addAndMakeVisible(list);

        nameEd.setFont(juce::Font(juce::Font::getDefaultMonospacedFontName(), 14.0f, juce::Font::plain));
        nameEd.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff050505));
        nameEd.setColour(juce::TextEditor::textColourId, juce::Colours::white);
        nameEd.setColour(juce::TextEditor::outlineColourId, juce::Colour(0xff4a5160));
        nameEd.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colour(0xffe8a33d));
        nameEd.setInputRestrictions(24);
        nameEd.setTextToShowWhenEmpty("(empty = automatic name)", juce::Colour(0xff6a7280));
        nameEd.onTextChange = [this] { resetConfirm(); };
        addAndMakeVisible(nameEd);

        for (auto* b : { &saveB, &loadB, &delB, &impB, &expB, &expOneB, &closeB })
        {
            b->setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a2e36));
            b->setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff5b5e65));
            b->setColour(juce::TextButton::textColourOffId, juce::Colour(0xffe4e8ef));
            b->setColour(juce::TextButton::textColourOnId, juce::Colours::white);
            b->setWantsKeyboardFocus(false);
            addAndMakeVisible(*b);
        }
        saveB.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff5b5e65));
        saveB.onClick = [this] { doSave(); };
        loadB.onClick = [this] { if (!validRow(selRow)) say("PICK A PRESET"); else doLoad(selRow); };
        delB.onClick = [this] { doDelete(); };
        impB.onClick = [this] { doImport(); };
        expB.onClick = [this] { doExport(true); };
        expOneB.onClick = [this] { doExport(false); };
        closeB.onClick = [this] { if (closeCb) closeCb(); };
    }

    void openNow()
    {
        selRow = proc.currentKind() == 1 ? rowOf(1, proc.currentUserSlot()) : rowOf(0, proc.getCurrentProgram());
        nameEd.setText(rowName(selRow), false);
        resetConfirm();
        list.updateContent();
        list.scrollToEnsureRowIsOnscreen(selRow);
        list.repaint();
        status.clear();
        grabKeyboardFocus();
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xb8000000));
        const auto r = frame.toFloat();
        g.setColour(juce::Colours::black); g.fillRoundedRectangle(r.expanded(4.0f), 8.0f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff1d2027), 0, r.getY(), juce::Colour(0xff121418), 0, r.getBottom(), false));
        g.fillRoundedRectangle(r, 6.0f);
        g.setColour(juce::Colour(0xff5b6372)); g.drawRoundedRectangle(r.reduced(0.75f), 6.0f, 1.5f);

        const auto bar = juce::Rectangle<int>(frame.getX() + 8, frame.getY() + 6, frame.getWidth() - 16, 24);
        g.setColour(juce::Colour(0xff050505)); g.fillRect(bar);
        g.setColour(juce::Colour(0xff3a4150)); g.drawRect(bar, 1);
        g.setColour(juce::Colour(0xfff0f3f8)); g.setFont(juce::Font(12.0f, juce::Font::bold));
        g.drawText("PRESETS   -   ANVIL   (" + juce::String(proc.getNumPrograms()) + " FACTORY, " + juce::String(AnvilProcessor::kUserSlots) + " USER)",
                   bar, juce::Justification::centred, false);

        const int rx = frame.getRight() - 240;
        g.setColour(juce::Colour(0xffc4cad6)); g.setFont(juce::Font(11.0f));
        g.drawText("Name", rx, frame.getY() + 40, 230, 14, juce::Justification::centredLeft, false);
        if (status.isNotEmpty())
        {
            g.setColour(juce::Colour(0xffe8a33d)); g.setFont(juce::Font(12.0f, juce::Font::bold));
            g.drawText(status, rx, frame.getY() + 282, 230, 18, juce::Justification::centredLeft, true);
        }
        g.setColour(juce::Colour(0xffa4abb8)); g.setFont(juce::Font(11.0f));
        g.drawFittedText("Stores the whole sound: every knob and switch, the cables, the sequencer, tempo, scale, clock and both effects.\n\n"
                         "TRIGGER, PLAY and ADVANCE are not stored.\n\n"
                         "SAVE writes into the selected USER slot. With a factory preset selected, it goes into the first free USER slot.\n\n"
                         "EXPORT / IMPORT use .json files. Double-click a row to load it.",
                         juce::Rectangle<int>(rx, frame.getY() + 308, 230, 160), juce::Justification::topLeft, 14);
    }

    void resized() override
    {
        frame = juce::Rectangle<int>(820, 480).withCentre(getLocalBounds().getCentre());
        const int rx = frame.getRight() - 240, fy = frame.getY();
        list.setBounds(frame.getX() + 10, fy + 40, frame.getWidth() - 250 - 10, frame.getHeight() - 50);
        nameEd.setBounds(rx, fy + 58, 230, 28);
        saveB.setBounds(rx, fy + 96, 112, 30);       loadB.setBounds(rx + 118, fy + 96, 112, 30);
        delB.setBounds(rx, fy + 132, 230, 30);
        impB.setBounds(rx, fy + 168, 112, 30);       expB.setBounds(rx + 118, fy + 168, 112, 30);
        expOneB.setBounds(rx, fy + 204, 230, 30);
        closeB.setBounds(rx, fy + 240, 230, 30);
    }

    void mouseDown(const juce::MouseEvent& e) override { if (!frame.contains(e.getPosition()) && closeCb) closeCb(); }
    bool keyPressed(const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey) { if (closeCb) closeCb(); return true; }
        return false;
    }

private:
    struct Row { int type; int idx; };                 // 0 titulo fabrica, 1 fabrica, 2 titulo usuario, 3 usuario
    int nFactory() const { return proc.getNumPrograms(); }
    Row rowAt(int r) const
    {
        const int nf = nFactory();
        if (r == 0) return { 0, 0 };
        if (r <= nf) return { 1, r - 1 };
        if (r == nf + 1) return { 2, 0 };
        return { 3, r - nf - 2 };
    }
    int rowOf(int kind, int idx) const { return kind == 0 ? 1 + idx : nFactory() + 2 + idx; }
    bool validRow(int r) const { if (r < 0) return false; const auto t = rowAt(r).type; return t == 1 || t == 3; }
    static juce::String p3(int n) { return juce::String(n).paddedLeft('0', 3); }
    juce::String rowName(int r) const
    {
        if (r < 0) return {};
        const auto w = rowAt(r);
        return w.type == 1 ? proc.getProgramName(w.idx) : w.type == 3 ? proc.userName(w.idx) : juce::String();
    }

    int getNumRows() override { return 1 + nFactory() + 1 + AnvilProcessor::kUserSlots; }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool) override
    {
        const auto r = rowAt(row);
        if (r.type == 0 || r.type == 2)
        {
            g.setColour(juce::Colour(0xff1a1d23)); g.fillRect(0, 0, w, h);
            g.setColour(juce::Colour(0xff5b6372)); g.fillRect(0, h - 1, w, 1);
            g.setColour(juce::Colour(0xfff0f3f8)); g.setFont(juce::Font(12.0f, juce::Font::bold));
            g.drawText(r.type == 0 ? juce::String("FACTORY   (READ ONLY)") : "USER   (" + juce::String(AnvilProcessor::kUserSlots) + " SLOTS)",
                       10, 0, w - 10, h, juce::Justification::centredLeft, false);
            return;
        }
        const bool sel = row == selRow;
        const bool used = r.type == 1 || proc.userUsed(r.idx);
        g.setColour(sel ? juce::Colour(0xff5b5e65) : ((row & 1) ? juce::Colour(0xff111317) : juce::Colour(0xff0b0c0e)));
        g.fillRect(0, 0, w, h);
        g.setColour(sel ? juce::Colours::white : (used ? juce::Colour(0xffe4e8ef) : juce::Colour(0xff626a78)));
        g.setFont(juce::Font(juce::Font::getDefaultMonospacedFontName(), 13.0f, juce::Font::plain));
        const auto num = r.type == 1 ? "F" + juce::String(r.idx + 1).paddedLeft('0', 2) : p3(r.idx + 1);
        const auto nm = r.type == 1 ? proc.getProgramName(r.idx) : (used ? proc.userName(r.idx) : juce::String("-- empty --"));
        g.drawText(num, 10, 0, 50, h, juce::Justification::centredLeft, false);
        g.drawText(nm, 60, 0, w - 160, h, juce::Justification::centredLeft, true);
        const bool loaded = (r.type == 1 && proc.currentKind() == 0 && proc.getCurrentProgram() == r.idx)
                         || (r.type == 3 && proc.currentKind() == 1 && proc.currentUserSlot() == r.idx);
        if (loaded) { g.setFont(juce::Font(10.0f, juce::Font::bold)); g.drawText("LOADED", w - 90, 0, 80, h, juce::Justification::centredRight, false); }
    }
    void listBoxItemClicked(int row, const juce::MouseEvent&) override { select(row); }
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override { select(row); if (validRow(row)) doLoad(row); }

    void select(int row)
    {
        if (!validRow(row)) return;
        selRow = row; resetConfirm();
        nameEd.setText(rowName(row), false);
        list.repaint();
    }
    void resetConfirm()
    {
        if (confirmSave) { confirmSave = false; saveB.setButtonText("SAVE"); }
        if (confirmDel) { confirmDel = false; delB.setButtonText("DELETE"); }
    }
    void say(const juce::String& s) { status = s; repaint(frame); startTimer(3500); }
    void timerCallback() override { stopTimer(); status.clear(); repaint(frame); }

    void doLoad(int row)
    {
        const auto r = rowAt(row);
        if (r.type == 1) proc.loadProgram(r.idx);
        else if (!proc.loadUser(r.idx)) { say("EMPTY SLOT"); return; }
        say("LOADED");
        nameEd.setText(rowName(row), false);
        resetConfirm();
        list.repaint();
    }

    void doSave()
    {
        if (!validRow(selRow)) { say("PICK A SLOT"); return; }
        const auto r = rowAt(selRow);
        int slot = r.idx;
        if (r.type == 1)
        {
            slot = proc.firstFreeUser();
            if (slot < 0) { say("USER BANK IS FULL"); return; }
        }
        else if (proc.userUsed(slot) && !confirmSave)
        {
            resetConfirm(); confirmSave = true; saveB.setButtonText("OVERWRITE?"); return;
        }
        proc.saveUser(slot, nameEd.getText().trim());
        selRow = rowOf(1, slot);
        nameEd.setText(proc.userName(slot), false);
        resetConfirm();
        list.updateContent();
        list.scrollToEnsureRowIsOnscreen(selRow);
        list.repaint();
        say("SAVED IN " + p3(slot + 1));
    }

    void doDelete()
    {
        if (!validRow(selRow)) { say("PICK A SLOT"); return; }
        const auto r = rowAt(selRow);
        if (r.type == 1) { say("FACTORY IS READ ONLY"); return; }
        if (!proc.userUsed(r.idx)) { say("EMPTY SLOT"); return; }
        if (!confirmDel) { resetConfirm(); confirmDel = true; delB.setButtonText("SURE?"); return; }
        proc.clearUser(r.idx);
        nameEd.setText({}, false);
        resetConfirm();
        list.updateContent(); list.repaint();
        say("DELETED " + p3(r.idx + 1));
    }

    void doExport(bool bank)
    {
        juce::String data, fileName = "Anvil_bank.json";
        if (bank) data = proc.exportBank();
        else
        {
            if (!validRow(selRow)) { say("PICK A PRESET"); return; }
            const auto r = rowAt(selRow);
            data = proc.exportPreset(r.type == 3 ? 1 : 0, r.idx);
            if (data.isEmpty()) { say("EMPTY SLOT"); return; }
            fileName = juce::File::createLegalFileName("Anvil_" + rowName(selRow)) + ".json";
        }
        chooser = std::make_unique<juce::FileChooser>(bank ? "Export Anvil bank (.json)" : "Export Anvil preset (.json)",
                    juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(fileName), "*.json", true);
        juce::Component::SafePointer<PresetPanel> sp(this);
        chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
            [sp, data, bank](const juce::FileChooser& fc)
            {
                if (sp == nullptr) return;
                auto f = fc.getResult();
                if (f == juce::File()) return;
                if (!f.hasFileExtension("json")) f = f.getSiblingFile(f.getFileName() + ".json");
                sp->say(f.replaceWithText(data) ? (bank ? "BANK EXPORTED" : "PRESET EXPORTED") : "EXPORT FAILED");
            });
    }

    void doImport()
    {
        chooser = std::make_unique<juce::FileChooser>("Import Anvil bank or preset (.json)",
                    juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.json", true);
        juce::Component::SafePointer<PresetPanel> sp(this);
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [sp](const juce::FileChooser& fc)
            {
                if (sp == nullptr) return;
                const auto f = fc.getResult();
                if (f == juce::File()) return;
                const int n = sp->proc.importBank(f.loadFileAsString());
                sp->list.updateContent(); sp->list.repaint();
                sp->say(n <= 0 ? juce::String("INVALID FILE") : juce::String(n) + (n == 1 ? " PRESET IMPORTED" : " PRESETS IMPORTED"));
            });
    }

    AnvilProcessor& proc;
    std::function<void()> closeCb;
    juce::ListBox list;
    juce::TextEditor nameEd;
    juce::TextButton saveB{"SAVE"}, loadB{"LOAD"}, delB{"DELETE"}, impB{"IMPORT"}, expB{"EXPORT BANK"}, expOneB{"EXPORT PRESET"}, closeB{"CLOSE"};
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> frame;
    juce::String status;
    int selRow = -1;
    bool confirmSave = false, confirmDel = false;
};

// ------------------------------------------------------------------------------------------------ la ventana
AnvilEditor::AnvilEditor(AnvilProcessor& p) : juce::AudioProcessorEditor(p), proc_(p)
{
    addAndMakeVisible(content_);
    content_.setSize(kViewW, kViewH);
    buildPages();

    const char* names[] = {"PANEL", "SEQUENCER", "PATCH 1-3", "PATCH 4-6", "SETUP", "EFFECTS"};
    for (int i = 0; i < pages_.size() && i < 6; ++i)
    {
        auto* b = tabs_.add(new juce::TextButton(names[i]));
        b->setBounds(9 + i * 107, 8, 101, 29);
        b->setAlpha(0.0f);                  // el boton se ve en la foto
        b->setColour(juce::TextButton::textColourOffId, juce::Colour(0xffb4b8c0));
        b->setColour(juce::TextButton::textColourOnId, juce::Colours::white);
        b->onClick = [this, i] { showPage(i); };
        content_.addAndMakeVisible(b);
    }

    laf_.setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xf2171a1f));
    laf_.setColour(juce::PopupMenu::textColourId, juce::Colour(0xffd4d9e2));
    laf_.setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xff5b5e65));
    laf_.setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setLookAndFeel(&laf_);

    preset_ = std::make_unique<PresetModule>(proc_, [this] { openPresets(); });
    preset_->setTopLeftPosition(655, 8);
    content_.addAndMakeVisible(preset_.get());
    panel_ = std::make_unique<PresetPanel>(proc_, [this] { closePresets(); });
    panel_->setBounds(0, 0, kViewW, kViewH);
    content_.addChildComponent(panel_.get());

    readout_.setColour(juce::Label::backgroundColourId, juce::Colour(0xff0a0a0b));
    readout_.setColour(juce::Label::textColourId, juce::Colour(0xffffae2e));
    readout_.setColour(juce::Label::outlineColourId, juce::Colour(0xff3a3d42));
    readout_.setFont(juce::Font(juce::Font::getDefaultMonospacedFontName(), 14.0f, juce::Font::bold));
    readout_.setMinimumHorizontalScale(0.7f);
    readout_.setJustificationType(juce::Justification::centred);
    readout_.setInterceptsMouseClicks(false, false);
    readout_.setBounds(942, 11, 356, 23);
    readoutParam_ = kCutoff;
    content_.addAndMakeVisible(readout_);
    chassis_ = skinImage("chassis.png");
    header_ = juce::ImageCache::getFromMemory(BinaryData::panel_jpg, BinaryData::panel_jpgSize);

    showPage(proc_.uiPage);
    savedScale_ = proc_.uiScale;
    setResizable(true, true);
    setResizeLimits(kViewW / 2, kViewH / 2, kViewW * 2, kViewH * 2);
    getConstrainer()->setFixedAspectRatio((double)kViewW / (double)kViewH);
    setSize(juce::roundToInt(kViewW * savedScale_), juce::roundToInt(kViewH * savedScale_));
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
        if (pages_.isEmpty())                // PANEL: el diseno nuevo
        {
            panelView_ = new PanelView(proc_, [this](int i) { readoutParam_ = i; updateReadout(); });
            pages_.add(panelView_);
            panelView_->setBounds(0, 0, kViewW, kViewH);
            content_.addChildComponent(panelView_);
            panelView_->refresh();
            continue;
        }
        auto* page = pages_.add(new juce::Component());
        page->setBounds(0, kBar, kW, kH);
        page->setInterceptsMouseClicks(false, true);
        content_.addChildComponent(page);
        page->setTransform(juce::AffineTransform::scale((float)kViewW / (float)kW).translated(0.0f, 7.1f));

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
            if (pages_.size() == 2 && item->kind == SkinItem::Knob && index >= kPitch1 && index < kVel1 + kSteps)
            {                                    // SEQUENCER: las mismas perillas negras del PANEL
                item->black = true;
                item->image = juce::ImageCache::getFromMemory(BinaryData::panel_jpg, BinaryData::panel_jpgSize);
            }
            item->setBounds(rect);
            if (item->kind != SkinItem::Picture && item->kind != SkinItem::Value)
                item->setMouseCursor(juce::MouseCursor::PointingHandCursor);
            page->addAndMakeVisible(item.get());
            item->refresh();
            items_.add(item.release());
        }
    }
}

void AnvilEditor::openPresets()
{
    panel_->openNow();
    panel_->setVisible(true);
    panel_->toFront(true);
}

void AnvilEditor::closePresets() { panel_->setVisible(false); }

void AnvilEditor::showPage(int i)
{
    proc_.uiPage = juce::jlimit(0, juce::jmax(0, pages_.size() - 1), i);
    for (int k = 0; k < pages_.size(); ++k) pages_[k]->setVisible(k == proc_.uiPage);
    for (int k = 0; k < tabs_.size(); ++k) tabs_[k]->setToggleState(k == proc_.uiPage, juce::dontSendNotification);
    repaint();
    hideBubble();
}

void AnvilEditor::showBubble(SkinItem& item)
{
    if (item.index >= 0 && item.index != readoutParam_) { readoutParam_ = item.index; updateReadout(); }
}

void AnvilEditor::updateReadout()
{
    if (readoutParam_ < 0) return;
    const auto t = proc_.paramName(readoutParam_).toUpperCase() + ": " + proc_.valueText(readoutParam_);
    if (t != readout_.getText()) readout_.setText(t, juce::dontSendNotification);
}

void AnvilEditor::timerCallback()
{
    for (auto* item : items_) item->refresh();
    if (panelView_ != nullptr) panelView_->refresh();
    if (preset_ != nullptr) preset_->refresh();
    updateReadout();
}

void AnvilEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff0a0a0b));
    g.addTransform(juce::AffineTransform::scale((float)getWidth() / (float)kViewW));
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.drawImage(chassis_, juce::Rectangle<float>(0.0f, 7.1f, (float)kViewW, (float)kTotalH * kViewW / kW));
    // la barra de arriba de la foto en todas las paginas, con la pestana activa marcada
    g.drawImage(header_, 0, 0, kViewW, 45, 0, 0, kViewW, 45);
    if (proc_.uiPage > 0)
    {
        g.setColour(juce::Colour(0xffffae2e));
        g.fillRect(14 + proc_.uiPage * 107, 37, 91, 3);
    }
}

// ------------------------------------------------------------------------------------------------ botones oscuros con relieve
void AnvilLaf::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced(0.5f);
    const bool on = b.getToggleState();
    juce::Colour top = on ? juce::Colour(0xff5a5d63) : juce::Colour(0xff3a3c41);
    juce::Colour bot = on ? juce::Colour(0xff34363b) : juce::Colour(0xff1d1e21);
    if (highlighted) { top = top.brighter(0.12f); bot = bot.brighter(0.10f); }
    if (down) std::swap(top, bot);
    g.setColour(juce::Colour(0x99000000)); g.fillRoundedRectangle(r.translated(0.0f, 1.5f), 4.0f);
    g.setGradientFill(juce::ColourGradient(top, 0.0f, r.getY(), bot, 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(juce::Colour(0x38ffffff)); g.drawLine(r.getX() + 4.0f, r.getY() + 1.0f, r.getRight() - 4.0f, r.getY() + 1.0f, 1.0f);
    g.setColour(juce::Colours::black); g.drawRoundedRectangle(r, 4.0f, 1.0f);
}

void AnvilLaf::drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont(juce::Font(12.5f, juce::Font::bold));
    const auto col = b.findColour(b.getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId);
    const auto area = b.getLocalBounds().reduced(4, 1);
    g.setColour(juce::Colour(0xcc000000)); g.drawText(b.getButtonText(), area.translated(1, 1), juce::Justification::centred, true);
    g.setColour(col); g.drawText(b.getButtonText(), area, juce::Justification::centred, true);
}

void AnvilEditor::resized()
{
    const float s = (float)getWidth() / (float)kViewW;
    content_.setTransform(juce::AffineTransform::scale(s));
    if (savedScale_ > 0.0f) proc_.uiScale = s;
}
