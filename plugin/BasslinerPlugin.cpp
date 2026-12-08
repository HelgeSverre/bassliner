#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "DistrhoPlugin.hpp"

#include "BasslinerDSP.hpp"
#include "BasslinerShared.hpp"
#include "Parameters.hpp"
#include "Pattern.hpp"
#include "Presets.hpp"
#include "delay.h"
#include "drive.h"
#include "lfo.h"
#include "wavetable.h"

START_NAMESPACE_DISTRHO

class BasslinerPlugin final : public bassliner::plugin::BasslinerPluginBase {
public:
    BasslinerPlugin()
        : BasslinerPluginBase(
              bassliner::plugin::kParameterCount,
              static_cast<std::uint32_t>(bassliner::plugin::kPrograms.size()),
              2
          ) {
        for (std::uint32_t i = 0; i < bassliner::plugin::kParameterCount; ++i)
            parameters_[i].store(
                bassliner::plugin::kParameterSpecs[i].defaultValue,
                std::memory_order_relaxed
            );
        storePattern(bassliner::plugin::Pattern{});
        dsp_.setSampleRate(getSampleRate());
        dsp_.reset(parameterSnapshot());
    }

protected:
    const char* getLabel() const override { return "bassliner"; }
    const char* getDescription() const override {
        return "A bass synthesizer with a step sequencer, for trance "
               "basslines.";
    }
    const char* getMaker() const override { return "Helge Sverre"; }
    const char* getHomePage() const override { return "https://helgesver.re"; }
    const char* getLicense() const override { return "MIT"; }
    std::uint32_t getVersion() const override { return d_version(0, 1, 0); }

    void initAudioPort(const bool input, const std::uint32_t index,
                       AudioPort& port) override {
        port.groupId = kPortGroupStereo;
        Plugin::initAudioPort(input, index, port);
    }

    void initParameter(const std::uint32_t index,
                       Parameter& parameter) override {
        using namespace bassliner::plugin;
        namespace dsp = bassliner::dsp;
        if (index >= kParameterCount)
            return;

        const ParameterSpec& spec = kParameterSpecs[index];
        parameter.name = spec.name;
        parameter.symbol = spec.symbol;
        parameter.unit = spec.unit;
        parameter.ranges.min = spec.minimum;
        parameter.ranges.max = spec.maximum;
        parameter.ranges.def = spec.defaultValue;
        if (spec.automatable)
            parameter.hints |= kParameterIsAutomatable;
        if (spec.integer)
            parameter.hints |= kParameterIsInteger;
        if (spec.logarithmic)
            parameter.hints |= kParameterIsLogarithmic;

        switch (index) {
        case kParameterSeq:
        case kParameterSeqLatch:
            parameter.hints |= kParameterIsBoolean;
            setEnumeration(parameter, kSwitchNames);
            return;
        case kParameterSeqRate:
            setEnumeration(parameter, names(kSeqRates));
            return;
        case kParameterSeqRestart:
            setEnumeration(parameter, kSeqRestartNames);
            return;
        case kParameterOsc1Wave:
            setEnumeration(parameter, kOsc1WaveNames);
            return;
        case kParameterOsc1Table:
            setEnumeration(parameter, dsp::kTableNames);
            return;
        case kParameterOsc2Wave:
            setEnumeration(parameter, kOsc2WaveNames);
            return;
        case kParameterFilterType:
            setEnumeration(parameter, kFilterTypeNames);
            return;
        case kParameterDriveType:
            setEnumeration(parameter, dsp::kDriveNames);
            return;
        case kParameterDelayTime:
            setEnumeration(parameter, names(dsp::kDelayTimes));
            return;
        case kParameterSubWave:
            setEnumeration(parameter, kSubWaveNames);
            return;
        case kParameterSubOctave:
            setEnumeration(parameter, kSubOctaveNames);
            return;
        case kParameterSubLevel:
        case kParameterPitchEnvAmount:
        case kParameterPitchEnvDecay:
        case kParameterDriveTone:
        case kParameterWidth:
        case kParameterSlideTime:
        case kParameterAccent:
            return;
        default:
            break;
        }
        if (index < kParameterLfo1Shape)
            return;
        switch ((index - kParameterLfo1Shape) % kLfoFieldCount) {
        case kLfoFieldShape:
            setEnumeration(parameter, dsp::kLfoShapeNames);
            break;
        case kLfoFieldRate:
            setEnumeration(parameter, names(dsp::kLfoRates));
            break;
        case kLfoFieldRestart:
            setEnumeration(parameter, dsp::kLfoRestartNames);
            break;
        case kLfoFieldDest1:
        case kLfoFieldDest2:
            setEnumeration(parameter, dsp::kDestinationNames);
            break;
        default:
            break;
        }
    }

