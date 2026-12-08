#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "BasslinerShared.hpp"
#include "BasslinerUIModel.hpp"
#include "Parameters.hpp"
#include "Pattern.hpp"
#include "Presets.hpp"
#include "lfo.h"
#include "ui/UIComponents.hpp"
#include "wavetable.h"

START_NAMESPACE_DISTRHO

namespace {

namespace model = bassliner::ui;
namespace dsp = bassliner::dsp;
using namespace bassliner::plugin;
using namespace bassliner::ui::shared;
using Rect = bassliner::ui::shared::Rect;

// A plot or a cell inside a dark panel.
const Color kInset(25, 25, 28);
// The row of offset 0 in a pitch cell.
const Color kZeroRow(38, 38, 42);

// The measurements that the editor draws. `live` is false when the host
// gives no access to the plugin instance.
struct Meters {
    int step = -1;
    int note = -1;
    float tempo = 0.0f;
    float tablePosition = 0.0f;
    std::array<float, kLfoCount> lfoPhase{};
    bool live = false;

    bool operator==(const Meters& other) const noexcept {
        return step == other.step && note == other.note &&
               std::abs(tempo - other.tempo) < 0.05f &&
               tablePosition == other.tablePosition &&
               lfoPhase == other.lfoPhase && live == other.live;
    }
};

// A typed value. It belongs to one knob, or to none.
struct Entry {
    int knob = -1;
    char text[16]{};
    std::size_t length = 0;

    bool active() const noexcept { return knob >= 0; }
    void begin(const int slot) noexcept {
        knob = slot;
        length = 0;
        text[0] = 0;
    }
    void end() noexcept { knob = -1; }
    void add(const char character) noexcept {
        if (length + 1 < sizeof(text)) {
            text[length++] = character;
            text[length] = 0;
        }
    }
    void erase() noexcept {
        if (length > 0)
            text[--length] = 0;
    }
};

// What the pointer drags in the steps.
struct StepDrag {
    enum class Kind { None, Paint, Offset, Octave, Gate };
    Kind kind = Kind::None;
    int step = 0;
    double startY = 0.0;
    int startValue = 0;

    bool active() const noexcept { return kind != Kind::None; }
};

// An LFO tab that the pointer holds. It is a click until the pointer moves
// 4 units; then it is a drag to a knob.
struct LfoDrag {
    int lfo = -1;
    bool moving = false;
    double startX = 0.0;
    double startY = 0.0;
    double x = 0.0;
    double y = 0.0;

    bool active() const noexcept { return lfo >= 0; }
};

// The ids that the scroll counter uses for the cells of a step.
constexpr int kScrollStep = 1000;

} // namespace

class BasslinerUI final : public bassliner::ui::shared::Canvas {
public:
    BasslinerUI()
        : Canvas(
              DISTRHO_UI_DEFAULT_WIDTH,
              DISTRHO_UI_DEFAULT_HEIGHT,
              model::kWidth,
              model::kHeight
          ),
          tables_(&dsp::Wavetables::shared()) {
        parameters_ = defaultValues();

        // The plugin instance, when the host runs the editor in the process
        // of the plugin.
        if (void* const instance = getPluginInstancePointer())
            source_ = &static_cast<BasslinerPluginBase*>(
                           static_cast<Plugin*>(instance))
                           ->meters;
    }

protected:
    void parameterChanged(const std::uint32_t index,
                          const float value) override {
        if (index >= kParameterCount)
            return;
        const float clamped = clampParameter(index, value);
        if (parameters_[index] == clamped)
            return;
        parameters_[index] = clamped;
        repaint();
    }

    void programLoaded(const std::uint32_t index) override {
        if (index >= kPrograms.size())
            return;
        parameters_ = kPrograms[index].values;
        pattern_ = kPrograms[index].pattern;
        repaint();
    }

    void stateChanged(const char* const key, const char* const value) override {
        if (std::strcmp(key, kStateUiScale) == 0) {
            applyScale(model::validScale(std::atoi(value)));
        } else if (std::strcmp(key, kStatePattern) == 0) {
            // A drag owns the pattern until it ends.
            if (!stepDrag_.active() && parsePattern(value, pattern_))
                repaint();
        }
    }

    void sampleRateChanged(double) override {}

    // The editor draws again only when the picture changes.
    void onIdle() override {
        if (capturing())
            return;
        const Meters next = readMeters();
        if (next == meters_)
            return;
        meters_ = next;
        repaint();
    }

    void onNanoDisplay() override {
        beginLogicalFrame();
        drawSurface();
        drawHeader();
        drawSequencer();
        drawLfoPanel();
        drawGroups();
        drawSelectors();
        drawOscPlot();
        drawEnvelopePlot(false);
        drawEnvelopePlot(true);
        for (int slot = 0; slot < model::kKnobCount; ++slot)
            drawKnobControl(slot);
        drawConnections();
        drawStatusLine();
        drawLfoDrag();
        drawMenu();
        endLogicalFrame();
    }

    bool onMouse(const MouseEvent& event) override {
        const double x = logicalX(event.pos.getX());
        const double y = logicalY(event.pos.getY());
        // The right button makes a step a rest.
        if (event.button == 3 && event.press && menu_ == model::kMenuNone) {
            const model::Hit hit = model::hitTest(x, y, parameters_, lfoTab_);
            if (hit.target != model::Target::StepPitch &&
                hit.target != model::Target::StepNumber)
                return false;
            Step step = stepAt(hit.index);
            step.on = false;
            setStep(hit.index, step);
            return true;
        }
        if (event.button != 1)
            return false;
        if (!event.press)
            return endDrags(x, y);

        // A click with a list open selects an entry or closes the list.
        if (menu_ != model::kMenuNone) {
            const int menu = menu_;
            const int item = model::menuItemAt(menu, x, y);
            closeMenu();
            if (item >= 0)
                selectMenuItem(menu, item);
            return true;
        }

        const model::Hit hit = model::hitTest(x, y, parameters_, lfoTab_);
        // A click outside the value field takes the typed value.
        if (entry_.active() &&
            !(hit.target == model::Target::Value && hit.index == entry_.knob))
            commitEntry();

        const bool doubleClick =
            hit.target == lastClick_.target && hit.index == lastClick_.index &&
            event.time != 0 && lastClickTime_ != 0 &&
            event.time - lastClickTime_ <= 350;
        lastClick_ = hit;
        lastClickTime_ = doubleClick ? 0 : event.time;

        switch (hit.target) {
        case model::Target::None:
            return false;
        case model::Target::Program:
            openMenu(model::kMenuProgram);
            return true;
        case model::Target::ProgramPrevious:
            loadProgramStep(-1);
            return true;
        case model::Target::ProgramNext:
            loadProgramStep(1);
            return true;
        case model::Target::Menu:
            openMenu(hit.index);
            return true;
        case model::Target::Toggle: {
            const auto index = static_cast<std::uint32_t>(hit.index);
            setParameter(index, model::nextChoice(index, parameters_[index]));
            return true;
        }
        case model::Target::Choice:
            setParameter(
                static_cast<std::uint32_t>(hit.index),
                static_cast<float>(hit.value)
            );
            return true;
        case model::Target::DragField:
            pressParameter(hit.index, x, y, doubleClick);
            return true;
        case model::Target::Ring: {
            const model::Connection c = model::connection(hit.index, parameters_);
            lfoTab_ = c.lfo;
            pressParameter(
                static_cast<int>(lfoAmount(c.lfo, c.slot)),
                x,
                y,
                false
            );
            return true;
        }
        case model::Target::Badge: {
            const model::Connection c = model::connection(hit.index, parameters_);
            lfoTab_ = c.lfo;
            // A double click removes the connection.
            if (doubleClick) {
                setParameter(lfoDestination(c.lfo, c.slot), dsp::kDestinationNone);
                setParameter(lfoAmount(c.lfo, c.slot), 0.0f);
            }
            repaint();
            return true;
        }
        case model::Target::Knob:
        case model::Target::Value: {
            const std::uint32_t index =
                model::knobParameter(hit.index, parameters_, lfoTab_);
            focused_ = static_cast<int>(index);
            if (doubleClick && hit.target == model::Target::Value) {
                entry_.begin(hit.index);
                repaint();
                return true;
            }
            if (entry_.active())
                return true;
            pressParameter(static_cast<int>(index), x, y, doubleClick);
            return true;
        }
        case model::Target::StepNumber: {
            Step step = stepAt(hit.index);
            step.on = !step.on;
            setStep(hit.index, step);
            return true;
        }
        case model::Target::StepSlide:
        case model::Target::StepAccent: {
            Step step = stepAt(hit.index);
            if (hit.target == model::Target::StepSlide)
                step.slide = !step.slide;
            else
                step.accent = !step.accent;
            setStep(hit.index, step);
            return true;
        }
        case model::Target::StepPitch: {
            Step step = stepAt(hit.index);
            // A click on the note removes it. A click on another row puts
            // the note there, and a drag then moves the notes.
            if (step.on && step.offset == hit.value) {
                step.on = false;
            } else {
                step.on = true;
                step.offset = hit.value;
                stepDrag_ = {StepDrag::Kind::Paint, hit.index, y, 0};
            }
            setStep(hit.index, step);
            return true;
        }
        case model::Target::StepOffset:
        case model::Target::StepOctave:
        case model::Target::StepGate: {
            Step step = stepAt(hit.index);
            const StepDrag::Kind kind =
                hit.target == model::Target::StepOffset   ? StepDrag::Kind::Offset
                : hit.target == model::Target::StepOctave ? StepDrag::Kind::Octave
                                                          : StepDrag::Kind::Gate;
            if (doubleClick) {
                // A double click gives the default value.
                if (kind == StepDrag::Kind::Offset)
                    step.offset = 0;
                else if (kind == StepDrag::Kind::Octave)
                    step.octave = 0;
                else
                    step.gate = kGateDefault;
                setStep(hit.index, step);
                return true;
            }
            const int start = kind == StepDrag::Kind::Offset   ? step.offset
                              : kind == StepDrag::Kind::Octave ? step.octave
                                                               : step.gate;
            stepDrag_ = {kind, hit.index, y, start};
            repaint();
            return true;
        }
        case model::Target::ShiftLeft:
        case model::Target::ShiftRight:
            rotatePattern(
                pattern_,
                static_cast<int>(parameters_[kParameterSeqSteps]),
                hit.target == model::Target::ShiftRight
            );
            storePattern();
            return true;
        case model::Target::Clear:
            pattern_ = emptyPattern();
            storePattern();
            return true;
        case model::Target::LfoTab:
            lfoTab_ = hit.index;
            lfoDrag_ = {hit.index, false, x, y, x, y};
            repaint();
            return true;
        }
        return false;
    }

