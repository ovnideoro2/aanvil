// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Stephane Schmitz (Anvil). Extraido de src/Anvil.cpp para el port VST3; no depende de JUCE.
#pragma once

#include "engine.h"
#include "program_levels.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

namespace anvil {

// The order is permanent (projects keep parameter numbers): new parameters go at the end.
enum P
{
    kV1Freq = 0, kV1Shape, kV1Env, kSeqMod, kV1Level, kVcoDecay,
    kV2Freq, kV2Shape, kV2Env, kSync, kV2Level, kFm,
    kNoiseColor, kNoise, kVcaMode, kVcaDecay, kVolume,
    kVcfMode, kCutoff, kRes, kVcfDecay, kVcfEnv, kVcfMod,
    kTempo, kClock, kScale,
    kPitch1, kVel1 = kPitch1 + kSteps,
    kTrigger = kVel1 + kSteps, kRun, kAdvance, kStepView,
    kCable1 = kStepView + 1,                     // each cable: its source, its destination, its amount
    kNoteMode = kCable1 + 3 * kCables, kRange, kQuantize, kLength, kVcoReset,
    kProgram, kProgramView,
    kFxBase,                                     // 1.1: each VCO's effect: type, mix, two parameters, PRE or POST
    kNumParams = kFxBase + 2 * 5
};
static_assert(kTrigger == 42 && kCable1 == 46 && kNoteMode == 64 && kFxBase == 71 && kNumParams == 81, "the parameters' numbers are permanent");
constexpr int kFxType = 0, kFxMix = 1, kFxP1 = 2, kFxP2 = 3, kFxPlace = 4;
inline int fxParam(int slot, int which) { return kFxBase + 5 * slot + which; }

const double kScaleQuarters[8] = {1.0, 0.5, 0.25, 0.125, 2.0 / 3.0, 1.0 / 3.0, 1.0 / 6.0, 1.0 / 12.0};
const float kRangeOct[3] = {5.0f, 2.0f, 1.0f};

// for the programs: a decay's knob for a time, a cutoff's for a frequency, a FREQUENCY for Hz
inline float D(float seconds) { return 100.0f * std::log2(seconds / 0.004f) / 11.0f; }
inline float CUT(float hz) { return 100.0f * std::log(hz / 20.0f) / std::log(1000.0f); }
inline float HZ(float hz) { return std::log2(hz / kBaseHz); }

// ------------------------------------------------------------------------------------- factory programs
struct Set { int p; float v; };
struct ProgramDef { const char* name; std::vector<Set> sets; };

#define VEL(a, b, c, d, e, f, g, h) {kVel1, a}, {kVel1 + 1, b}, {kVel1 + 2, c}, {kVel1 + 3, d}, {kVel1 + 4, e}, {kVel1 + 5, f}, {kVel1 + 6, g}, {kVel1 + 7, h}
#define PIT(a, b, c, d, e, f, g, h) {kPitch1, a}, {kPitch1 + 1, b}, {kPitch1 + 2, c}, {kPitch1 + 3, d}, {kPitch1 + 4, e}, {kPitch1 + 5, f}, {kPitch1 + 6, g}, {kPitch1 + 7, h}
// semitones on a one-octave PITCH range, quantized
#define SEMI(a, b, c, d, e, f, g, h) {kRange, 2}, {kQuantize, 1}, PIT(a * 100.0f / 12, b * 100.0f / 12, c * 100.0f / 12, d * 100.0f / 12, e * 100.0f / 12, f * 100.0f / 12, g * 100.0f / 12, h * 100.0f / 12)
#define CABLE(k, s, d, a) {kCable1 + 3 * (k), (float)(s)}, {kCable1 + 3 * (k) + 1, (float)(d)}, {kCable1 + 3 * (k) + 2, a}
#define OSC1(hz, shape, lvl) {kV1Freq, HZ(hz)}, {kV1Shape, shape}, {kV1Level, lvl}
#define OSC2(hz, shape, lvl) {kV2Freq, HZ(hz)}, {kV2Shape, shape}, {kV2Level, lvl}
#define FILTER(hp, hz, res, env, dec) {kVcfMode, hp}, {kCutoff, CUT(hz)}, {kRes, res}, {kVcfEnv, env}, {kVcfDecay, D(dec)}
// VCO k's effect (k: 0 or 1; post: 1 POST, 0 PRE)
#define FX(k, type, mix, p1, p2, post) {fxParam(k, kFxType), (float)(anvfx::type)}, {fxParam(k, kFxMix), mix}, {fxParam(k, kFxP1), p1}, \
                                        {fxParam(k, kFxP2), p2}, {fxParam(k, kFxPlace), (float)(post)}

inline const std::vector<ProgramDef>& factoryPrograms()
{
    static const std::vector<ProgramDef> progs = {
        // ---- drums
        {"ANVIL KICK", {OSC1(45, 0, 85), {kV1Env, 45}, {kVcoDecay, D(0.06f)}, {kSeqMod, 1}, FILTER(0, 900, 10, 30, 0.15f),
                        {kVcaDecay, D(0.45f)}, VEL(100, 0, 0, 0, 100, 0, 0, 0)}},
        {"DEEP KICK", {OSC1(38, 0, 90), {kV1Env, 55}, {kVcoDecay, D(0.12f)}, {kSeqMod, 1}, FILTER(0, 400, 20, 25, 0.3f),
                       {kVcaDecay, D(1.2f)}, VEL(100, 0, 0, 0, 0, 0, 60, 0)}},
        {"CLICK KICK", {OSC1(52, 0, 85), {kV1Env, 40}, {kVcoDecay, D(0.04f)}, {kSeqMod, 1}, {kNoise, 35},
                        FILTER(0, 300, 0, 60, 0.03f), {kVcaDecay, D(0.35f)}, VEL(100, 0, 0, 0, 100, 0, 0, 0)}},
        {"ZAP KICK", {OSC1(50, 1, 70), {kV1Env, 80}, {kVcoDecay, D(0.09f)}, {kSeqMod, 1}, FILTER(0, 500, 50, 50, 0.08f),
                      {kVcaDecay, D(0.4f)}, VEL(100, 0, 0, 0, 100, 0, 0, 0)}},
        {"SNARE", {OSC1(190, 0, 60), {kV1Env, 25}, {kVcoDecay, D(0.05f)}, OSC2(330, 0, 25), {kSeqMod, 1}, {kNoise, 85},
                   FILTER(0, 3500, 15, 20, 0.12f), {kVcaDecay, D(0.22f)}, VEL(0, 0, 0, 0, 100, 0, 0, 25)}},
        {"CLOSED HAT", {{kV1Level, 0}, {kNoise, 100}, {kSeqMod, 1}, FILTER(1, 7000, 20, 0, 0.1f), {kVcaDecay, D(0.06f)},
                        VEL(80, 40, 100, 40, 80, 40, 100, 40)}},
        {"OPEN HAT", {OSC1(3100, 1, 20), OSC2(4100, 1, 20), {kNoise, 100}, {kSeqMod, 1}, FILTER(1, 6000, 25, 0, 0.1f),
                      {kVcaDecay, D(0.45f)}, VEL(0, 0, 100, 0, 0, 0, 100, 0)}},
        {"RIMSHOT", {OSC1(480, 0, 70), {kV1Env, 15}, {kVcoDecay, D(0.02f)}, OSC2(1700, 1, 25), {kSeqMod, 1},
                     FILTER(1, 400, 30, 0, 0.1f), {kVcaDecay, D(0.05f)}, VEL(0, 0, 0, 90, 0, 0, 100, 0)}},
        {"COWBELL", {OSC1(545, 1, 60), OSC2(815, 1, 60), {kSeqMod, 1}, FILTER(0, 2500, 40, 20, 0.1f), {kVcaDecay, D(0.3f)},
                     VEL(100, 0, 60, 100, 0, 60, 100, 0)}},
        {"CONGAS", {OSC1(200, 0, 80), {kV1Env, 18}, {kVcoDecay, D(0.03f)}, FILTER(0, 1500, 35, 25, 0.1f), {kVcaDecay, D(0.3f)},
                    SEMI(0, 0, 7, 0, 0, 7, 5, 0), VEL(100, 0, 70, 60, 0, 90, 80, 0)}},
        {"WOOD BLOCK", {OSC1(900, 0, 70), FILTER(0, 1200, 70, 40, 0.04f), {kVcaDecay, D(0.12f)},
                        SEMI(0, 5, 0, 7, 0, 5, 12, 0), VEL(100, 60, 0, 80, 0, 70, 90, 0)}},
        {"FM TOMS", {OSC1(110, 0, 70), {kV1Env, 30}, {kVcoDecay, D(0.15f)}, OSC2(160, 0, 40), {kFm, 20},
                     FILTER(0, 2000, 20, 30, 0.2f), {kVcaDecay, D(0.35f)}, SEMI(0, 0, -5, 0, 0, -5, 3, -9),
                     VEL(100, 0, 80, 0, 90, 60, 0, 70)}},
        {"ELECTRO TOMS", {OSC1(90, 0, 80), {kV1Env, 50}, {kVcoDecay, D(0.2f)}, OSC2(91, 1, 20), FILTER(0, 1200, 25, 30, 0.2f),
                          {kVcaDecay, D(0.45f)}, SEMI(12, 0, 7, 0, 5, 0, 0, -5), VEL(100, 0, 90, 0, 80, 0, 70, 60)}},
        {"SHAKER", {{kV1Level, 0}, {kNoise, 100}, {kSeqMod, 1}, FILTER(1, 5000, 10, 0, 0.1f), {kVcaDecay, D(0.09f)},
                    VEL(100, 50, 70, 50, 100, 50, 70, 50)}},
        {"DRUM KIT", {OSC1(55, 0, 85), {kV1Env, 40}, {kVcoDecay, D(0.06f)}, FILTER(0, 1800, 10, 30, 0.1f), {kVcaDecay, D(0.4f)},
                      {kRange, 1}, PIT(-20, 0, 0, 0, 90, 0, -20, 90), VEL(100, 0, 0, 0, 100, 0, 70, 40),
                      CABLE(0, SrcPitch, DstVcaDecay, -50), CABLE(1, SrcPitch, DstNoiseLvl, 100)}},
        {"METAL HITS", {OSC1(180, 1, 0), OSC2(520, 1, 80), {kSync, 1}, {kV2Env, 40}, {kVcoDecay, D(0.08f)}, {kFm, 30},
                        {kSeqMod, 0}, FILTER(1, 800, 30, 0, 0.1f), {kVcaDecay, D(0.25f)}, {kRange, 1},
                        PIT(0, 29, 0, 50, -21, 0, 42, 13), VEL(100, 40, 70, 40, 100, 40, 70, 90)}},
        {"HP CLANG", {OSC1(310, 1, 60), OSC2(457, 1, 60), {kFm, 50}, {kSeqMod, 1}, FILTER(1, 1500, 60, 30, 0.1f),
                      {kVcaDecay, D(0.6f)}, VEL(100, 0, 0, 0, 0, 0, 80, 0)}},
        // ---- basses and sequences
        {"ACID STEPS", {OSC1(65.4f, 1, 80), FILTER(0, 250, 75, 55, 0.18f), {kVcaDecay, D(0.3f)},
                        SEMI(0, 0, 12, 0, 3, 0, 10, 7), VEL(100, 60, 90, 50, 100, 40, 80, 70)}},
        {"PLUCK BASS", {OSC1(65.4f, 1, 80), OSC2(65.7f, 1, 60), FILTER(0, 200, 30, 45, 0.12f), {kVcaDecay, D(0.25f)},
                        SEMI(0, 0, 0, 12, 0, 0, 7, 5), VEL(100, 0, 80, 60, 0, 90, 70, 0)}},
        {"RUBBER BASS", {OSC1(55, 0, 85), {kV1Env, -15}, {kVcoDecay, D(0.15f)}, FILTER(0, 400, 50, 35, 0.15f),
                         {kVcaDecay, D(0.35f)}, SEMI(0, 0, 0, 7, 0, 0, 5, 12), VEL(100, 0, 70, 90, 0, 80, 60, 70)}},
        {"FM BASS", {OSC1(65.4f, 0, 60), OSC2(130.8f, 0, 50), {kFm, 35}, FILTER(0, 600, 20, 30, 0.2f), {kVcaDecay, D(0.3f)},
                     SEMI(0, 0, 12, 0, -2, 0, 10, 0), VEL(100, 0, 80, 0, 90, 0, 70, 60)}},
        {"DARK PULSE", {OSC1(41.2f, 1, 80), {kV1Env, 10}, {kVcoDecay, D(0.03f)}, OSC2(82.6f, 1, 40), {kSeqMod, 1},
                        FILTER(0, 150, 40, 40, 0.1f), {kVcaDecay, D(0.2f)}, VEL(100, 60, 100, 60, 100, 60, 100, 60)}},
        {"TECHNO STAB", {OSC1(130.8f, 1, 60), OSC2(196, 1, 60), {kSeqMod, 1}, FILTER(0, 500, 45, 50, 0.15f),
                         {kVcaDecay, D(0.25f)}, VEL(0, 0, 100, 0, 0, 0, 100, 0)}},
        {"SYNC SEQ", {OSC1(110, 1, 0), OSC2(300, 1, 80), {kSync, 1}, {kV2Env, 35}, {kVcoDecay, D(0.2f)},
                      FILTER(0, 2500, 30, 25, 0.2f), {kVcaDecay, D(0.3f)}, SEMI(0, 0, 3, 0, 7, 0, 5, 10),
                      VEL(100, 50, 80, 50, 100, 50, 80, 90)}},
        {"ARP BLIPS", {OSC1(523, 0, 70), OSC2(1046, 1, 20), FILTER(0, 3000, 20, 20, 0.1f), {kVcaDecay, D(0.12f)},
                       SEMI(0, 4, 7, 12, 7, 4, 0, -5), VEL(100, 70, 80, 70, 100, 70, 80, 60)}},
        {"MARIMBA", {OSC1(261.6f, 0, 80), OSC2(1046, 0, 15), FILTER(0, 2200, 15, 25, 0.15f), {kVcaDecay, D(0.45f)},
                     SEMI(0, 4, 7, 11, 12, 7, 4, 2), VEL(100, 60, 80, 60, 90, 60, 80, 50)}},
        {"BELL TONES", {OSC1(261.6f, 0, 50), OSC2(915.6f, 0, 50), {kFm, 45}, FILTER(0, 6000, 10, 20, 0.3f),
                        {kVcaDecay, D(1.5f)}, SEMI(0, 7, 12, 4, 0, 9, 7, 2), VEL(100, 0, 0, 80, 0, 0, 70, 0)}},
        // ---- the patch bay
        {"VELOCITY FM", {OSC1(130.8f, 0, 30), OSC2(196, 0, 70), FILTER(0, 3000, 20, 0, 0.1f), {kVcaDecay, D(0.3f)},
                         SEMI(0, 0, 7, 0, 5, 0, 3, 0), VEL(100, 30, 60, 20, 90, 40, 70, 10),
                         CABLE(0, SrcVel, DstFm, 100)}},
        {"TRILL HITS", {OSC1(7, 1, 0), OSC2(330, 0, 80), {kSeqMod, 0}, FILTER(0, 4000, 10, 0, 0.1f), {kVcaDecay, D(0.5f)},
                        VEL(100, 0, 0, 70, 0, 0, 90, 0), CABLE(0, SrcOsc1, DstOsc2Cv, 20)}},
        {"DECAY STEPS", {OSC1(100, 0, 80), {kV1Env, 30}, {kVcoDecay, D(0.05f)}, {kNoise, 20}, FILTER(0, 1500, 30, 30, 0.1f),
                         {kVcaDecay, D(0.2f)}, {kRange, 1}, PIT(-60, 40, -20, 80, -80, 20, 60, -40),
                         VEL(100, 70, 80, 60, 100, 50, 90, 70), CABLE(0, SrcPitch, DstVcaDecay, 100)}},
        {"DRUM ROLLS", {OSC1(8, 1, 0), OSC2(160, 0, 80), {kV2Env, 30}, {kVcoDecay, D(0.05f)}, {kSeqMod, 0}, {kNoise, 30},
                        FILTER(0, 1800, 30, 30, 0.1f), {kVcaDecay, D(0.08f)}, VEL(100, 0, 0, 60, 0, 0, 90, 30),
                        CABLE(0, SrcOsc1, DstTrig, 100)}},
        {"RAIN", {{kV1Level, 0}, {kNoise, 70}, {kNoiseColor, 1}, {kVcfMod, 60}, FILTER(0, 800, 85, 30, 0.05f),
                  {kVcaDecay, D(0.15f)}, PIT(30, -60, 80, -20, 50, -80, 10, 70), VEL(100, 60, 80, 40, 90, 70, 50, 80),
                  CABLE(0, SrcPitch, DstVcfMod, 100)}},
        // ---- effects
        {"LASER", {OSC1(200, 1, 70), {kV1Env, 90}, OSC2(203, 1, 40), {kV2Env, 90}, {kVcoDecay, D(0.25f)}, {kSeqMod, 1},
                   FILTER(0, 1500, 50, 40, 0.3f), {kVcaDecay, D(0.4f)}, VEL(100, 0, 0, 60, 0, 0, 80, 0)}},
        {"ROBOT TALK", {OSC1(90, 1, 50), OSC2(240, 1, 60), {kSync, 1}, {kV2Env, 30}, {kVcoDecay, D(0.3f)}, {kFm, 25},
                        FILTER(0, 700, 55, 45, 0.2f), {kVcaDecay, D(0.25f)}, {kRange, 1}, PIT(0, 40, -30, 60, 10, -50, 30, -10),
                        VEL(100, 80, 90, 70, 100, 60, 80, 90)}},
        {"NOISE SWEEPS", {{kV1Level, 0}, {kNoise, 100}, {kSeqMod, 1}, FILTER(0, 200, 60, 90, 0.6f), {kVcaDecay, D(0.6f)},
                          VEL(100, 0, 0, 0, 0, 0, 0, 0)}},
        {"SWELL", {OSC1(65.4f, 0, 70), OSC2(65.9f, 0, 70), {kVcaMode, 0}, {kSeqMod, 1}, FILTER(0, 300, 40, 40, 1.0f),
                   {kVcaDecay, D(2.5f)}, VEL(100, 0, 0, 0, 0, 0, 0, 0)}},
        // ---- the effect slots (1.1): POST effects ring on after the hit, PRE ones go through the filter and the VCA
        {"PLATE SNARE", {OSC1(190, 0, 60), {kV1Env, 25}, {kVcoDecay, D(0.05f)}, OSC2(330, 0, 25), {kSeqMod, 1}, {kNoise, 85},
                         FILTER(0, 3500, 15, 20, 0.12f), {kVcaDecay, D(0.22f)}, VEL(0, 0, 0, 0, 100, 0, 0, 25),
                         FX(0, FxPlate, 55, 45, 55, 1), FX(1, FxPlate, 55, 45, 55, 1)}},
        {"GATED KICK", {OSC1(45, 0, 85), {kV1Env, 45}, {kVcoDecay, D(0.06f)}, {kSeqMod, 1}, FILTER(0, 900, 10, 30, 0.15f),
                        {kVcaDecay, D(0.35f)}, VEL(100, 0, 0, 0, 100, 0, 0, 0), FX(0, FxGatedVerb, 45, 40, 45, 1)}},
        {"AMP KICK", {OSC1(42, 0, 85), {kV1Env, 55}, {kVcoDecay, D(0.08f)}, {kSeqMod, 1}, FILTER(0, 700, 15, 30, 0.2f),
                      {kVcaDecay, D(0.5f)}, VEL(100, 0, 0, 0, 100, 0, 70, 0), FX(0, FxAmp, 75, 55, 35, 0)}},
        {"DUB RIM", {OSC1(480, 0, 70), {kV1Env, 15}, {kVcoDecay, D(0.02f)}, OSC2(1700, 1, 25), {kSeqMod, 1},
                     FILTER(1, 400, 30, 0, 0.1f), {kVcaDecay, D(0.05f)}, VEL(0, 0, 0, 90, 0, 0, 100, 0),
                     FX(0, FxDelay, 50, 62.5f, 55, 1)}},
        {"ROOM TOMS", {OSC1(110, 0, 70), {kV1Env, 30}, {kVcoDecay, D(0.15f)}, OSC2(160, 0, 40), {kFm, 20},
                       FILTER(0, 2000, 20, 30, 0.2f), {kVcaDecay, D(0.35f)}, SEMI(0, 0, -5, 0, 0, -5, 3, -9),
                       VEL(100, 0, 80, 0, 90, 60, 0, 70), FX(0, FxRoom, 40, 35, 50, 1), FX(1, FxRoom, 40, 35, 50, 1)}},
        {"SPACE TOMS", {OSC1(90, 0, 80), {kV1Env, 50}, {kVcoDecay, D(0.2f)}, OSC2(91, 1, 20), FILTER(0, 1200, 25, 30, 0.2f),
                        {kVcaDecay, D(0.45f)}, SEMI(12, 0, 7, 0, 5, 0, 0, -5), VEL(100, 0, 90, 0, 80, 0, 70, 60),
                        FX(0, FxDeepVerb, 45, 55, 45, 1)}},
        {"TAPE COWBELL", {OSC1(545, 1, 60), OSC2(815, 1, 60), {kSeqMod, 1}, FILTER(0, 2500, 40, 20, 0.1f), {kVcaDecay, D(0.3f)},
                          VEL(100, 0, 60, 100, 0, 60, 100, 0), FX(0, FxTapeEcho, 40, 45, 45, 1), FX(1, FxTapeEcho, 40, 45, 45, 1)}},
        {"OCTAVE METAL", {OSC1(180, 1, 0), OSC2(520, 1, 80), {kSync, 1}, {kV2Env, 40}, {kVcoDecay, D(0.08f)}, {kFm, 30},
                          {kSeqMod, 0}, FILTER(1, 800, 30, 0, 0.1f), {kVcaDecay, D(0.25f)}, {kRange, 1},
                          PIT(0, 29, 0, 50, -21, 0, 42, 13), VEL(100, 40, 70, 40, 100, 40, 70, 90), FX(1, FxDualPitch, 45, 100, 55, 1)}},
        {"CHORUS PLUCK", {OSC1(65.4f, 1, 80), OSC2(65.7f, 1, 60), FILTER(0, 200, 30, 45, 0.12f), {kVcaDecay, D(0.25f)},
                          SEMI(0, 0, 0, 12, 0, 0, 7, 5), VEL(100, 0, 80, 60, 0, 90, 70, 0),
                          FX(0, FxChorus, 60, 40, 60, 0), FX(1, FxEnsemble, 60, 40, 60, 0)}},
        {"PHASER ACID", {OSC1(65.4f, 1, 80), FILTER(0, 250, 75, 55, 0.18f), {kVcaDecay, D(0.3f)},
                         SEMI(0, 0, 12, 0, 3, 0, 10, 7), VEL(100, 60, 90, 50, 100, 40, 80, 70), FX(0, FxPhaser, 65, 30, 60, 0)}},
        {"ROTARY PULSE", {OSC1(41.2f, 1, 80), {kV1Env, 10}, {kVcoDecay, D(0.03f)}, OSC2(82.6f, 1, 40), {kSeqMod, 1},
                          FILTER(0, 150, 40, 40, 0.1f), {kVcaDecay, D(0.2f)}, VEL(100, 60, 100, 60, 100, 60, 100, 60),
                          FX(0, FxRotary, 60, 80, 40, 0), FX(1, FxRotary, 60, 80, 40, 0)}},
        {"CRUSHED BLIPS", {OSC1(523, 0, 70), OSC2(1046, 1, 20), FILTER(0, 3000, 20, 20, 0.1f), {kVcaDecay, D(0.12f)},
                           SEMI(0, 4, 7, 12, 7, 4, 0, -5), VEL(100, 70, 80, 70, 100, 70, 80, 60), FX(0, FxDecimator, 45, 45.8f, 40, 1)}},
        {"INIT", {}},
    };
    return progs;
}
#undef VEL
#undef PIT
#undef SEMI
#undef CABLE
#undef OSC1
#undef OSC2
#undef FILTER
#undef FX

const int kNumPrograms = 49;


// ------------------------------------------------------------------------------------- definicion de parametros
struct ParamDef
{
    const char* id = "";
    std::string name;
    std::string idStr;
    float min = 0, max = 100, def = 0;
    std::vector<std::string> choices;      // vacio: continuo
    bool isLog = false, isBool = false;
    const char* unit = "";
};

inline std::array<ParamDef, kNumParams> makeParams()
{
    std::array<ParamDef, kNumParams> d;
    auto flt = [&](int i, std::string id, std::string name, float lo, float hi, float def, const char* unit) {
        auto& p = d[(size_t)i]; p.idStr = id; p.name = name; p.min = lo; p.max = hi; p.def = def; p.unit = unit;
    };
    auto pct = [&](int i, std::string id, std::string name, float def) { flt(i, id, name, 0, 100, def, "%"); };
    auto bip = [&](int i, std::string id, std::string name, float def) { flt(i, id, name, -100, 100, def, "%"); };
    auto cho = [&](int i, std::string id, std::string name, std::vector<std::string> c, int def) {
        flt(i, id, name, 0, (float)c.size() - 1, (float)def, ""); d[(size_t)i].choices = c;
    };
    auto boo = [&](int i, std::string id, std::string name, bool def) {
        flt(i, id, name, 0, 1, def ? 1.0f : 0.0f, ""); d[(size_t)i].isBool = true;
    };
    const std::vector<std::string> shapes = {"Triangle", "Square"};
    const std::vector<std::string> eight = {"1", "2", "3", "4", "5", "6", "7", "8"};

    flt(kV1Freq, "vco1_freq", "VCO1 Frequency", -5, 5, 0, "oct");
    cho(kV1Shape, "vco1_shape", "VCO1 Shape", shapes, ShTri);
    bip(kV1Env, "vco1_env", "VCO1 Envelope", 0);
    cho(kSeqMod, "seq_pitch_mod", "Seq Pitch Mod", {"OSC 2", "Off", "OSC 1&2"}, SeqBoth);
    pct(kV1Level, "vco1_level", "VCO1 Level", 80);
    pct(kVcoDecay, "vco_decay", "VCO EG Decay", 30);
    flt(kV2Freq, "vco2_freq", "VCO2 Frequency", -5, 5, 0, "oct");
    cho(kV2Shape, "vco2_shape", "VCO2 Shape", shapes, ShSquare);
    bip(kV2Env, "vco2_env", "VCO2 Envelope", 0);
    cho(kSync, "hard_sync", "Hard Sync", {"Off", "On"}, 0);
    pct(kV2Level, "vco2_level", "VCO2 Level", 0);
    pct(kFm, "fm_amount", "1-2 FM Amt", 0);
    cho(kNoiseColor, "noise_color", "Noise Color", {"White", "Pink"}, 0);
    pct(kNoise, "noise_level", "Noise/Ext", 0);
    cho(kVcaMode, "vca_mode", "VCA Mode", {"Slow", "Fast"}, 1);
    pct(kVcaDecay, "vca_decay", "VCA Decay", 50);
    pct(kVolume, "volume", "Volume", 70);
    cho(kVcfMode, "vcf_mode", "VCF Mode", {"LP", "HP"}, 0);
    pct(kCutoff, "cutoff", "Cutoff", 70);
    pct(kRes, "resonance", "Resonance", 0);
    pct(kVcfDecay, "vcf_decay", "VCF Decay", 40);
    bip(kVcfEnv, "vcf_env", "VCF Envelope", 0);
    pct(kVcfMod, "vcf_mod", "Noise/VCF Mod", 0);
    flt(kTempo, "tempo", "Tempo", 10, 10000, 120, "BPM"); d[kTempo].isLog = true;
    cho(kClock, "clock", "Clock", {"INT", "Notes", "HOST"}, ClockMpc);
    cho(kScale, "scale", "Scale", {"1/4", "1/8", "1/16", "1/32", "1/4T", "1/8T", "1/16T", "1/32T"}, 2);
    for (int i = 0; i < kSteps; ++i)
    {
        const std::string n = std::to_string(i + 1);
        bip(kPitch1 + i, "pitch" + n, "Pitch " + n, 0);
        pct(kVel1 + i, "vel" + n, "Vel " + n, 70);
    }
    boo(kTrigger, "trigger", "Trigger", false);
    boo(kRun, "run", "Play/Stop", true);
    boo(kAdvance, "advance", "Advance", false);
    cho(kStepView, "step", "Step", eight, 0);
    const std::vector<std::string> srcs = {"Off", "OSC 1", "OSC 2", "OSC EG", "Trigger", "Velocity", "Pitch", "VCF EG", "VCA", "VCA EG"};
    const std::vector<std::string> dsts = {"Off", "OSC1 CV", "OSC2 CV", "OSC Decay", "Adv/Clock", "Trigger", "Velocity", "Noise Level",
                                           "1-2 FM Amt", "Ext Audio", "Tempo", "Play/Stop", "VCF Mod", "VCF Decay", "VCA CV", "VCA Decay"};
    for (int c = 0; c < kCables; ++c)
    {
        const std::string n = std::to_string(c + 1);
        cho(kCable1 + 3 * c, "cable" + n + "_src", "Cable " + n + " From", srcs, 0);
        cho(kCable1 + 3 * c + 1, "cable" + n + "_dst", "Cable " + n + " To", dsts, 0);
        flt(kCable1 + 3 * c + 2, "cable" + n + "_amt", "Cable " + n + " Amount", -100, 100, 100, "%");
    }
    cho(kNoteMode, "note_mode", "Note Mode", {"Play", "Steps"}, 0);
    cho(kRange, "pitch_range", "Pitch Range", {"5 Oct", "2 Oct", "1 Oct"}, 0);
    cho(kQuantize, "quantize", "Quantize", {"Off", "Semitones"}, 0);
    cho(kLength, "length", "Length", eight, 7);
    cho(kVcoReset, "vco_reset", "VCO Reset", {"Free", "Reset"}, 0);
    std::vector<std::string> programs, fxNames;
    for (const ProgramDef& p : factoryPrograms()) programs.push_back(p.name);
    for (int t = 0; t < anvfx::kNumFx; ++t) fxNames.push_back(anvfx::fxNames()[t]);
    cho(kProgram, "program", "Program", programs, 0);
    cho(kProgramView, "program_view", "Program View", programs, 0);
    for (int k = 0; k < 2; ++k)
    {
        const std::string id = "fx" + std::to_string(k + 1), nm = "VCO" + std::to_string(k + 1) + " FX";
        cho(fxParam(k, kFxType), id + "_type", nm + " Type", fxNames, 0);
        pct(fxParam(k, kFxMix), id + "_mix", nm + " Mix", 30);
        pct(fxParam(k, kFxP1), id + "_p1", nm + " Param 1", 50);
        pct(fxParam(k, kFxP2), id + "_p2", nm + " Param 2", 50);
        cho(fxParam(k, kFxPlace), id + "_place", nm + " Place", {"Pre", "Post"}, 1);
    }
    return d;
}

using Values = std::array<float, kNumParams>;

// los valores (reales, no normalizados) de un programa
inline Values programValues(int k, const std::array<ParamDef, kNumParams>& defs)
{
    Values v{};
    for (int i = 0; i < kNumParams; ++i) v[(size_t)i] = defs[(size_t)i].def;
    for (const Set& s : factoryPrograms()[(size_t)k].sets) v[(size_t)s.p] = s.v;
    if (k < (int)(sizeof(kProgramVolume) / sizeof(kProgramVolume[0])) && kProgramVolume[k] >= 0.0f) v[kVolume] = kProgramVolume[k];
    v[kProgram] = v[kProgramView] = (float)k;
    return v;
}

inline int asInt(const Values& v, int i) { return (int)std::lround(v[(size_t)i]); }

inline Settings settingsFrom(const Values& v)
{
    Settings s;
    auto pc = [&](int i) { return v[(size_t)i] * 0.01f; };
    s.f1Oct = v[kV1Freq]; s.f2Oct = v[kV2Freq];
    s.shape1 = asInt(v, kV1Shape); s.shape2 = asInt(v, kV2Shape);
    s.env1 = pc(kV1Env); s.env2 = pc(kV2Env);
    s.seqMod = asInt(v, kSeqMod);
    s.lvl1 = pc(kV1Level); s.lvl2 = pc(kV2Level);
    s.vcoDecay = pc(kVcoDecay);
    s.sync = asInt(v, kSync) == 1;
    s.fm = pc(kFm);
    s.pink = asInt(v, kNoiseColor) == 1;
    s.noise = pc(kNoise);
    s.fast = asInt(v, kVcaMode) == 1;
    s.vcaDecay = pc(kVcaDecay); s.volume = pc(kVolume);
    s.hp = asInt(v, kVcfMode) == 1;
    s.cutoff = pc(kCutoff); s.res = pc(kRes); s.vcfDecay = pc(kVcfDecay); s.vcfEnv = pc(kVcfEnv); s.vcfMod = pc(kVcfMod);
    s.rangeOct = kRangeOct[std::clamp(asInt(v, kRange), 0, 2)];
    s.quantize = asInt(v, kQuantize) == 1;
    s.vcoReset = asInt(v, kVcoReset) == 1;
    for (int c = 0; c < kCables; ++c)
    {
        s.cableSrc[c] = asInt(v, kCable1 + 3 * c);
        s.cableDst[c] = asInt(v, kCable1 + 3 * c + 1);
        s.cableAmt[c] = pc(kCable1 + 3 * c + 2);
    }
    for (int k = 0; k < 2; ++k)
    {
        s.fxType[k] = std::clamp(asInt(v, fxParam(k, kFxType)), 0, anvfx::kNumFx - 1);
        s.fxMix[k] = pc(fxParam(k, kFxMix));
        s.fxP1[k] = pc(fxParam(k, kFxP1));
        s.fxP2[k] = pc(fxParam(k, kFxP2));
        s.fxPost[k] = asInt(v, fxParam(k, kFxPlace)) == 1;
    }
    return s;
}

inline Seq seqFrom(const Values& v)
{
    Seq q;
    q.clock = asInt(v, kClock);
    q.bpm = v[kTempo];
    q.stepQuarters = kScaleQuarters[std::clamp(asInt(v, kScale), 0, 7)];
    q.length = asInt(v, kLength) + 1;
    for (int i = 0; i < kSteps; ++i) { q.pitch[i] = v[(size_t)(kPitch1 + i)] * 0.01f; q.vel[i] = v[(size_t)(kVel1 + i)] * 0.01f; }
    return q;
}

}  // namespace anvil
