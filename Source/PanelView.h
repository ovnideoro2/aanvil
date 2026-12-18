// SPDX-License-Identifier: GPL-3.0-only
// La pagina PANEL: la foto del diseno es el fondo y encima se mueven solo las partes vivas.
#pragma once
#include "PluginProcessor.h"
#include "BinaryData.h"

class PanelView : public juce::Component
{
public:
    PanelView(AnvilProcessor& p, std::function<void(int)> touchFn) : proc(p), touch(std::move(touchFn))
    {
        using namespace anvil;
        bg = juce::ImageCache::getFromMemory(BinaryData::panel_jpg, BinaryData::panel_jpgSize);
        auto silver = [this](int i, float x, float y) { knobs.push_back({ i, x, y, 27.0f, 0.0f }); };   // radio 27: solo la perilla, sin la serigrafia
        silver(kV1Freq, 111, 265); silver(kV1Env, 294, 265); silver(kV1Level, 478, 265); silver(kVcoDecay, 597, 265);
        silver(kNoise, 781, 265); silver(kVcaDecay, 1103, 265); silver(kVolume, 1212, 265);
        silver(kV2Freq, 111, 404); silver(kV2Env, 294, 404); silver(kV2Level, 478, 404); silver(kFm, 597, 404);
        silver(kCutoff, 781, 404); silver(kRes, 890, 404); silver(kVcfDecay, 995, 404); silver(kVcfEnv, 1101, 404);
        silver(kVcfMod, 1210, 404); silver(kTempo, 110, 553);
        knobs.push_back({ kScale, 305, 557, 23.0f, 0.0f });
        const float x[8] = { 464, 569, 674, 779, 884, 989, 1094, 1199 };
        const float pa[8] = { -43, 8, -2, 75, -94, 31, 0, -22 }, va[8] = { 61, 17, 93, -12, 46, -1, 81, 30 };
        for (int s = 0; s < 8; ++s)
        {
            knobs.push_back({ kPitch1 + s, x[s], 552, 22.0f, pa[s] });
            knobs.push_back({ kVel1 + s, x[s], 659, 22.0f, va[s] });
        }
        // {parametro, centro, posicion de arriba, del medio (-1: no hay), de abajo}
        switches = { { kV1Shape, 204, 261, 1, -1, 0 }, { kSeqMod, 386, 261, 2, 1, 0 }, { kNoiseColor, 702, 261, 1, -1, 0 },
                     { kVcaMode, 1015, 261, 1, -1, 0 }, { kV2Shape, 204, 402, 1, -1, 0 }, { kSync, 387, 402, 1, -1, 0 },
                     { kVcfMode, 694, 402, 1, -1, 0 }, { kClock, 201, 554, 2, 1, 0 } };
    }

    // pestana SEQUENCER: la misma seccion del PANEL (desde y = kSeqTop de la foto), centrada
    static constexpr int kSeqTop = 460;
    bool seqOnly = false;
    bool hitTest(int, int y) override { return ! seqOnly || y >= kSeqTop; }

    void refresh()      // redibuja solo lo que cambio
    {
        shown.resize(knobs.size() + switches.size(), -1.0f);
        size_t i = 0;
        auto check = [this, &i](float value, float x, float y, int rx, int ry)
        {
            if (value != shown[i]) { shown[i] = value; repaint((int) x - rx, (int) y - ry, 2 * rx, 2 * ry); }
            ++i;
        };
        for (const auto& n : knobs) check(proc.normalised(n.index), n.x, n.y, (int) n.r + 2, (int) n.r + 2);
        for (const auto& s : switches) check((float) proc.choiceIndex(s.index), s.x, s.y, 24, 28);

        juce::String cables, lights;
        for (int c = 0; c < anvil::kCables; ++c) cables << proc.choiceIndex(cable(c)) << '-' << proc.choiceIndex(cable(c) + 1) << ';';
        lights << step() << (int) running() << held;
        if (cables != lastCables) { lastCables = cables; repaint(); }
        if (lights != lastLights)
        {
            lastLights = lights;
            repaint(440, 590, 790, 32);      // LEDs de los pasos
            repaint(90, 615, 260, 85);       // TRIGGER, PLAY y ADVANCE
        }
    }