    bool onMotion(const MotionEvent& event) override {
        if (capturing())
            return false;
        const double x = logicalX(event.pos.getX());
        const double y = logicalY(event.pos.getY());
        const bool fine = (event.mod & DGL_NAMESPACE::kModifierShift) != 0;
        if (menu_ != model::kMenuNone) {
            const int item = model::menuItemAt(menu_, x, y);
            if (item != hoveredItem_) {
                hoveredItem_ = item;
                repaint();
            }
            return true;
        }
        if (lfoDrag_.active()) {
            const double dx = x - lfoDrag_.startX;
            const double dy = y - lfoDrag_.startY;
            if (!lfoDrag_.moving && dx * dx + dy * dy > 16.0)
                lfoDrag_.moving = true;
            if (lfoDrag_.moving) {
                lfoDrag_.x = x;
                lfoDrag_.y = y;
                // The pointer shows whether the knob takes the LFO.
                const int knob = model::knobAt(x, y);
                const bool possible =
                    model::dropOnKnob(lfoDrag_.lfo, knob, parameters_).possible;
                setCursor(
                    possible     ? DGL_NAMESPACE::kMouseCursorHand
                    : knob >= 0  ? DGL_NAMESPACE::kMouseCursorNotAllowed
                                 : DGL_NAMESPACE::kMouseCursorArrow
                );
                repaint();
            }
            return true;
        }
        if (drag_.active()) {
            const auto index = static_cast<std::uint32_t>(drag_.parameter());
            setParameter(
                index,
                denormaliseParameter(
                    index,
                    drag_.valueAt(x, y, 0.0f, 1.0f, fine ? 800.0 : 200.0)
                ),
                false
            );
            return true;
        }
        if (stepDrag_.active()) {
            dragStep(x, y, fine);
            return true;
        }
        const model::Hit next = model::hitTest(x, y, parameters_, lfoTab_);
        if (next != hovered_) {
            hovered_ = next;
            repaint();
        }
        return next.target != model::Target::None;
    }

    bool onScroll(const ScrollEvent& event) override {
        // A scroll does not reach the controls under an open list.
        if (menu_ != model::kMenuNone)
            return true;
        const model::Hit hit = model::hitTest(
            logicalX(event.pos.getX()),
            logicalY(event.pos.getY()),
            parameters_,
            lfoTab_
        );
        const bool fine = (event.mod & DGL_NAMESPACE::kModifierShift) != 0;
        const double wheel = event.delta.getY();

        // The cells of a step change in whole numbers.
        if (hit.target == model::Target::StepPitch ||
            hit.target == model::Target::StepOffset ||
            hit.target == model::Target::StepOctave ||
            hit.target == model::Target::StepGate) {
            const int id = kScrollStep + hit.index * 4 +
                           (hit.target == model::Target::StepOctave ? 1
                            : hit.target == model::Target::StepGate ? 2
                                                                    : 0);
            const int steps = static_cast<int>(scroll_.steps(id, wheel * 0.5, true));
            if (steps == 0)
                return true;
            Step step = stepAt(hit.index);
            if (hit.target == model::Target::StepOctave)
                step.octave += steps;
            else if (hit.target == model::Target::StepGate)
                step.gate += steps * 5;
            else
                step.offset += steps;
            setStep(hit.index, step);
            return true;
        }

        int parameter = -1;
        switch (hit.target) {
        case model::Target::Knob:
        case model::Target::Value:
            parameter = static_cast<int>(
                model::knobParameter(hit.index, parameters_, lfoTab_));
            break;
        case model::Target::DragField:
            parameter = hit.index;
            break;
        case model::Target::Ring: {
            const model::Connection c = model::connection(hit.index, parameters_);
            parameter = static_cast<int>(lfoAmount(c.lfo, c.slot));
            break;
        }
        case model::Target::Menu:
            parameter = model::menuParameter(hit.index, lfoTab_);
            // A scroll over a destination must not change a connection.
            if (hit.index == model::kMenuDestination1 ||
                hit.index == model::kMenuDestination2)
                parameter = -1;
            break;
        default:
            break;
        }
        if (parameter < 0)
            return false;
        const auto index = static_cast<std::uint32_t>(parameter);
        const bool integer = kParameterSpecs[index].integer;
        // A list steps once for a full notch of the wheel.
        const double delta = wheel * (integer ? 0.5 : 1.0) * (fine ? 0.25 : 1.0);
        const float steps = scroll_.steps(parameter, delta, integer);
        if (hit.target == model::Target::Knob ||
            hit.target == model::Target::Value) {
            if (focused_ != parameter) {
                focused_ = parameter;
                repaint();
            }
        }
        if (steps != 0.0f)
            nudge(index, steps);
        return true;
    }