    void initProgramName(const std::uint32_t index,
                         String& programName) override {
        if (index < bassliner::plugin::kPrograms.size())
            programName = bassliner::plugin::kPrograms[index].name;
    }

    void loadProgram(const std::uint32_t index) override {
        using namespace bassliner::plugin;
        if (index >= kPrograms.size())
            return;
        for (std::uint32_t i = 0; i < kParameterCount; ++i)
            parameters_[i].store(
                kPrograms[index].values[i],
                std::memory_order_relaxed
            );
        storePattern(kPrograms[index].pattern);
    }

    void initState(const std::uint32_t index, State& state) override {
        if (index == 0) {
            state.key = bassliner::plugin::kStateUiScale;
            state.label = "Editor size";
            state.defaultValue = "100";
        } else if (index == 1) {
            char text[bassliner::plugin::kPatternTextLength + 1]{};
            bassliner::plugin::formatPattern(
                bassliner::plugin::Pattern{},
                text,
                sizeof(text)
            );
            state.key = bassliner::plugin::kStatePattern;
            state.label = "Pattern";
            state.defaultValue = text;
        }
    }

    String getState(const char* const key) const override {
        if (std::strcmp(key, bassliner::plugin::kStateUiScale) == 0)
            return String(uiScale_.load(std::memory_order_relaxed));
        if (std::strcmp(key, bassliner::plugin::kStatePattern) == 0) {
            char text[bassliner::plugin::kPatternTextLength + 1]{};
            bassliner::plugin::formatPattern(loadPattern(), text, sizeof(text));
            return String(text);
        }
        return String();
    }

    void setState(const char* const key, const char* const value) override {
        if (std::strcmp(key, bassliner::plugin::kStateUiScale) == 0) {
            const int scale = std::atoi(value);
            uiScale_.store(
                scale >= 150 ? (scale >= 200 ? 200 : 150) : 100,
                std::memory_order_relaxed
            );
        } else if (std::strcmp(key, bassliner::plugin::kStatePattern) == 0) {
            bassliner::plugin::Pattern pattern;
            if (bassliner::plugin::parsePattern(value, pattern))
                storePattern(pattern);
        }
    }

    float getParameterValue(const std::uint32_t index) const override {
        if (index >= bassliner::plugin::kParameterCount)
            return 0.0f;
        return parameters_[index].load(std::memory_order_relaxed);
    }

    void setParameterValue(const std::uint32_t index,
                           const float value) override {
        if (index >= bassliner::plugin::kParameterCount)
            return;
        parameters_[index].store(
            bassliner::plugin::clampParameter(index, value),
            std::memory_order_relaxed
        );
    }

    void activate() override {
        dsp_.setSampleRate(getSampleRate());
        dsp_.reset(parameterSnapshot());
        previewStarted_ = false;
    }

    void sampleRateChanged(const double sampleRate) override {
        dsp_.setSampleRate(sampleRate);
        dsp_.reset(parameterSnapshot());
        previewStarted_ = false;
    }

    void run(const float**, float** outputs, const std::uint32_t frames,
             const MidiEvent* const midiEvents,
             const std::uint32_t midiEventCount) override {
        if (outputs == nullptr || outputs[0] == nullptr ||
            outputs[1] == nullptr)
            return;

        dsp_.setParameters(parameterSnapshot());
        dsp_.setPattern(loadPattern());
        dsp_.beginBlock(hostTiming());
#ifdef BASSLINER_PREVIEW
        // The preview program has no MIDI input. It holds the key A1, so
        // the pattern plays.
        if (!previewStarted_) {
            previewStarted_ = true;
            dsp_.noteOn(33);
        }
#endif

        std::uint32_t nextEvent = 0;
        for (std::uint32_t i = 0; i < frames; ++i) {
            while (nextEvent < midiEventCount &&
                   midiEvents[nextEvent].frame <= i)
                handleMidi(midiEvents[nextEvent++]);
            const bassliner::plugin::StereoSample output = dsp_.process();
#ifdef BASSLINER_PREVIEW_SILENT
            // The screenshot build must not play.
            (void)output;
            outputs[0][i] = 0.0f;
            outputs[1][i] = 0.0f;
#else
            outputs[0][i] = bassliner::plugin::safeOutputSample(output.left);
            outputs[1][i] = bassliner::plugin::safeOutputSample(output.right);
#endif
        }
        // An event after the last sample of the block.
        while (nextEvent < midiEventCount)
            handleMidi(midiEvents[nextEvent++]);
        publishMeters();
    }

private:
    template <std::size_t Size>
    static void setEnumeration(Parameter& parameter,
                               const std::array<const char*, Size>& names) {
        parameter.enumValues.count = static_cast<std::uint8_t>(Size);
        parameter.enumValues.restrictedMode = true;
        parameter.enumValues.values = new ParameterEnumerationValue[Size];
        for (std::size_t index = 0; index < Size; ++index) {
            parameter.enumValues.values[index].value =
                parameter.ranges.min + static_cast<float>(index);
            parameter.enumValues.values[index].label = names[index];
        }
    }