    void paint(juce::Graphics& g) override
    {
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        if (seqOnly) g.reduceClipRegion(0, kSeqTop, bg.getWidth(), bg.getHeight() - kSeqTop);
        g.drawImageAt(bg, 0, 0);

        for (const auto& n : knobs)
        {
            if (! g.clipRegionIntersects(juce::Rectangle<float>(n.x - n.r, n.y - n.r, n.r * 2, n.r * 2).getSmallestIntegerContainer())) continue;
            const float n01 = proc.normalised(n.index);
            float deg = -135.0f + 270.0f * n01;
            if (n.index == anvil::kScale)
            {
                const float a[8] = { -109, -80, -52, -19, 20, 54, 80, 108 };
                deg = a[juce::jlimit(0, 7, proc.choiceIndex(n.index))];
            }
            juce::Graphics::ScopedSaveState save(g);
            juce::Path disc; disc.addEllipse(n.x - n.r, n.y - n.r, n.r * 2, n.r * 2);
            g.reduceClipRegion(disc);
            if (n.index == anvil::kScale)          // la foto trae dos lineas: se usa la perilla de TEMPO
                g.drawImageTransformed(bg, juce::AffineTransform::translation(-110.0f, -553.0f).rotated(juce::degreesToRadians(deg))
                                               .scaled(n.r / 27.0f).translated(n.x, n.y));
            else
                g.drawImageTransformed(bg, juce::AffineTransform::rotation(juce::degreesToRadians(deg - n.baked), n.x, n.y));
        }

        for (const auto& s : switches)
        {
            const int v = proc.choiceIndex(s.index);
            stamp(g, (v == s.down) ? juce::Point<float>(694, 402) : juce::Point<float>(204, 261), { s.x, s.y }, 18, 22);
            if (v == s.mid)      // palanca al centro: se ve de frente
            {
                g.setColour(juce::Colour(0xff101011)); g.fillEllipse(s.x - 9, s.y - 9, 18, 18);
                g.setGradientFill(juce::ColourGradient(juce::Colour(0xffe8e8e8), s.x - 4, s.y - 5, juce::Colour(0xff55575a), s.x + 6, s.y + 7, true));
                g.fillEllipse(s.x - 7, s.y - 7, 14, 14);
            }
        }

        // LEDs de los pasos, de PLAY y de TRIGGER; boton PLAY encendido o apagado
        for (int i = 0; i < 8; ++i)
            stamp(g, { i == step() ? 464.0f : 569.0f, 606 }, { 464.0f + 105.0f * (float) i, 606 }, 14, 14);
        stamp(g, { running() ? 218.0f : 126.0f, 631 }, { 218, 631 }, 13, 13);
        if (! running()) stamp(g, { 311, 669 }, { 219, 669 }, 29, 25);
        if (held == anvil::kTrigger) stamp(g, { 219, 669 }, { 126, 669 }, 29, 25);
        if (held == anvil::kAdvance) stamp(g, { 219, 669 }, { 311, 669 }, 29, 25);

        for (int c = 0; c < anvil::kCables; ++c)
        {
            const int s = proc.choiceIndex(cable(c)), d = proc.choiceIndex(cable(c) + 1);
            if (s > 0 && d > 0) drawCable(g, outJack(s), inJack(d), c);
        }
        if (from > 0) drawCable(g, outJack(from), mouse, 0);
        if (to > 0) drawCable(g, inJack(to), mouse, 0);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        using namespace anvil;
        const auto p = e.position;
        mouse = p;
        for (int s = 1; s < kNumSrc; ++s) if (p.getDistanceFrom(outJack(s)) < 18) { from = s; return; }
        for (int d = 1; d < kNumDst; ++d)
            if (p.getDistanceFrom(inJack(d)) < 18)
            {
                if (e.mods.isPopupMenu() || e.getNumberOfClicks() > 1) unplug(d); else to = d;
                return;
            }
        for (const auto& n : knobs)
            if (p.getDistanceFrom({ n.x, n.y }) < n.r + 4)
            {
                drag = n.index; start = proc.param(drag)->getValue();
                proc.param(drag)->beginChangeGesture(); touch(drag); return;
            }
        for (const auto& s : switches)
            if (std::abs(p.x - s.x) < 24 && std::abs(p.y - s.y) < 36)
            {
                const int cur = proc.choiceIndex(s.index);
                int next = cur == s.up ? s.down : s.up;
                if (s.mid >= 0)        // tres posiciones: un paso hacia donde se hizo clic
                    next = p.y < s.y ? (cur == s.down ? s.mid : s.up) : (cur == s.up ? s.mid : s.down);
                set(s.index, (float) next / (float) (proc.numChoices(s.index) - 1)); touch(s.index); return;
            }
        const juce::Point<float> trig(126, 669), play(219, 669), adv(311, 669);
        if (p.getDistanceFrom(play) < 30) set(kRun, running() ? 0.0f : 1.0f);
        else if (p.getDistanceFrom(trig) < 30) { held = kTrigger; proc.pressKey(held); }
        else if (p.getDistanceFrom(adv) < 30) { held = kAdvance; proc.pressKey(held); }
        refresh();
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        mouse = e.position;
        if (from > 0 || to > 0) { repaint(); return; }
        if (drag < 0) return;
        const float range = e.mods.isShiftDown() ? 1200.0f : 200.0f;
        move(drag, start + (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / range);
        touch(drag);
    }
    void mouseUp(const juce::MouseEvent& e) override
    {
        for (int d = 1; from > 0 && d < anvil::kNumDst; ++d) if (e.position.getDistanceFrom(inJack(d)) < 18) plug(from, d);
        for (int s = 1; to > 0 && s < anvil::kNumSrc; ++s) if (e.position.getDistanceFrom(outJack(s)) < 18) plug(s, to);
        if (drag >= 0) proc.param(drag)->endChangeGesture();
        drag = -1; from = to = held = 0;
        repaint();
    }
    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        for (const auto& n : knobs)
            if (e.position.getDistanceFrom({ n.x, n.y }) < n.r + 4) {
                start = proc.param(n.index)->getDefaultValue();
                if (drag == n.index) move(n.index, start); else set(n.index, start);
            }
    }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        for (const auto& n : knobs)
            if (w.deltaY != 0 && e.position.getDistanceFrom({ n.x, n.y }) < n.r + 4)
            {
                const int c = proc.numChoices(n.index);
                const float d = c > 1 ? 1.0f / (float) (c - 1) : 0.02f;
                set(n.index, proc.param(n.index)->getValue() + (w.deltaY > 0 ? d : -d)); touch(n.index);
            }
    }