    bool onKeyboard(const KeyboardEvent& event) override {
        if (entry_.active()) {
            // The value field takes every key, so a host shortcut does not
            // run while the user types.
            if (!event.press)
                return true;
            if (event.key == DGL_NAMESPACE::kKeyEnter) {
                commitEntry();
            } else if (event.key == DGL_NAMESPACE::kKeyEscape) {
                entry_.end();
            } else if (event.key == DGL_NAMESPACE::kKeyBackspace ||
                       event.key == DGL_NAMESPACE::kKeyDelete) {
                entry_.erase();
            }
            repaint();
            return true;
        }
        if (lfoDrag_.active()) {
            // Escape ends the drag and changes nothing.
            if (event.press && event.key == DGL_NAMESPACE::kKeyEscape)
                cancelLfoDrag();
            return true;
        }
        if (menu_ != model::kMenuNone) {
            if (event.press && event.key == DGL_NAMESPACE::kKeyEscape)
                closeMenu();
            return true;
        }
        if (!event.press || focused_ < 0)
            return false;
        float steps = 0.0f;
        switch (event.key) {
        case DGL_NAMESPACE::kKeyUp:
        case DGL_NAMESPACE::kKeyRight:
            steps = 1.0f;
            break;
        case DGL_NAMESPACE::kKeyDown:
        case DGL_NAMESPACE::kKeyLeft:
            steps = -1.0f;
            break;
        default:
            return false;
        }
        const auto index = static_cast<std::uint32_t>(focused_);
        if ((event.mod & DGL_NAMESPACE::kModifierShift) != 0 &&
            !kParameterSpecs[index].integer)
            steps *= 10.0f;
        nudge(index, steps);
        return true;
    }

    bool onCharacterInput(const CharacterInputEvent& event) override {
        if (!entry_.active())
            return false;
        if (model::entryCharacter(event.character)) {
            entry_.add(static_cast<char>(event.character));
            repaint();
        }
        return true;
    }

#ifdef BASSLINER_UI_CAPTURE
    std::size_t captureStateCount() const override { return 5; }
    const char* captureStateName(const std::size_t state) const override {
        switch (state) {
        case 0:
            return "bassliner";
        case 1:
            return "bassliner-growl";
        case 2:
            return "bassliner-drag";
        case 3:
            return "bassliner-list";
        default:
            return "bassliner-presets";
        }
    }
    void applyCaptureState(const std::size_t state) override {
        const std::size_t program = state == 1 || state == 2 ? 6 : state == 3 ? 5 : 2;
        parameters_ = kPrograms[program].values;
        pattern_ = kPrograms[program].pattern;
        hovered_ = {};
        focused_ = -1;
        entry_.end();
        menu_ = model::kMenuNone;
        hoveredItem_ = -1;
        lfoDrag_ = {};
        lfoTab_ = 0;
        meters_ = {};
        meters_.live = true;
        meters_.tempo = 138.0f;
        meters_.step = 6;
        meters_.note = 33;
        meters_.lfoPhase = {0.62f, 0.3f, 0.0f};
        meters_.tablePosition = parameters_[kParameterOsc1Position] / 100.0f;
        if (state == 1) {
            // The wavetable with two LFOs, and a typed value.
            meters_.tablePosition = 0.55f;
            meters_.step = 9;
            hovered_ = {model::Target::Knob, model::kKnobCutoff, 0};
        } else if (state == 2) {
            // LFO 3 on its way to the Reso knob.
            lfoTab_ = 2;
            parameters_[lfoParameter(2, kLfoFieldShape)] = dsp::kLfoTriangle;
            parameters_[lfoParameter(2, kLfoFieldRate)] = 2.0f;
            const model::Knob& knob = model::kKnobs[model::kKnobResonance];
            lfoDrag_ = {2, true, 0.0, 0.0, knob.cx + 6.0, knob.cy + 4.0};
            meters_.step = 3;
        } else if (state == 3) {
            // The list of delay presets is open.
            menu_ = model::kMenuDelay;
            hoveredItem_ = 3;
            meters_.step = 13;
            meters_.note = 45;
        } else if (state == 4) {
            // The list of presets is open.
            menu_ = model::kMenuProgram;
            hoveredItem_ = 4;
        }
    }
#endif

private:
    bool enabled(const std::uint32_t index) const noexcept {
        return model::isParameterEnabled(index, parameters_);
    }

    void setCursor(const DGL_NAMESPACE::MouseCursor cursor) {
        if (cursor == cursor_)
            return;
        cursor_ = cursor;
        getWindow().setCursor(cursor);
    }

    void setParameter(const std::uint32_t index, const float value,
                      const bool bracketEdit = true) {
        const float clamped = clampParameter(index, value);
        if (clamped == parameters_[index])
            return;
        if (bracketEdit)
            editParameter(index, true);
        parameters_[index] = clamped;
        setParameterValue(index, clamped);
        if (bracketEdit)
            editParameter(index, false);
        repaint();
    }

    // One step is 1 % of the travel of a control.
    void nudge(const std::uint32_t index, const float steps) {
        if (kParameterSpecs[index].integer) {
            setParameter(index, parameters_[index] + steps);
            return;
        }
        setParameter(
            index,
            denormaliseParameter(
                index,
                normaliseParameter(index, parameters_[index]) + steps / 100.0f
            )
        );
    }

    // A press on a control that a drag changes. A double click gives the
    // default value.
    void pressParameter(const int parameter, const double x, const double y,
                        const bool doubleClick) {
        const auto index = static_cast<std::uint32_t>(parameter);
        if (doubleClick) {
            setParameter(index, kParameterSpecs[index].defaultValue);
            return;
        }
        // A drag moves the position of the control, so a frequency changes
        // in equal steps of pitch.
        drag_.begin(parameter, x, y, normaliseParameter(index, parameters_[index]));
        editParameter(index, true);
        repaint();
    }

    const Step& stepAt(const int step) const noexcept {
        return pattern_.steps[static_cast<std::size_t>(step)];
    }

    void setStep(const int index, const Step& step) {
        const Step limited = limitStep(step);
        if (limited == stepAt(index))
            return;
        pattern_.steps[static_cast<std::size_t>(index)] = limited;
        storePattern();
    }

    // Send the pattern to the plugin.
    void storePattern() {
        char text[kPatternTextLength + 1]{};
        formatPattern(pattern_, text, sizeof(text));
        setState(kStatePattern, text);
        repaint();
    }

    void dragStep(const double x, const double y, const bool fine) {
        if (stepDrag_.kind == StepDrag::Kind::Paint) {
            // The note of the step under the pointer goes to the row under
            // the pointer.
            const int index = model::stepAt(x);
            if (index < 0)
                return;
            Step step = stepAt(index);
            step.on = true;
            step.offset = model::pitchOffsetAt(y);
            setStep(index, step);
            return;
        }
        Step step = stepAt(stepDrag_.step);
        const double travel = (stepDrag_.startY - y) * (fine ? 0.25 : 1.0);
        switch (stepDrag_.kind) {
        case StepDrag::Kind::Offset:
            step.offset =
                stepDrag_.startValue + static_cast<int>(std::lround(travel / 6.0));
            break;
        case StepDrag::Kind::Octave:
            step.octave =
                stepDrag_.startValue + static_cast<int>(std::lround(travel / 16.0));
            break;
        default:
            step.gate =
                stepDrag_.startValue + static_cast<int>(std::lround(travel / 1.2));
            break;
        }
        setStep(stepDrag_.step, step);
    }

    void cancelLfoDrag() {
        lfoDrag_ = {};
        setCursor(DGL_NAMESPACE::kMouseCursorArrow);
        repaint();
    }

    bool endDrags(const double x, const double y) {
        if (lfoDrag_.active()) {
            // A release over a knob connects the LFO to it.
            if (lfoDrag_.moving) {
                const int lfo = lfoDrag_.lfo;
                const model::Drop drop =
                    model::dropOnKnob(lfo, model::knobAt(x, y), parameters_);
                if (drop.possible) {
                    setParameter(
                        lfoDestination(lfo, drop.slot),
                        static_cast<float>(drop.destination)
                    );
                    setParameter(lfoAmount(lfo, drop.slot), model::kDropAmount);
                }
            }
            cancelLfoDrag();
            return true;
        }
        if (drag_.active()) {
            editParameter(static_cast<std::uint32_t>(drag_.parameter()), false);
            drag_.end();
            repaint();
            return true;
        }
        if (stepDrag_.active()) {
            stepDrag_.kind = StepDrag::Kind::None;
            repaint();
            return true;
        }
        return false;
    }

