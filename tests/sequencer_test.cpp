// The sequencer: where the steps start and end, which key sets the pitch,
// Latch, and the mode without a pattern.

#include <cmath>
#include <cstdlib>
#include <vector>

#include "BasslinerSequencer.hpp"
#include "check.h"

using namespace bassliner::plugin;

namespace {

constexpr double kRate = 48000.0;
// At 120 BPM one sixteenth is 6000 samples.
constexpr int kStep = 6000;

struct Event {
    int sample;
    bool on;
    int note;
};

struct Runner {
    Sequencer sequencer;
    SequencerSettings settings;
    Transport transport;
    Pattern pattern;
    std::vector<Event> events;
    // The notes that start with no new attack, and the notes with an accent.
    std::vector<Event> glides;
    std::vector<Event> accents;
    int sample = 0;

    Runner() {
        sequencer.setSampleRate(kRate);
        sequencer.reset();
    }

    // Run blocks of 64 samples. The host position moves when it plays.
    void run(const int samples) {
        for (int done = 0; done < samples;) {
            const int block = std::min(64, samples - done);
            sequencer.beginBlock(settings, transport);
            for (int i = 0; i < block; ++i, ++sample) {
                const Sequencer::Tick tick = sequencer.advance(pattern);
                if (tick.noteOff)
                    events.push_back({sample, false, 0});
                if (tick.noteOn)
                    events.push_back({sample, true, tick.note});
                if (tick.glide)
                    glides.push_back({sample, true, tick.note});
                if (tick.accent)
                    accents.push_back({sample, true, tick.note});
            }
            if (transport.playing)
                transport.quarters += block * transport.tempo / 60.0 / kRate;
            done += block;
        }
    }

    std::vector<Event> notes() const {
        std::vector<Event> result;
        for (const Event& event : events) {
            if (event.on)
                result.push_back(event);
        }
        return result;
    }
};

} // namespace