    // The names of a list whose entries have a `name`.
    template <typename Entry, std::size_t Size>
    static std::array<const char*, Size> names(
        const std::array<Entry, Size>& entries) {
        std::array<const char*, Size> result{};
        for (std::size_t i = 0; i < Size; ++i)
            result[i] = entries[i].name;
        return result;
    }

    void handleMidi(const MidiEvent& event) noexcept {
        if (event.size < 2 || event.size > MidiEvent::kDataSize)
            return;
        const std::uint8_t status = event.data[0] & 0xf0;
        const std::uint8_t first = event.data[1] & 0x7f;
        const std::uint8_t second = event.size > 2 ? event.data[2] & 0x7f : 0;
        if (status == 0x90 && second > 0) {
            dsp_.noteOn(first);
        } else if (status == 0x80 || status == 0x90) {
            dsp_.noteOff(first);
        } else if (status == 0xe0 && event.size > 2) {
            dsp_.setPitchBend(((second << 7 | first) - 8192) / 8192.0);
        } else if (status == 0xb0 && (first == 120 || first == 123)) {
            // All sound off, all notes off.
            dsp_.allNotesOff();
        }
    }

    // The tempo and the position of the host, in quarter notes.
    bassliner::plugin::Transport hostTiming() const {
        bassliner::plugin::Transport timing;
        const TimePosition& time = getTimePosition();
        timing.playing = time.playing;
#ifdef BASSLINER_PREVIEW
        timing.tempo = 140.0;
#endif
        if (!time.bbt.valid)
            return timing;
        timing.tempo = time.bbt.beatsPerMinute;
        const double beatType =
            time.bbt.beatType > 0.0f ? time.bbt.beatType : 4.0;
        const double beatsPerBar =
            time.bbt.beatsPerBar > 0.0f ? time.bbt.beatsPerBar : 4.0;
        const double ticksPerBeat =
            time.bbt.ticksPerBeat > 0.0 ? time.bbt.ticksPerBeat : 1920.0;
        const double beats =
            static_cast<double>(time.bbt.bar > 0 ? time.bbt.bar - 1 : 0) *
                beatsPerBar +
            static_cast<double>(time.bbt.beat > 0 ? time.bbt.beat - 1 : 0) +
            time.bbt.tick / ticksPerBeat;
        timing.quarters = beats * 4.0 / beatType;
        return timing;
    }

    void publishMeters() noexcept {
        meters.step.store(dsp_.step(), std::memory_order_relaxed);
        meters.note.store(dsp_.note(), std::memory_order_relaxed);
        meters.tempo.store(
            static_cast<float>(dsp_.tempo()),
            std::memory_order_relaxed
        );
        meters.tablePosition.store(
            static_cast<float>(dsp_.tablePosition()),
            std::memory_order_relaxed
        );
        for (int lfo = 0; lfo < bassliner::plugin::kLfoCount; ++lfo)
            meters.lfoPhase[static_cast<std::size_t>(lfo)].store(
                static_cast<float>(dsp_.lfoPhase(lfo)),
                std::memory_order_relaxed
            );
    }

    bassliner::plugin::ParameterValues parameterSnapshot() const noexcept {
        bassliner::plugin::ParameterValues result{};
        for (std::uint32_t i = 0; i < bassliner::plugin::kParameterCount; ++i)
            result[i] = parameters_[i].load(std::memory_order_relaxed);
        return result;
    }

    // The pattern is one number for each step, so the audio thread reads
    // it without a lock.
    bassliner::plugin::Pattern loadPattern() const noexcept {
        bassliner::plugin::Pattern pattern;
        for (std::size_t i = 0; i < pattern.steps.size(); ++i)
            pattern.steps[i] = bassliner::plugin::unpackStep(
                pattern_[i].load(std::memory_order_relaxed));
        return pattern;
    }

    void storePattern(const bassliner::plugin::Pattern& pattern) noexcept {
        for (std::size_t i = 0; i < pattern.steps.size(); ++i)
            pattern_[i].store(
                bassliner::plugin::packStep(pattern.steps[i]),
                std::memory_order_relaxed
            );
    }

    std::array<std::atomic<float>, bassliner::plugin::kParameterCount>
        parameters_;
    std::array<std::atomic<std::uint32_t>, bassliner::plugin::kStepCount>
        pattern_;
    bassliner::plugin::BasslinerDSP dsp_;
    std::atomic<int> uiScale_{100};
    bool previewStarted_ = false;

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BasslinerPlugin)
};

Plugin* createPlugin() { return new BasslinerPlugin(); }

END_NAMESPACE_DISTRHO