    void commitEntry() {
        if (!entry_.active())
            return;
        const std::uint32_t index =
            model::knobParameter(entry_.knob, parameters_, lfoTab_);
        float value = 0.0f;
        if (model::parseValue(index, entry_.text, value))
            setParameter(index, value);
        entry_.end();
        repaint();
    }

    // Set every parameter and the pattern of a factory preset.
    void applyProgram(const std::size_t index) {
        const Program& program = kPrograms[index];
        for (std::uint32_t i = 0; i < kParameterCount; ++i)
            setParameter(i, program.values[i]);
        pattern_ = program.pattern;
        storePattern();
    }

    void loadProgramStep(const int step) {
        const int count = static_cast<int>(kPrograms.size());
        const int current = programIndex(parameters_, pattern_);
        const int next = current < 0 ? (step > 0 ? 0 : count - 1)
                                     : (current + step + count) % count;
        applyProgram(static_cast<std::size_t>(next));
    }

    void openMenu(const int menu) {
        menu_ = menu;
        hoveredItem_ = -1;
        hovered_ = {};
        repaint();
    }

    void closeMenu() {
        menu_ = model::kMenuNone;
        hoveredItem_ = -1;
        repaint();
    }

    void selectMenuItem(const int menu, const int item) {
        if (menu == model::kMenuProgram) {
            applyProgram(static_cast<std::size_t>(item));
            return;
        }
        if (menu == model::kMenuScale) {
            setScale(model::kScaleSteps[static_cast<std::size_t>(item)]);
            return;
        }
        if (menu == model::kMenuDelay) {
            const DelayPreset& preset =
                kDelayPresets[static_cast<std::size_t>(item)];
            setParameter(kParameterDelayTime, preset.time);
            setParameter(kParameterDelayFeedback, preset.feedback);
            setParameter(kParameterDelayLowCut, preset.lowCut);
            setParameter(kParameterDelayMix, preset.mix);
            return;
        }
        const int parameter = model::menuParameter(menu, lfoTab_);
        if (parameter < 0)
            return;
        setParameter(
            static_cast<std::uint32_t>(parameter),
            static_cast<float>(item)
        );
        if (menu == model::kMenuDestination1 || menu == model::kMenuDestination2) {
            // A new connection gets an Amount. No connection has none.
            const std::uint32_t amount =
                lfoAmount(lfoTab_, menu == model::kMenuDestination1 ? 0 : 1);
            if (item == dsp::kDestinationNone)
                setParameter(amount, 0.0f);
            else if (parameters_[amount] == 0.0f)
                setParameter(amount, model::kDropAmount);
        }
    }

    // The entry of a list that is in use now.
    int menuSelection(const int menu) const noexcept {
        if (menu == model::kMenuProgram)
            return programIndex(parameters_, pattern_);
        if (menu == model::kMenuDelay)
            return delayPresetIndex(parameters_);
        if (menu == model::kMenuScale) {
            for (std::size_t i = 0; i < model::kScaleSteps.size(); ++i) {
                if (model::kScaleSteps[i] == scale_)
                    return static_cast<int>(i);
            }
            return -1;
        }
        const int parameter = model::menuParameter(menu, lfoTab_);
        return parameter < 0
                   ? -1
                   : static_cast<int>(
                         parameters_[static_cast<std::size_t>(parameter)]);
    }

    void menuItemText(const int menu, const int item, char* const text,
                      const std::size_t size) const {
        if (menu == model::kMenuProgram) {
            std::snprintf(text, size, "%s",
                          kPrograms[static_cast<std::size_t>(item)].name);
        } else if (menu == model::kMenuDelay) {
            std::snprintf(text, size, "%s",
                          kDelayPresets[static_cast<std::size_t>(item)].name);
        } else if (menu == model::kMenuScale) {
            std::snprintf(text, size, "%d%%",
                          model::kScaleSteps[static_cast<std::size_t>(item)]);
        } else {
            model::formatValue(
                static_cast<std::uint32_t>(model::menuParameter(menu, lfoTab_)),
                static_cast<float>(item),
                text,
                size
            );
        }
    }

    // The user selected a size: keep it in the plugin state and apply it.
    void setScale(const int percent) {
        char text[8]{};
        std::snprintf(text, sizeof(text), "%d", percent);
        setState(kStateUiScale, text);
        applyScale(percent);
    }

    void applyScale(const int percent) {
        if (percent == scale_ || capturing())
            return;
        // The window size is in pixels. The number of pixels for one unit
        // comes from the current size, because the window can be on a
        // display with another scale than the one it opened on.
        const double pixels =
            static_cast<double>(getWidth()) / (model::kWidth * scale_ / 100.0);
        scale_ = percent;
        const double factor = pixels * percent / 100.0;
        setSize(
            static_cast<uint>(model::kWidth * factor + 0.5),
            static_cast<uint>(model::kHeight * factor + 0.5)
        );
        repaint();
    }

    Meters readMeters() const {
        Meters result;
        if (source_ == nullptr)
            return result;
        result.live = true;
        result.step = source_->step.load(std::memory_order_relaxed);
        result.note = source_->note.load(std::memory_order_relaxed);
        result.tempo = source_->tempo.load(std::memory_order_relaxed);
        result.tablePosition =
            source_->tablePosition.load(std::memory_order_relaxed);
        for (std::size_t lfo = 0; lfo < result.lfoPhase.size(); ++lfo)
            result.lfoPhase[lfo] =
                source_->lfoPhase[lfo].load(std::memory_order_relaxed);
        return result;
    }

    bool hover(const model::Target target, const int index = -1) const {
        return hovered_.target == target &&
               (index < 0 || hovered_.index == index);
    }

    // The mark of a selector with a list: a small arrow head that points
    // down.
    void drawListArrow(const float cx, const float cy, const Color& color) {
        beginPath();
        moveTo(cx - 4.0f, cy - 2.0f);
        lineTo(cx, cy + 2.0f);
        lineTo(cx + 4.0f, cy - 2.0f);
        strokeWidth(1.5f);
        lineCap(ROUND);
        lineJoin(ROUND);
        strokeColor(color);
        stroke();
        lineCap(BUTT);
        lineJoin(MITER);
    }

    // A selector with a list: a field with a text and an arrow head.
    void drawSelector(const int menu, const char* const text, const bool on,
                      const bool mono = false) {
        const Rect r = model::menuAnchor(menu);
        const bool open = menu_ == menu;
        drawField(r, on && (hover(model::Target::Menu, menu) || open));
        const Color& colour = on ? kInk : kMuted;
        if (mono)
            value(r.x + 10.0f, r.centreY() + 0.5f, text, 13.0f, colour,
                  ALIGN_LEFT | ALIGN_MIDDLE);
        else
            label(r.x + 10.0f, r.centreY() + 0.5f, text, 13.0f, colour,
                  ALIGN_LEFT | ALIGN_MIDDLE);
        drawListArrow(r.right() - 13.0f, r.centreY(), open ? kInk : kMuted);
    }

    // The open list: one row for each entry. The entry in use has the
    // accent.
    void drawMenu() {
        if (menu_ == model::kMenuNone)
            return;
        const Rect r = model::menuRect(menu_);
        fillRect(r, kWell, 2.0f);
        outline(r, kBorderHover);
        const int selected = menuSelection(menu_);
        const bool mono =
            menu_ == model::kMenuScale || menu_ == model::kMenuSeqRate;
        for (int item = 0; item < model::menuCount(menu_); ++item) {
            const Rect row = model::menuItemRect(menu_, item);
            const bool on = item == selected;
            if (item == hoveredItem_)
                fillRect(row, kDisc, 2.0f);
            char text[40]{};
            menuItemText(menu_, item, text, sizeof(text));
            const Color& colour = on ? kAccent : kInk;
            if (mono)
                value(row.x + 8.0f, row.centreY() + 0.5f, text, 13.0f, colour,
                      ALIGN_LEFT | ALIGN_MIDDLE);
            else
                label(row.x + 8.0f, row.centreY() + 0.5f, text, 13.0f, colour,
                      ALIGN_LEFT | ALIGN_MIDDLE);
            if (on && row.width > 100.0f)
                fillRect(
                    {row.right() - 14.0f, row.centreY() - 3.0f, 6.0f, 6.0f},
                    kAccent
                );
        }
    }