int main() {
    // The host stands: the pattern starts at step 1 with the key.
    {
        Runner r;
        r.pattern.steps[1] = {true, 7, 0, 50};
        r.pattern.steps[2] = {false, 0, 0, 50};
        r.pattern.steps[3] = {true, -5, 1, 100};
        r.run(1000);
        CHECK(r.events.empty());
        CHECK(r.sequencer.step() == -1);
        r.sequencer.keyDown(40);
        r.run(4 * kStep + 10);
        CHECK(r.events.size() == 6);
        if (r.events.size() == 6) {
            // Step 1: a note for half the step.
            CHECK(r.events[0].sample == 1000 && r.events[0].on);
            CHECK(r.events[0].note == 40);
            CHECK(!r.events[1].on);
            CHECK(std::abs(r.events[1].sample - (1000 + kStep / 2)) <= 1);
            // Step 2: the offset.
            CHECK(std::abs(r.events[2].sample - (1000 + kStep)) <= 1);
            CHECK(r.events[2].note == 47);
            CHECK(!r.events[3].on);
            // Step 3 is a rest. Step 4: offset and octave, a gate of 100 %.
            CHECK(std::abs(r.events[4].sample - (1000 + 3 * kStep)) <= 1);
            CHECK(r.events[4].note == 40 - 5 + 12);
            // Step 5 starts with no note-off before it.
            CHECK(r.events[5].on);
            CHECK(std::abs(r.events[5].sample - (1000 + 4 * kStep)) <= 1);
        }
        CHECK(r.sequencer.step() == 4);

        // The key goes up: the note ends and the pattern stops.
        r.events.clear();
        r.sequencer.keyDown(40);
        r.run(100);
        r.sequencer.keyUp(40);
        r.run(kStep);
        CHECK(!r.events.empty() && !r.events.back().on);
        CHECK(r.sequencer.step() == -1);
        CHECK(!r.sequencer.sounding());
    }

    // A note with a gate of 100 % ends when a rest starts.
    {
        Runner r;
        r.pattern.steps[0].gate = 100;
        r.pattern.steps[1].on = false;
        r.sequencer.keyDown(36);
        r.run(kStep + 10);
        CHECK(r.events.size() == 2);
        if (r.events.size() == 2) {
            CHECK(!r.events[1].on);
            CHECK(std::abs(r.events[1].sample - kStep) <= 1);
        }
    }

    // The length of the pattern, the rate, and swing.
    {
        Runner r;
        r.settings.steps = 3;
        for (int i = 0; i < 3; ++i)
            r.pattern.steps[static_cast<std::size_t>(i)].offset = i;
        r.sequencer.keyDown(50);
        r.run(7 * kStep - 10);
        const std::vector<Event> notes = r.notes();
        CHECK(notes.size() == 7);
        if (notes.size() == 7) {
            CHECK(notes[3].note == 50);
            CHECK(notes[5].note == 52);
            CHECK(notes[6].note == 50);
        }
    }
    {
        Runner r;
        r.settings.rate = 2; // 1/8T: three steps in a quarter note
        r.sequencer.keyDown(50);
        r.run(24000 - 10);
        CHECK(r.notes().size() == 3);
        if (r.notes().size() == 3)
            CHECK(std::abs(r.notes()[1].sample - 8000) <= 1);
    }
    {
        Runner r;
        r.settings.swing = 1.0;
        r.sequencer.keyDown(50);
        r.run(4 * kStep - 10);
        const std::vector<Event> notes = r.notes();
        CHECK(notes.size() == 4);
        if (notes.size() == 4) {
            // The second step of a pair is at two thirds of the pair.
            CHECK(std::abs(notes[1].sample - 8000) <= 1);
            CHECK(std::abs(notes[2].sample - 12000) <= 1);
            CHECK(std::abs(notes[3].sample - 20000) <= 1);
        }
        // The gate is a share of the shorter step.
        CHECK(std::abs(r.events[3].sample - (8000 + 2000)) <= 1);
    }

    // The host plays, Restart is Bar: the step comes from the host.
    {
        Runner r;
        r.transport.playing = true;
        r.transport.quarters = 4.0 + 1.5; // bar 2, step 7 starts here
        for (int i = 0; i < kStepCount; ++i)
            r.pattern.steps[static_cast<std::size_t>(i)].offset = i % 12;
        r.run(100);
        r.sequencer.keyDown(36);
        r.run(2 * kStep);
        const std::vector<Event> notes = r.notes();
        CHECK(notes.size() == 3);
        if (notes.size() == 3) {
            // The key came early in step 7, so step 7 plays at once.
            CHECK(notes[0].sample == 100);
            CHECK(notes[0].note == 36 + 6);
            CHECK(std::abs(notes[1].sample - kStep) <= 1);
            CHECK(notes[1].note == 36 + 7);
        }
        CHECK(r.sequencer.step() == 8);

        // A key that comes late in a step waits for the next step.
        r.sequencer.keyUp(36);
        r.run(kStep / 2 + 500);
        r.events.clear();
        const int pressed = r.sample;
        r.sequencer.keyDown(38);
        r.run(kStep);
        CHECK(r.notes().size() == 1);
        if (r.notes().size() == 1) {
            CHECK(r.notes()[0].sample > pressed + 100);
            CHECK(r.notes()[0].sample % kStep <= 1);
        }

        // With Restart Note the pattern starts at step 1 at once.
        r.sequencer.keyUp(38);
        r.run(1000);
        r.settings.restartNote = true;
        r.events.clear();
        const int restarted = r.sample;
        r.sequencer.keyDown(36);
        r.run(64);
        CHECK(r.notes().size() == 1);
        if (r.notes().size() == 1) {
            CHECK(r.notes()[0].sample == restarted);
            CHECK(r.notes()[0].note == 36);
        }
    }

    // The host jumps: the pattern follows.
    {
        Runner r;
        r.transport.playing = true;
        r.sequencer.keyDown(36);
        r.run(kStep / 2);
        CHECK(r.sequencer.step() == 0);
        r.transport.quarters = 2.25; // step 10
        r.run(64);
        CHECK(r.sequencer.step() == 9);
    }

    // The last key sets the pitch. It goes back to a key that is held.
    {
        Runner r;
        r.sequencer.keyDown(40);
        r.run(100);
        r.sequencer.keyDown(45);
        r.run(kStep);
        CHECK(r.notes().back().note == 45);
        r.sequencer.keyUp(45);
        r.run(kStep);
        CHECK(r.notes().back().note == 40);
        CHECK(r.sequencer.running());
        // The second key did not start the pattern again.
        CHECK(r.sequencer.step() == 2);
    }

    // Latch: the pattern runs on, until the host stops.
    {
        Runner r;
        r.settings.latch = true;
        r.transport.playing = true;
        r.sequencer.keyDown(40);
        r.run(100);
        r.sequencer.keyUp(40);
        r.run(3 * kStep);
        CHECK(r.sequencer.running());
        CHECK(r.notes().size() == 4);
        r.sequencer.keyDown(43);
        r.run(kStep);
        r.sequencer.keyUp(43);
        r.run(kStep);
        CHECK(r.notes().back().note == 43);
        r.transport.playing = false;
        r.run(128);
        CHECK(!r.sequencer.running());
        CHECK(!r.events.back().on);
    }
    {
        Runner r;
        r.settings.latch = true;
        r.sequencer.keyDown(40);
        r.run(100);
        r.sequencer.keyUp(40);
        r.run(kStep);
        CHECK(r.sequencer.running());
        r.settings.latch = false;
        r.run(128);
        CHECK(!r.sequencer.running());
        r.settings.latch = true;
        r.sequencer.keyDown(40);
        r.run(100);
        r.sequencer.keyUp(40);
        r.sequencer.allKeysUp();
        r.run(128);
        CHECK(!r.sequencer.running());
    }

    // Sequencer off: a key plays one note for as long as it is held.
    {
        Runner r;
        r.settings.enabled = false;
        r.run(64);
        r.sequencer.keyDown(40);
        r.run(5 * kStep);
        CHECK(r.events.size() == 1);
        CHECK(r.events[0].on && r.events[0].note == 40);
        CHECK(r.sequencer.step() == -1);
        r.sequencer.keyDown(47);
        r.run(64);
        CHECK(r.events.size() == 2 && r.events[1].note == 47);
        r.sequencer.keyUp(47);
        r.run(64);
        CHECK(r.events.size() == 3 && r.events[2].note == 40);
        r.sequencer.keyUp(40);
        r.run(64);
        CHECK(r.events.size() == 4 && !r.events[3].on);
        // A key that is not the last one goes up: nothing changes.
        r.sequencer.keyDown(40);
        r.sequencer.keyDown(47);
        r.run(64);
        const std::size_t count = r.events.size();
        r.sequencer.keyUp(40);
        r.run(64);
        CHECK(r.events.size() == count);
        // The mode changes: the note ends, and the pattern starts with the
        // key that is held.
        r.events.clear();
        r.settings.enabled = true;
        r.run(64);
        CHECK(r.events.size() == 2);
        CHECK(!r.events[0].on && r.events[1].on);
        CHECK(r.sequencer.step() == 0);
        // Back: the key plays one note.
        r.events.clear();
        r.settings.enabled = false;
        r.run(2 * kStep);
        CHECK(r.events.size() == 2 && r.events[1].on);
        CHECK(r.events[1].note == 47);
    }

    // A slide: the note lasts to the next step, and the note there starts
    // with no new attack. A rest after a slide ends the note.
    {
        Runner r;
        r.pattern.steps[0] = {true, 0, 0, 50, true, false};
        r.pattern.steps[1] = {true, 7, 0, 50, true, true};
        r.pattern.steps[2] = {true, 3, 0, 50};
        r.pattern.steps[3] = {true, 0, 0, 50, true, false};
        r.pattern.steps[4].on = false;
        r.sequencer.keyDown(40);
        r.run(4 * kStep + 64);
        // Step 1 starts, steps 2 and 3 go on, step 3 ends at its gate,
        // step 4 starts and ends at the rest.
        CHECK(r.events.size() == 4);
        CHECK(r.events[0].on && r.events[0].note == 40);
        CHECK(!r.events[1].on);
        CHECK(std::abs(r.events[1].sample - (2 * kStep + kStep / 2)) <= 2);
        CHECK(r.events[2].on && std::abs(r.events[2].sample - 3 * kStep) <= 2);
        CHECK(!r.events[3].on && std::abs(r.events[3].sample - 4 * kStep) <= 2);
        CHECK(r.glides.size() == 2);
        CHECK(r.glides[0].note == 47 && std::abs(r.glides[0].sample - kStep) <= 2);
        CHECK(r.glides[1].note == 43);
        CHECK(r.accents.size() == 1 && r.accents[0].note == 47);
    }

    // More keys than the list holds are safe.
    {
        Runner r;
        for (int note = 30; note < 60; ++note)
            r.sequencer.keyDown(note);
        r.run(64);
        CHECK(r.notes().back().note == 59);
        for (int note = 30; note < 60; ++note)
            r.sequencer.keyUp(note);
        r.run(64);
        CHECK(!r.sequencer.running());
    }
    return test::result("sequencer");
}
