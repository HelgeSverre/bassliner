#pragma once

// What the processor shows to the editor. The editor reads these values
// directly from the plugin instance. A host that runs the editor in another
// process gives no instance, and the editor then shows no measurements.

#include <array>
#include <atomic>
#include <cstdint>

#include "DistrhoPlugin.hpp"

#include "Parameters.hpp"

namespace bassliner::plugin {

struct MeterData {
    // The step that plays, from 0. -1: the pattern stands.
    std::atomic<int> step{-1};
    // The note that sounds, as a MIDI note number. -1: no note.
    std::atomic<int> note{-1};
    std::atomic<float> tempo{120.0f};
    // The position in the wavetable with the LFOs, from 0 to 1.
    std::atomic<float> tablePosition{0.0f};
    // Where each LFO is in its cycle, from 0 to 1.
    std::array<std::atomic<float>, kLfoCount> lfoPhase{};
};

class BasslinerPluginBase : public DISTRHO_NAMESPACE::Plugin {
public:
    using Plugin::Plugin;
    MeterData meters;
};

// The key of the state that holds the editor size in percent.
inline constexpr const char* kStateUiScale = "ui_scale";
// The key of the state that holds the pattern. See formatPattern() in
// Pattern.hpp.
inline constexpr const char* kStatePattern = "pattern";

} // namespace bassliner::plugin