    // A square button with an outline and an arrow head.
    void drawStepButton(const Rect& r, const bool right,
                        const bool highlighted) {
        outline(r, highlighted ? kBorderHover : kBorder);
        drawChevron(r.centreX(), r.centreY(), right, highlighted ? kInk : kMuted);
    }

    void drawHeader() {
        boldLabel(model::kPadding, model::kHeaderY + 17.0f, "Bassliner", 27.0f,
                  kInk, ALIGN_LEFT | ALIGN_MIDDLE);

        drawStepButton(model::programPreviousRect(), false,
                       hover(model::Target::ProgramPrevious));
        drawStepButton(model::programNextRect(), true,
                       hover(model::Target::ProgramNext));
        const Rect program = model::programRect();
        const bool programOpen = menu_ == model::kMenuProgram;
        drawField(program, hover(model::Target::Program) || programOpen);
        const int index = programIndex(parameters_, pattern_);
        label(program.centreX(), program.centreY() + 0.5f,
              index < 0 ? "Custom" : kPrograms[static_cast<std::size_t>(index)].name,
              14.0f, kInk);
        drawListArrow(program.right() - 16.0f, program.centreY(),
                      programOpen ? kInk : kMuted);

        char size[8]{};
        std::snprintf(size, sizeof(size), "%d%%", scale_);
        drawSelector(model::kMenuScale, size, true, true);
    }

    // A small field with a value that a drag changes. `position` from 0 to
    // 1 is shown as a bar at the bottom. `centre`: the bar starts in the
    // middle.
    void drawDragField(const Rect& r, const std::uint32_t index, const bool on,
                       const bool bar, const bool centre = false,
                       const float size = 13.0f) {
        const bool held = drag_.parameter() == static_cast<int>(index);
        drawField(
            r,
            on && (held || hover(model::Target::DragField, static_cast<int>(index)))
        );
        if (bar) {
            const float position = normaliseParameter(index, parameters_[index]);
            const float from = centre ? 0.5f : 0.0f;
            const float low = std::min(from, position);
            const float high = std::max(from, position);
            if (high - low > 0.002f)
                fillRect(
                    {r.x + 1.0f + (r.width - 2.0f) * low, r.bottom() - 4.0f,
                     (r.width - 2.0f) * (high - low), 3.0f},
                    on ? kAccent : kBorder
                );
        }
        char text[24]{};
        model::formatValue(index, parameters_[index], text, sizeof(text));
        value(r.centreX(), r.centreY() - (bar ? 0.5f : -0.5f), text, size,
              on ? kInk : kMuted);
    }

    // A switch: a field with the name of its state. It has the accent
    // while it is not at its first state.
    void drawToggle(const Rect& r, const std::uint32_t index,
                    const char* const text, const bool on) {
        const bool set = parameters_[index] >= 0.5f;
        drawField(r, hover(model::Target::Toggle, static_cast<int>(index)),
                  set && on);
        label(r.centreX(), r.centreY() + 0.5f, text, 13.0f,
              on ? kInk : kMuted);
    }

    void drawSequencer() {
        const Rect panel = model::sequencerRect();
        fillRect(panel, kWell, 3.0f);
        const bool running = parameters_[kParameterSeq] >= 0.5f;
        const int count = static_cast<int>(parameters_[kParameterSeqSteps]);
        char text[24]{};

        // The row of settings.
        for (std::size_t field = 0; field < model::kSeqFieldCount; ++field) {
            const model::SeqField& spec = model::kSeqFields[field];
            const Rect r = model::seqFieldRect(field);
            const bool on = enabled(spec.parameter);
            if (spec.caption[0] != 0)
                caption(spec.captionX, r.centreY(), spec.caption,
                        on ? kMuted : kBorderHover);
            model::formatValue(spec.parameter, parameters_[spec.parameter], text,
                               sizeof(text));
            switch (spec.parameter) {
            case kParameterSeq:
                drawField(r, hover(model::Target::Toggle, kParameterSeq), running);
                label(r.x + 10.0f, r.centreY() + 0.5f, "Sequencer", 13.0f,
                      running ? kInk : kMuted, ALIGN_LEFT | ALIGN_MIDDLE);
                if (running)
                    fillRect(
                        {r.right() - 18.0f, r.centreY() - 4.0f, 8.0f, 8.0f},
                        kAccent
                    );
                break;
            case kParameterSeqRate:
                drawSelector(model::kMenuSeqRate, text, on, true);
                break;
            case kParameterSeqSteps:
                drawDragField(r, spec.parameter, on, false);
                break;
            case kParameterSeqSwing:
                drawDragField(r, spec.parameter, on, true);
                break;
            default:
                drawToggle(r, spec.parameter, text, on);
                break;
            }
        }
        drawStepButton(model::shiftLeftRect(), false,
                       hover(model::Target::ShiftLeft));
        drawStepButton(model::shiftRightRect(), true,
                       hover(model::Target::ShiftRight));
        const Rect clear = model::clearRect();
        outline(clear, hover(model::Target::Clear) ? kBorderHover : kBorder);
        label(clear.centreX(), clear.centreY() + 0.5f, "Clear", 12.0f,
              hover(model::Target::Clear) ? kInk : kMuted);

        // The names of the rows.
        const float gutter = model::kStepX - 8.0f;
        value(gutter, model::pitchRowY(12) + 5.0f, "+12", 10.0f, kMuted,
              ALIGN_RIGHT | ALIGN_MIDDLE);
        value(gutter, model::pitchRowY(0) + 5.0f, "0", 10.0f, kInk,
              ALIGN_RIGHT | ALIGN_MIDDLE);
        value(gutter, model::pitchRowY(-12) + 5.0f, "-12", 10.0f, kMuted,
              ALIGN_RIGHT | ALIGN_MIDDLE);
        const float names = panel.x + 14.0f;
        caption(names, model::kOffsetY + 11.5f, "SEMI");
        caption(names, model::kOctaveY + 11.5f, "OCT");
        caption(names, model::kGateY + 11.5f, "GATE");
        caption(names, model::kSlideY + 11.5f, "SLIDE");
        caption(names, model::kAccentY + 11.5f, "ACCENT");
        drawDragField(model::slideTimeRect(), kParameterSlideTime, true, false,
                      false, 11.0f);
        drawDragField(model::accentAmountRect(), kParameterAccent, true, false,
                      false, 11.0f);

        for (int index = 0; index < kStepCount; ++index) {
            const Step& step = stepAt(index);
            const bool used = running && index < count;
            const bool playing = meters_.live && meters_.step == index && used;
            const bool note = step.on && used;
            const Color ink = note ? kInk : kBorderHover;

            const Rect number = model::stepNumberRect(index);
            std::snprintf(text, sizeof(text), "%d", index + 1);
            value(number.centreX(), number.centreY() + 0.5f, text, 11.0f,
                  playing ? kAccent
                  : hover(model::Target::StepNumber, index) ? kInk
                  : step.on && used ? kMuted
                                    : kBorderHover);

            // The pitch: one row for each semitone. The note is a bar in
            // its row, and its length is the gate.
            const Rect pitch = model::stepPitchRect(index);
            fillRect(pitch, used ? kInset : kLineFaint, 2.0f);
            fillRect(
                {pitch.x, model::pitchRowY(0), pitch.width, model::kPitchRow},
                used ? kZeroRow : kLine
            );
            if (hover(model::Target::StepPitch, index) && !stepDrag_.active())
                fillRect(
                    {pitch.x, model::pitchRowY(hovered_.value), pitch.width,
                     model::kPitchRow},
                    alpha(kInk, 0.10f)
                );
            if (step.on) {
                const float top = model::pitchRowY(step.offset);
                const float zero = model::pitchRowY(0);
                const Color& colour = used ? kAccent : kBorderHover;
                // A line from the row of the key to the note.
                if (step.offset != 0)
                    fillRect(
                        {pitch.x, std::min(top, zero) + (step.offset > 0 ? model::kPitchRow : 0.0f),
                         2.0f, std::abs(top - zero)},
                        alpha(colour, 0.35f)
                    );
                fillRect(
                    {pitch.x, top,
                     std::max(4.0f, pitch.width * static_cast<float>(step.gate) / 100.0f),
                     model::kPitchRow},
                    colour
                );
            }

            // The offset and the octave as numbers, and the gate as a bar.
            const Rect offset = model::stepOffsetRect(index);
            fillRect(offset, used ? kInset : kLineFaint, 2.0f);
            if (hover(model::Target::StepOffset, index))
                outline(offset, kBorderHover);
            model::formatSigned(static_cast<float>(step.offset), "", text,
                                sizeof(text));
            value(offset.centreX(), offset.centreY() + 0.5f,
                  step.on ? text : "\xC2\xB7", 11.0f, ink);

            const Rect octave = model::stepOctaveRect(index);
            fillRect(octave, used ? kInset : kLineFaint, 2.0f);
            if (hover(model::Target::StepOctave, index))
                outline(octave, kBorderHover);
            model::formatSigned(static_cast<float>(step.octave), "", text,
                                sizeof(text));
            value(octave.centreX(), octave.centreY() + 0.5f,
                  step.on ? text : "\xC2\xB7", 11.0f,
                  note && step.octave != 0 ? kAccent : ink);

            const Rect gate = model::stepGateRect(index);
            fillRect(gate, used ? kInset : kLineFaint, 2.0f);
            if (step.on)
                fillRect(
                    {gate.x, gate.bottom() - 3.0f,
                     gate.width * static_cast<float>(step.gate) / 100.0f, 3.0f},
                    note ? kSoft : kBorder
                );
            if (hover(model::Target::StepGate, index))
                outline(gate, kBorderHover);
            std::snprintf(text, sizeof(text), "%d", step.gate);
            value(gate.centreX(), gate.centreY() - 0.5f,
                  step.on ? text : "\xC2\xB7", 11.0f, ink);

            // Slide and accent: a mark in the cell of a step that has it.
            for (const bool isSlide : {true, false}) {
                const Rect cell = isSlide ? model::stepSlideRect(index)
                                          : model::stepAccentRect(index);
                const bool set = isSlide ? step.slide : step.accent;
                fillRect(cell, used ? kInset : kLineFaint, 2.0f);
                if (hover(isSlide ? model::Target::StepSlide
                                  : model::Target::StepAccent,
                          index))
                    outline(cell, kBorderHover);
                if (set && step.on)
                    fillRect(
                        {cell.centreX() - (isSlide ? 12.0f : 4.0f),
                         cell.centreY() - (isSlide ? 1.5f : 4.0f),
                         isSlide ? 24.0f : 8.0f, isSlide ? 3.0f : 8.0f},
                        note ? kAccent : kBorderHover
                    );
                else
                    value(cell.centreX(), cell.centreY() + 0.5f, "\xC2\xB7",
                          11.0f, kBorderHover);
            }

            if (playing)
                outline(model::stepColumnRect(index), kInk, 2.0f);
        }
    }