private:
    struct Knob { int index; float x, y, r, baked; };
    struct Switch { int index; float x, y; int up, mid, down; };

    static int cable(int c) { return anvil::kCable1 + 3 * c; }
    int step() const { return juce::roundToInt(proc.normalised(anvil::kStepView) * 7.0f); }
    bool running() const { return proc.normalised(anvil::kRun) > 0.5f; }
    static juce::Point<float> outJack(int s) { return s <= 5 ? juce::Point<float>(826.0f + 76.0f * (float) (s - 1), 92) : juce::Point<float>(902.0f + 76.0f * (float) (s - 6), 155); }
    static juce::Point<float> inJack(int d)
    {
        const float x[8] = { 293, 369, 445, 521, 597, 674, 750, 826 };
        return d <= 7 ? juce::Point<float>(x[d - 1], 92) : juce::Point<float>(x[d - 8], 155);
    }
    void stamp(juce::Graphics& g, juce::Point<float> src, juce::Point<float> dst, float rx, float ry)
    {
        juce::Graphics::ScopedSaveState save(g);
        juce::Path e; e.addEllipse(dst.x - rx, dst.y - ry, rx * 2, ry * 2);
        g.reduceClipRegion(e);
        g.drawImageTransformed(bg, juce::AffineTransform::translation(dst.x - src.x, dst.y - src.y));
    }
    static void drawCable(juce::Graphics& g, juce::Point<float> a, juce::Point<float> b, int c)
    {
        const juce::uint32 col[6] = { 0xffd8382e, 0xfff4cc28, 0xff3d8bfd, 0xff60d260, 0xfff08a24, 0xffb46be0 };
        juce::Path p; p.startNewSubPath(a);
        const float sag = 30.0f + a.getDistanceFrom(b) * 0.15f;
        p.cubicTo(a.translated(0, sag), b.translated(0, sag), b);
        g.setColour(juce::Colour(col[c]).withAlpha(0.9f)); g.strokePath(p, juce::PathStrokeType(5.0f));
        for (auto q : { a, b }) g.fillEllipse(q.x - 7, q.y - 7, 14, 14);
    }
    void move(int i, float n)
    {
        auto* p = proc.param(i);
        p->setValueNotifyingHost(p->convertTo0to1(p->convertFrom0to1(juce::jlimit(0.0f, 1.0f, n))));
        refresh();
    }
    void set(int i, float n) { proc.param(i)->beginChangeGesture(); move(i, n); proc.param(i)->endChangeGesture(); }
    void setChoice(int i, int v) { set(i, (float) v / (float) (proc.numChoices(i) - 1)); }
    void plug(int s, int d)
    {
        int slot = -1;
        for (int c = anvil::kCables; --c >= 0;)
        {
            const int cs = proc.choiceIndex(cable(c)), cd = proc.choiceIndex(cable(c) + 1);
            if (cs == s && cd == d) return;
            if (cs == 0 || cd == 0) slot = c;
        }
        if (slot < 0) return;          // los 6 cables ya estan en uso
        setChoice(cable(slot), s); setChoice(cable(slot) + 1, d);
        set(cable(slot) + 2, 1.0f);
    }
    void unplug(int d)
    {
        for (int c = 0; c < anvil::kCables; ++c)
            if (proc.choiceIndex(cable(c) + 1) == d) { setChoice(cable(c), 0); setChoice(cable(c) + 1, 0); }
    }

    AnvilProcessor& proc;
    std::function<void(int)> touch;
    juce::Image bg;
    std::vector<Knob> knobs;
    std::vector<Switch> switches;
    juce::Point<float> mouse;
    juce::String lastCables, lastLights;
    std::vector<float> shown;
    int drag = -1, from = 0, to = 0, held = 0;
    float start = 0;
};