    // One cycle of an LFO shape as a path in `r`.
    void lfoPath(const Rect& r, const int shape) {
        // Random: the same eight values in every picture.
        static constexpr float kRandom[8] = {0.3f, -0.6f, 0.8f, -0.1f,
                                             -0.9f, 0.5f, 0.1f, -0.4f};
        const float half = r.height * 0.5f - 10.0f;
        beginPath();
        const int steps = 138;
        for (int i = 0; i <= steps; ++i) {
            const double phase = std::min(0.9999, static_cast<double>(i) / steps);
            const double level =
                shape == dsp::kLfoRandom
                    ? kRandom[static_cast<int>(phase * 8.0)]
                    : dsp::lfoValue(shape, phase, 0.0);
            const float x = r.x + 6.0f + (r.width - 12.0f) * i / steps;
            const float y = r.centreY() - half * static_cast<float>(level);
            if (i == 0)
                moveTo(x, y);
            else
                lineTo(x, y);
        }
    }

    void drawLfoPanel() {
        const Rect panel = model::lfoRect();
        fillRect(panel, kWell, 3.0f);
        char text[24]{};

        // The tabs. A tab has a grip: it can be dragged to a knob.
        for (int lfo = 0; lfo < kLfoCount; ++lfo) {
            const Rect r = model::lfoTabRect(lfo);
            const bool on = lfo == lfoTab_;
            const bool lit = hover(model::Target::LfoTab, lfo);
            if (on)
                fillRect(r, kAccent, 2.0f);
            else
                outline(r, lit ? kBorderHover : kBorder);
            const Color& colour = on ? kOnAccent : lit ? kInk : kMuted;
            for (int dot = 0; dot < 6; ++dot)
                fillRect(
                    {r.x + 10.0f + static_cast<float>(dot % 2) * 4.0f,
                     r.centreY() - 5.0f + static_cast<float>(dot / 2) * 4.0f,
                     2.0f, 2.0f},
                    colour
                );
            std::snprintf(text, sizeof(text), "LFO %d", lfo + 1);
            label(r.centreX() + 6.0f, r.centreY() + 0.5f, text, 13.0f, colour);
        }

        // The shape over one cycle.
        const Rect plot = model::lfoPlotRect();
        fillRect(plot, kInset, 2.0f);
        fillRect({plot.x + 6.0f, plot.centreY() - 0.5f, plot.width - 12.0f, 1.0f},
                 kLine);
        const int shape =
            static_cast<int>(parameters_[lfoParameter(lfoTab_, kLfoFieldShape)]);
        lineJoin(ROUND);
        lfoPath(plot, shape);
        strokeWidth(2.0f);
        strokeColor(kAccent);
        stroke();
        lineJoin(MITER);
        // Where the LFO starts, and where it is now.
        const float start =
            parameters_[lfoParameter(lfoTab_, kLfoFieldPhase)] / 360.0f;
        const auto phaseX = [&](const float phase) {
            return plot.x + 6.0f + (plot.width - 12.0f) * std::min(phase, 1.0f);
        };
        fillRect({phaseX(start) - 0.5f, plot.y + 4.0f, 1.0f, plot.height - 8.0f},
                 kBorderHover);
        if (meters_.live && meters_.note >= 0) {
            const float phase = meters_.lfoPhase[static_cast<std::size_t>(lfoTab_)];
            fillRect({phaseX(phase) - 0.5f, plot.y + 4.0f, 1.0f, plot.height - 8.0f},
                     alpha(kInk, 0.7f));
        }

        caption(model::lfoShapeRect().x, model::kLfoFieldCaptionY, "SHAPE");
        caption(model::lfoRestartRect().x, model::kLfoFieldCaptionY, "RESTART");
        model::formatValue(lfoParameter(lfoTab_, kLfoFieldShape),
                           static_cast<float>(shape), text, sizeof(text));
        drawSelector(model::kMenuLfoShape, text, true);
        model::formatValue(
            lfoParameter(lfoTab_, kLfoFieldRestart),
            parameters_[lfoParameter(lfoTab_, kLfoFieldRestart)],
            text,
            sizeof(text)
        );
        drawSelector(model::kMenuLfoRestart, text, true);

        // The two connections: what the LFO moves, and how far.
        for (int slot = 0; slot < kLfoSlots; ++slot) {
            const std::uint32_t destination = lfoDestination(lfoTab_, slot);
            const bool connected =
                static_cast<int>(parameters_[destination]) != dsp::kDestinationNone;
            model::formatValue(destination, parameters_[destination], text,
                               sizeof(text));
            drawSelector(
                slot == 0 ? model::kMenuDestination1 : model::kMenuDestination2,
                text,
                connected
            );
            drawDragField(model::lfoAmountRect(slot), lfoAmount(lfoTab_, slot),
                          connected, true, true);
        }
    }

    void drawGroups() {
        for (const model::Group& group : model::kGroups) {
            fillRect({group.x, group.y, group.width, 1.0f}, kBorder);
            caption(group.x, group.y + 17.0f, group.title);
        }
    }

    // The rows of choices, the drive processes, the table and the delay
    // preset.
    void drawSelectors() {
        for (std::size_t row = 0; row < model::kChoicesCount; ++row) {
            const model::Choices& choices = model::kChoices[row];
            const int selected = static_cast<int>(parameters_[choices.parameter]);
            for (int choice = 0; choice < choices.count; ++choice) {
                const Rect r = model::choiceRect(row, choice);
                const bool on = selected == choice;
                const bool lit =
                    hovered_.target == model::Target::Choice &&
                    hovered_.index == static_cast<int>(choices.parameter) &&
                    hovered_.value == choice;
                if (on)
                    fillRect(r, kAccent, 2.0f);
                label(r.centreX(), r.centreY() + 0.5f,
                      choices.labels[static_cast<std::size_t>(choice)], 13.0f,
                      on ? kOnAccent : lit ? kInk : kMuted);
            }
            outline(choices.rect, kBorder);
        }

        const int drive = static_cast<int>(parameters_[kParameterDriveType]);
        for (int type = 0; type < dsp::kDriveTypeCount; ++type) {
            const Rect r = model::driveRect(type);
            const bool on = drive == type;
            const bool lit = hovered_.target == model::Target::Choice &&
                             hovered_.index == kParameterDriveType &&
                             hovered_.value == type;
            if (on)
                fillRect(r, kAccent, 2.0f);
            else
                outline(r, lit ? kBorderHover : kBorder);
            label(r.centreX(), r.centreY() + 0.5f,
                  dsp::kDriveNames[static_cast<std::size_t>(type)], 12.0f,
                  on ? kOnAccent : lit ? kInk : kMuted);
        }

        char text[24]{};
        model::formatValue(kParameterOsc1Table, parameters_[kParameterOsc1Table],
                           text, sizeof(text));
        drawSelector(model::kMenuTable, text, enabled(kParameterOsc1Table));

        const int preset = delayPresetIndex(parameters_);
        drawSelector(
            model::kMenuDelay,
            preset < 0 ? "Custom" : kDelayPresets[static_cast<std::size_t>(preset)].name,
            true
        );
    }

    // One cycle of the wave of Osc 1 at a position of the table.
    double oscSample(const int wave, const double phase,
                     const double position) const noexcept {
        switch (wave) {
        case dsp::kWaveSaw:
            return 2.0 * phase - 1.0;
        case dsp::kWaveSquare:
            return phase < parameters_[kParameterOsc1Width] / 100.0 ? 1.0 : -1.0;
        case dsp::kWaveTriangle:
            return 1.0 - 4.0 * std::abs(phase - 0.5);
        default:
            // The level with 64 harmonics.
            return tables_->read(
                static_cast<int>(parameters_[kParameterOsc1Table]),
                position,
                phase,
                1.0 / 128.0
            );
        }
    }

    void oscPath(const Rect& r, const int wave, const double position) {
        const float half = r.height * 0.5f - 14.0f;
        beginPath();
        const int steps = 136;
        for (int i = 0; i <= steps; ++i) {
            const double phase = std::min(0.9999, static_cast<double>(i) / steps);
            const float x = r.x + 7.0f + (r.width - 14.0f) * i / steps;
            const float y =
                r.centreY() -
                half * static_cast<float>(oscSample(wave, phase, position));
            if (i == 0)
                moveTo(x, y);
            else
                lineTo(x, y);
        }
    }

    // The wave of Osc 1. For a table: the frame at the position, and the
    // frames next to it behind it.
    void drawOscPlot() {
        const Rect r = model::oscPlotRect();
        fillRect(r, kWell, 3.0f);
        fillRect({r.x + 7.0f, r.centreY() - 0.5f, r.width - 14.0f, 1.0f}, kLine);
        const int wave = static_cast<int>(parameters_[kParameterOsc1Wave]);
        const bool table = wave == dsp::kWaveTable;
        // The position with the LFOs, while a note sounds.
        const double position =
            meters_.live && meters_.note >= 0
                ? meters_.tablePosition
                : parameters_[kParameterOsc1Position] / 100.0;
        lineJoin(ROUND);
        if (table) {
            for (const double shift : {-0.2, 0.2, -0.1, 0.1}) {
                const double other = position + shift;
                if (other < 0.0 || other > 1.0)
                    continue;
                oscPath(r, wave, other);
                strokeWidth(1.0f);
                strokeColor(std::abs(shift) > 0.15 ? kLine : kBorder);
                stroke();
            }
        }
        oscPath(r, wave, position);
        strokeWidth(2.0f);
        strokeColor(kAccent);
        stroke();
        lineJoin(MITER);
        if (table) {
            char text[16]{};
            const int frames = dsp::tableFrames(
                static_cast<int>(parameters_[kParameterOsc1Table])
            );
            std::snprintf(text, sizeof(text), "%d/%d",
                          static_cast<int>(
                              std::lround(position * (frames - 1))) + 1,
                          frames);
            value(r.right() - 7.0f, r.y + 11.0f, text, 10.0f, kMuted,
                  ALIGN_RIGHT | ALIGN_MIDDLE);
        }
    }

    // The picture of an envelope. A longer time makes a wider part.
    void drawEnvelopePlot(const bool filter) {
        const Rect r = model::envelopePlotRect(filter);
        fillRect(r, kWell, 3.0f);
        const model::EnvelopeShape shape = model::envelopeShape(
            filter ? kParameterFilterAttack : kParameterAmpAttack,
            parameters_
        );
        const float left = r.x + 8.0f;
        const float width = r.width - 16.0f;
        const float bottom = r.bottom() - 10.0f;
        const float height = r.height - 24.0f;
        const auto px = [&](const float time) { return left + width * time; };
        const auto py = [&](const float level) { return bottom - height * level; };
        // An exponential curve from 1 to 0 over `t` from 0 to 1.
        const auto fall = [](const float t) {
            const float end = std::exp(-5.0f);
            return (std::exp(-5.0f * t) - end) / (1.0f - end);
        };
        beginPath();
        moveTo(px(0.0f), py(0.0f));
        lineTo(px(shape.attack), py(1.0f));
        for (int i = 1; i <= 16; ++i) {
            const float t = static_cast<float>(i) / 16.0f;
            lineTo(
                px(shape.attack + (shape.decay - shape.attack) * t),
                py(shape.sustain + (1.0f - shape.sustain) * fall(t))
            );
        }
        lineTo(px(shape.hold), py(shape.sustain));
        for (int i = 1; i <= 16; ++i) {
            const float t = static_cast<float>(i) / 16.0f;
            lineTo(
                px(shape.hold + (shape.release - shape.hold) * t),
                py(shape.sustain * fall(t))
            );
        }
        lineJoin(ROUND);
        strokeWidth(2.0f);
        strokeColor(filter ? kSoft : kAccent);
        stroke();
        lineJoin(MITER);
        // The end of the note.
        fillRect({px(shape.hold) - 0.5f, r.y + 8.0f, 1.0f, r.height - 16.0f},
                 kLine);
    }

    void drawKnobControl(const int slot) {
        const model::Knob& knob = model::kKnobs[static_cast<std::size_t>(slot)];
        const std::uint32_t index =
            model::knobParameter(slot, parameters_, lfoTab_);
        const int parameter = static_cast<int>(index);
        KnobStyle style;
        style.active = drag_.parameter() == parameter;
        style.highlighted = hovered_.index == slot &&
                            (hovered_.target == model::Target::Knob ||
                             hovered_.target == model::Target::Value);
        style.focused = focused_ == parameter;
        style.dimmed = !enabled(index) ||
                       (slot == model::kKnobOsc1Shape &&
                        model::knobDestination(slot, parameters_) ==
                            dsp::kDestinationNone);
        style.bipolar = kParameterSpecs[index].minimum < 0.0f &&
                        index != kParameterVolume;
        style.soft = slot >= model::kKnobFilterAttack &&
                     slot <= model::kKnobFilterRelease;
        caption(knob.cx, model::knobCaptionY(slot),
                model::knobCaption(slot, parameters_),
                style.dimmed ? kBorderHover : kMuted,
                ALIGN_CENTER | ALIGN_MIDDLE);
        drawKnob(knob.cx, knob.cy, model::kKnobRadius,
                 normaliseParameter(index, parameters_[index]), style);
        if (entry_.knob == slot) {
            drawEntry(model::knobValueRect(slot), entry_.text, 13.0f);
            return;
        }
        char text[24]{};
        model::formatValue(index, parameters_[index], text, sizeof(text));
        value(knob.cx, model::knobValueY(slot), text, 13.0f,
              style.dimmed ? kMuted : kInk);
    }

    // A knob that an LFO moves has a ring that shows the range, and a box
    // with the number of the LFO.
    void drawConnections() {
        for (int id = 0; id < model::kConnectionCount; ++id) {
            const model::Connection c = model::connection(id, parameters_);
            if (c.knob < 0)
                continue;
            const model::Knob& knob = model::kKnobs[static_cast<std::size_t>(c.knob)];
            const std::uint32_t index =
                model::knobParameter(c.knob, parameters_, lfoTab_);
            const float amount = parameters_[lfoAmount(c.lfo, c.slot)] / 100.0f;
            const float span =
                std::abs(amount) *
                model::destinationSpan(
                    static_cast<int>(parameters_[lfoDestination(c.lfo, c.slot)]));
            const float position = normaliseParameter(index, parameters_[index]);
            const float low = std::clamp(position - span, 0.0f, 1.0f);
            const float high = std::clamp(position + span, 0.0f, 1.0f);
            const float radius = model::ringRadius(c.order);
            const bool shown = c.lfo == lfoTab_;
            const bool lit = hover(model::Target::Ring, id) ||
                             hover(model::Target::Badge, id) ||
                             drag_.parameter() ==
                                 static_cast<int>(lfoAmount(c.lfo, c.slot));
            beginPath();
            arc(knob.cx, knob.cy, radius, kArcStart, kArcStart + kArcRange, CW);
            strokeWidth(1.0f);
            strokeColor(lit ? kBorderHover : kLine);
            stroke();
            if (high - low > 0.002f) {
                beginPath();
                arc(knob.cx, knob.cy, radius, kArcStart + kArcRange * low,
                    kArcStart + kArcRange * high, CW);
                strokeWidth(2.0f);
                // A negative Amount turns the LFO over: the ring is grey.
                strokeColor(amount < 0.0f ? kSoft : kAccent);
                stroke();
            }

            const Rect badge = model::badgeRect(c);
            if (shown)
                fillRect(badge, kAccent, 2.0f);
            else {
                fillRect(badge, kDisc, 2.0f);
                outline(badge, lit ? kBorderHover : kBorder);
            }
            char text[4]{};
            std::snprintf(text, sizeof(text), "%d", c.lfo + 1);
            value(badge.centreX(), badge.centreY() + 0.5f, text, 10.0f,
                  shown ? kOnAccent : kInk);
        }
    }

    // The LFO that the pointer drags: a box at the pointer, and a circle
    // around each knob that can take it.
    void drawLfoDrag() {
        if (!lfoDrag_.moving)
            return;
        const int over = model::knobAt(lfoDrag_.x, lfoDrag_.y);
        for (int slot = 0; slot < model::kKnobLfoRate; ++slot) {
            const bool possible =
                model::dropOnKnob(lfoDrag_.lfo, slot, parameters_).possible;
            if (!possible && slot != over)
                continue;
            const model::Knob& knob = model::kKnobs[static_cast<std::size_t>(slot)];
            beginPath();
            circle(knob.cx, knob.cy, 33.0f);
            strokeWidth(slot == over ? 2.0f : 1.0f);
            strokeColor(!possible ? kBorderHover
                        : slot == over ? kAccent
                                       : alpha(kAccent, 0.35f));
            stroke();
        }
        const Rect box{static_cast<float>(lfoDrag_.x) + 10.0f,
                       static_cast<float>(lfoDrag_.y) + 10.0f, 52.0f, 22.0f};
        fillRect(box, kAccent, 2.0f);
        char text[8]{};
        std::snprintf(text, sizeof(text), "LFO %d", lfoDrag_.lfo + 1);
        label(box.centreX(), box.centreY() + 0.5f, text, 12.0f, kOnAccent);
    }

    // One entry of the status line: a caption and a value. Returns the
    // position after it.
    float drawStatus(const float x, const char* const name,
                     const char* const text) {
        caption(x, model::kStatusY, name);
        textLetterSpacing(1.3f);
        fontSize(11.0f);
        const float valueX = x + textWidth(name) + 9.0f;
        textLetterSpacing(0.0f);
        value(valueX, model::kStatusY, text, 12.0f, kInk,
              ALIGN_LEFT | ALIGN_MIDDLE);
        fontFace("mono");
        fontSize(12.0f);
        const float end = valueX + textWidth(text) + 24.0f;
        fontFace("regular");
        return end;
    }

    // The status line: the tempo, the note that sounds and the step.
    void drawStatusLine() {
        fillRect(
            {model::kPadding, model::kStatusLineY,
             model::kWidth - 2.0f * model::kPadding, 1.0f},
            kLine
        );
        char text[32]{};
        float x = model::kPadding;
        if (meters_.live && meters_.tempo > 0.0f)
            model::formatTempo(meters_.tempo, text, sizeof(text));
        else
            std::snprintf(text, sizeof(text), "--");
        x = drawStatus(x, "TEMPO", text);
        model::formatNote(meters_.live ? meters_.note : -1, text, sizeof(text));
        x = drawStatus(x, "NOTE", text);
        if (meters_.live && meters_.step >= 0)
            std::snprintf(text, sizeof(text), "%d/%d", meters_.step + 1,
                          static_cast<int>(parameters_[kParameterSeqSteps]));
        else
            std::snprintf(text, sizeof(text), "--");
        drawStatus(x, "STEP", text);
        caption(model::kWidth - model::kPadding, model::kStatusY, "V0.1.0",
                kMuted, ALIGN_RIGHT | ALIGN_MIDDLE);
    }

    ParameterValues parameters_{};
    Pattern pattern_;
    const dsp::Wavetables* tables_;
    bassliner::ui::shared::VerticalDrag drag_;
    bassliner::ui::shared::ScrollAccumulator scroll_;
    StepDrag stepDrag_;
    LfoDrag lfoDrag_;
    Entry entry_;
    Meters meters_;
    MeterData* source_ = nullptr;
    model::Hit hovered_;
    model::Hit lastClick_;
    std::uint32_t lastClickTime_ = 0;
    int menu_ = model::kMenuNone;
    int hoveredItem_ = -1;
    // The parameter that the arrow keys change.
    int focused_ = -1;
    // The LFO that the panel shows.
    int lfoTab_ = 0;
    int scale_ = 100;
    DGL_NAMESPACE::MouseCursor cursor_ = DGL_NAMESPACE::kMouseCursorArrow;

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BasslinerUI)
};

UI* createUI() { return new BasslinerUI(); }

END_NAMESPACE_DISTRHO
