# Bassliner

[![Build](https://github.com/HelgeSverre/bassliner/actions/workflows/build.yml/badge.svg)](https://github.com/HelgeSverre/bassliner/actions/workflows/build.yml)
![VST3](https://img.shields.io/badge/VST3-supported-success)
![CLAP](https://img.shields.io/badge/CLAP-supported-success)
![LV2](https://img.shields.io/badge/LV2-supported-success)
![Audio Unit](https://img.shields.io/badge/Audio%20Unit-supported-success)
[![Licence MIT](https://img.shields.io/badge/licence-MIT-blue)](LICENSE)

**A monophonic bass synth with a 16-step sequencer for trance basslines.**

Hold one key to play a pattern. Change keys to transpose the whole line,
including its slides, accents and rests. The two oscillators feed a filter,
drive and ping-pong delay. Three LFOs can each move two controls.

[Install](#install) · [Quick start](#quick-start) · [Controls](#controls) · [Build](#build) · [References](#references)

[![Bassliner with the step sequencer, synth controls and modulation panel](docs/screenshots/bassliner.png)](docs/screenshots/bassliner.png)

## What it does

- **A step sequencer with 16 steps.** Each step has an offset in semitones,
  an octave, a gate length, a slide and an accent, or it is a rest.
- **Two oscillators.** Saw, square and triangle. Oscillator 1 also plays a
  wavetable, and its position in the table is a control that a host or an LFO
  can move.
- **A sub oscillator** that goes around the filter and the drive.
- **A filter with four types**, with an envelope and key follow.
- **Three envelopes**: one for the level, one for the filter, and a short
  one for the pitch at the start of a note.
- **A drive stage with seven processes**, after the manner of the Access
  Virus: three waveshapers, a hard clipper, a rectifier, a bit reducer and a
  rate reducer.
- **Width** for the part of the sound above the bass. The sum of the two
  channels does not change.
- **A ping-pong delay** in time with the host, with presets for bass sounds.
- **Three LFOs** in time with the host. Each has two destinations. You drag
  an LFO to a knob to connect it.
- **Factory presets.** A preset holds the sound and the pattern.

## Formats and systems

| Format | Bundle |
| --- | --- |
| VST3 | `Bassliner.vst3` |
| CLAP | `Bassliner.clap` |
| LV2 | `Bassliner.lv2` |
| Audio Unit (macOS) | `Bassliner.component` |

Bassliner takes MIDI notes and returns stereo audio. It builds on macOS, Linux and Windows.

## Install

[Build from source](#build) or download and extract an archive from a successful [Actions run](https://github.com/HelgeSverre/bassliner/actions/workflows/build.yml) while its artifacts are available.

Copy the entire bundle for your format into the matching folder. From a source checkout, `just install` builds and copies the bundles for your user account.

| System | VST3 | CLAP | LV2 | Audio Unit |
| --- | --- | --- | --- | --- |
| macOS | `~/Library/Audio/Plug-Ins/VST3` | `~/Library/Audio/Plug-Ins/CLAP` | `~/Library/Audio/Plug-Ins/LV2` | `~/Library/Audio/Plug-Ins/Components` |
| Linux | `~/.vst3` | `~/.clap` | `~/.lv2` | — |
| Windows | `%LOCALAPPDATA%\Programs\Common\VST3` | `%LOCALAPPDATA%\Programs\Common\CLAP` | `%APPDATA%\LV2` | — |

Rescan plugins in your DAW and look for **Bassliner** under instruments.

## Quick start

1. Load **Bassliner** on an instrument track and choose **Offbeat classic** in the [preset menu](docs/screenshots/bassliner-presets.png).
2. Start playback and hold A1. You should hear one bass note between each pair of beats. Hold another key to transpose the pattern.
3. Try [**Growl**](docs/screenshots/bassliner-growl.png) and listen to the wavetable and cutoff move on each step. Turn off **Sequencer** to play individual notes.

## Controls

[Sequencer](#the-sequencer) · [Oscillators](#the-oscillators) · [Filter](#the-filter) · [Envelopes](#the-envelopes) · [Drive](#drive) · [Width](#width) · [Delay](#the-delay) · [LFOs](#the-lfos)

### Using the editor

| To do this | Do this |
| --- | --- |
| Put a note on a step | Click a row in the tall cell of the step. Drag to set more steps. |
| Make a step a rest | Click its note, click its number, or click the step with the right button. |
| Change Semi, Oct or Gate | Drag the cell up or down, or use the wheel. A double click gives the default value. |
| Set Slide or Accent | Click the cell of the step in the Slide or Accent row. Drag the field next to the name of the row for Slide Time and Accent. |
| Move the pattern | The two arrows move the steps inside the length of the pattern. Clear makes every step a rest. |
| Change a knob | Drag up or down, or use the wheel. Shift makes the change finer. A double click gives the default value. |
| Type a value | Double-click the value below a knob. Enter takes it, Escape leaves it. |
| Connect an LFO | Drag its tab to a knob. Escape ends the drag. |

### The header and the presets

| Control | What it does |
| --- | --- |
| **Preset** | The name of the preset. A click opens the list. The arrows select the previous and the next preset. "Custom" shows after a change. |
| **Size** | The editor size: 100 %, 150 % or 200 %. |

Bassliner is an instrument, so it has no Bypass.

The editor has no state for the preset name. It shows the name of the preset
whose values and pattern are set, and "Custom" for other values.

See [presets and state](#presets-and-state) for the factory bank and pattern format.

### The sequencer

The sequencer runs while a key is held. The key sets the pitch of the
pattern.

#### A step

| Field | Values | What it does |
| --- | --- | --- |
| **Note** | On, Rest | A rest plays nothing. |
| **Offset** | -12 to +12 semitones | The pitch of the step, from the held key. |
| **Octave** | -2 to +2 | Moves the step by whole octaves. |
| **Gate** | 5 % to 100 % | How much of the step the note lasts. At 100 % the note lasts until the next step starts. |
| **Slide** | On, Off | The note lasts until the next step, and the next note does not start again: the pitch glides to it. |
| **Accent** | On, Off | The step is louder and brighter. |

A step that is not a rest starts the envelopes again, unless the step before
it has Slide.

**Slide.** A step with Slide ignores its gate and holds its note to the end
of the step. If the next step is a note, the envelopes and the phase of the
oscillators go on, and the pitch moves to the new note on an exponential
curve. **Slide Time** is the time to 0.1 % of the way. The default of
150 ms is the slide of the TB-303 (a time constant of 22 ms). If the next
step is a rest, the note ends there. A slide from the last step goes to the
first step.
**Accent.** At the parameter **Accent** = 100 %, a step with Accent is 9 dB
louder and its filter envelope opens the cutoff 1.5 octaves more. At 0 % an
accent does nothing. A pattern where the note after the kick has no accent
and the next notes have one gives the soft-loud-loud line of a rolling
bass.

The pattern is part of the plugin state. It is not a set of parameters, so a
host cannot automate one step. A preset holds a pattern.

#### Timing

| Case | What the sequencer does |
| --- | --- |
| The host plays, Restart is Bar | The step comes from the position of the host, counted from the start of the song. A pattern with rests on the beat stays between the kicks, whenever you press the key. |
| The host plays, Restart is Note | The pattern starts at step 1 when a key goes down. |
| The host stands | The pattern starts at step 1 when a key goes down, and runs at the tempo of the host. |

With Restart Bar, a key that goes down in the first quarter of a step plays
that step at once. A key that goes down later waits for the next step.

Swing moves every second step later. At 0 % the steps are even. At 100 % the
second step of each pair is at two thirds of the pair, which is a triplet
feel.

#### Keys

- The last key that went down sets the pitch. When it goes up, the pitch
  goes back to a key that is still held.
- With Latch on, the pattern runs on after all keys are up, until a new key
  goes down or the host stops.
- The velocity of a key has no effect.
- With Sequencer off, the plugin is a plain mono synthesizer: a key plays a
  note for as long as it is held. Each new key starts the envelopes again.
- A change of Sequencer ends the note. The new mode starts with the keys
  that are held.

### The oscillators

All oscillators start at phase 0 when a note starts. Every note of a pattern
then has the same attack.

| | Osc 1 | Osc 2 |
| --- | --- | --- |
| Waves | Saw, Square, Triangle, Table | Saw, Square, Triangle |
| Tune | -24 to +24 semitones | -24 to +24 semitones |
| Fine | | Detune, -50 to +50 cents |
| Pulse width | Width, for Square | Fixed at 50 % |
| Wavetable | Table and Position, for Table | |
| Level | Fixed | Level, 0 % to 100 % |

In the editor, the second knob of Osc 1 is Width while the wave is Square,
and Position while the wave is Table. For Saw and Triangle the knob is
dimmed.

#### The wavetables

Osc 1 has 24 built-in tables. **Position** blends adjacent frames, from the
first at 0% to the last at 100%. Each frame contains one waveform cycle.
The editor shows the current frame and its neighbours. Automate Position for
a sweep. The host cannot automate Table because switching tables mid-note can click.

<details>
<summary>All 24 wavetables and their frame counts</summary>

Tables 0–7 each have 64 frames. Bassliner generates them from formulas.

| ID | Table | How the sound changes with Position |
| ---: | --- | --- |
| 0 | Classic | Triangle to saw to square to a 5% pulse. |
| 1 | Harmonics | Builds a saw one harmonic at a time, from the fundamental to 64 harmonics. |
| 2 | Resonant | Moves a resonant low-pass peak from harmonic 2 to harmonic 40. |
| 3 | Vowel A | Moves two formants through U, O, A, E and I. |
| 4 | Vowel B | Raises three formants by one octave. |
| 5 | Sync | Sweeps a windowed saw from one to eight cycles per period. |
| 6 | Fold | Raises the input gain of a sine wave folder from 1 to 8. |
| 7 | FM | Increases phase modulation by a sine at twice the oscillator frequency. |

Tables 8–23 use harmonic data from the Access Virus TI. Each has its own frame count.

| ID | Table | Frames | ID | Table | Frames |
| ---: | --- | ---: | ---: | --- | ---: |
| 8 | Finger Bass | 6 | 16 | Pling Saw | 8 |
| 9 | Robot Wars | 8 | 17 | Bump Sweep | 8 |
| 10 | Sawsalito | 5 | 18 | Formantera | 12 |
| 11 | Throaty | 7 | 19 | Voxonix | 11 |
| 12 | Evil | 33 | 20 | Potassium | 18 |
| 13 | FM Grit | 10 | 21 | Friction | 11 |
| 14 | Eat Pulse | 15 | 22 | Bad Signs | 6 |
| 15 | Roughage | 64 | 23 | Domina7rix | 7 |

`tools/virus_tables.py` writes `dsp/virus_tables.h` from a file with the
harmonics of the Virus tables. Roughage has 85 waves in the Virus and 64
frames here.

</details>

### The filter

| Type | Slope | Made with |
| --- | --- | --- |
| Low-pass 24 dB | 24 dB per octave | A model of a ladder filter with four stages and one saturating stage in the feedback. |
| Low-pass 12 dB | 12 dB per octave | A state-variable filter. |
| Band-pass 12 dB | 6 dB per octave on each side | The same state-variable filter. |
| High-pass 12 dB | 12 dB per octave | The same state-variable filter. |

Both filters are made without a delay in the feedback path, so the cutoff
frequency is right up to high frequencies, and a fast change of the cutoff
does not make the filter unstable.

| Control | Range | What it does |
| --- | --- | --- |
| **Cutoff** | 20 Hz to 20 kHz | The cutoff frequency, for a note at C1 (MIDI note 36). |
| **Reso** | 0 % to 100 % | The resonance. The filter does not oscillate on its own. |
| **Env** | -100 % to +100 % | How far the filter envelope moves the cutoff. 100 % is 6 octaves. A negative value moves it down. |
| **Key** | 0 % to 100 % | Key follow. At 100 % the cutoff moves one octave for each octave of the note. |

#### The sub oscillator

The sub oscillator plays the note of the step 0, 1 or 2 octaves down, as a
sine, a triangle or a square. It follows the amp envelope and then joins the
signal after Tone. The filter, the drive and the LFOs on the cutoff do not
change it, so the low end has the same level on every step. Width and the
delay do not take it either: the sub is the same in both channels. Osc 1
Tune, the pitch envelope and the LFOs on the pitch do not move it.

The sub oscillator starts each note at the phase of the first harmonic of
Osc 1. For Table that is the phase of the frame at Position. So the two add
at the octave of the note and do not cancel.

| Control | Range | What it does |
| --- | --- | --- |
| **Wave** | Sine, Triangle, Square | Sine has no harmonics. Triangle and Square are heard on small speakers. |
| **Octave** | 0, -1, -2 | Octaves below the note. |
| **Level** | 0 % to 100 % | At 0 % the sub oscillator is off. |

#### The pitch envelope

The pitch envelope moves Osc 1 and Osc 2 at the start of a note and falls to
0 on an exponential curve. It gives a note a click or a thump. A slide does
not start it.

| Control | Range | What it does |
| --- | --- | --- |
| **Amount** | -24 to +24 semitones | Where the pitch starts, from the note. |
| **Decay** | 1 ms to 1 s | The time to 0.1 % of the way. |

### The envelopes

The amp envelope sets the level. The filter envelope moves the cutoff. Both
have the same four controls.

| Control | Range | What it does |
| --- | --- | --- |
| **Attack** | 0.5 ms to 5 s | The time to the top. |
| **Decay** | 1 ms to 5 s | The time from the top to the Sustain level. |
| **Sustain** | 0 % to 100 % | The level while the note lasts. |
| **Release** | 1 ms to 5 s | The time to silence after the note ends. |

Attack is a straight line. Decay and Release are exponential curves: the
time is the time to 0.1 % of the way. A new step starts the attack from the
current level. The shortest attack is 0.5 ms and not 0, so a note does not
start with a click.

### Drive

Drive comes after the amplifier, so a loud part of a note gets more
distortion than its tail. **Amount** sets how strong the process is. **Mix**
sets the share of the processed signal. **Tone** is a low-pass filter of
12 dB per octave after the drive, from 200 Hz to 20 kHz. It takes away the
hard top that a drive process adds. At 20 kHz it is off.

| No. | Type | What it does |
| --- | --- | --- |
| 0 | Off | Nothing. |
| 1 | Light | A soft curve that is not the same for the two halves of the wave. It adds even and odd harmonics. |
| 2 | Soft | The same kind of curve, with a lower limit for the negative half. |
| 3 | Hard | The same kind of curve, close to a clipper. |
| 4 | Digital | Gain, then a hard limit at full scale. |
| 5 | Rectify | Changes the gain of the positive half of the wave, then removes the DC that this makes. |
| 6 | Bits | Rounds the signal to steps. |
| 7 | Rate | Holds each sample for some time. |

See the [drive equations](#dsp) for how **Amount** changes each process.

### Width

Width makes the sound above 200 Hz wide. The plugin takes that part of the
signal, sends it through two short delays whose times move slowly, and uses
the difference of the two as the side signal: it is added to the left
channel and taken from the right. The sum of the channels is the same as at
Width 0, so the sound does not change in mono, and the bass below 200 Hz
and the sub oscillator stay in the centre.

### The delay

The input is the sum of both channels. The first repeat comes from the left,
the second from the right, and so on. The time is always a note length at the
tempo of the host.

| Control | Range | What it does |
| --- | --- | --- |
| **Time** | 1/32, 1/16T, 1/16, 1/8T, 1/8, 3/16, 1/4T, 1/4, 3/8 | The time between two repeats. |
| **Feedback** | 0 % to 90 % | How much of each repeat goes into the next one. |
| **Low cut** | 20 Hz to 2 kHz | Removes the low end of the repeats. |
| **Mix** | 0 % to 100 % | The level of the repeats. The direct signal always has its full level. |

See [presets and state](#presets-and-state) for the eight delay presets.

### The LFOs

There are three LFOs with the same controls. The editor shows one at a time.
Select one with its tab.

| Control | Values | What it does |
| --- | --- | --- |
| **Shape** | Sine, Triangle, Saw down, Saw up, Square, Random | Random is a new value for each cycle. |
| **Rate** | 4 bars, 2 bars, 1 bar, 1/2, 1/4, 1/4T, 1/8, 1/8T, 1/16, 1/16T, 1/32 | The length of one cycle. |
| **Phase** | 0 to 360 degrees | Where in the cycle the LFO starts. |
| **Fade** | 0 ms to 2 s | The time in which the LFO comes in after it starts again. It has no effect with Restart Free. |
| **Restart** | Free, Each note, Each step | Free: the LFO follows the position of the host. Each note: it starts again when a key goes down. Each step: it starts again with each step of the sequencer. |
| **Destination 1, 2** | See the next table | What the LFO moves. |
| **Amount 1, 2** | -100 % to +100 % | How far it moves it. |

#### Destinations

The LFO goes from -1 to +1. The table gives the change at +1 with an Amount
of 100 %. A value that leaves the range of its control stops at the end of
the range.

| No. | Destination | Change at 100 % |
| --- | --- | --- |
| 0 | None | |
| 1 | Pitch | 12 semitones, both oscillators |
| 2 | Osc 1 position | The whole table |
| 3 | Osc 1 width | 45 % |
| 4 | Osc 2 detune | 50 cents |
| 5 | Osc 2 level | 100 % |
| 6 | Filter cutoff | 5 octaves |
| 7 | Filter resonance | 100 % |
| 8 | Drive amount | 100 % |
| 9 | Delay mix | 100 % |
| 10 | Volume | 24 dB |

A host can automate the amounts. It cannot automate the destinations.

#### How an LFO is connected

- Drag an LFO tab to a knob. The knob gets the first free destination of
  that LFO, with an Amount of +50 %.
- A knob that an LFO moves has a ring that shows the range, and a small box
  with the number of the LFO.
- Drag the ring to change the Amount. A ring for a negative Amount is grey.
- Click the box to show its LFO in the panel. Double-click the box to remove
  the connection.
- The two destination fields in the LFO panel show the same connections. You
  can also select a destination there; a new one gets an Amount of +50 %.
- Pitch is one destination for both oscillators. A drop on either Tune knob
  makes it, and the Tune knob of Osc 1 shows it.
- An LFO with two destinations takes no third one. The pointer shows that
  the drop is not possible.

See [dragging an LFO](docs/screenshots/bassliner-drag.png) and [the destination list](docs/screenshots/bassliner-list.png). The [parameter map](#parameters-and-automation) lists every automation lane.

## How it works

### Signal path

```text
MIDI note --> sequencer --> pitch, gate, slide and accent
                               |
        Osc 1 --+              v
                +--> Filter --> Amp --> Drive --> Tone --+--> Width --> Delay --> Volume --> out
        Osc 2 --+       ^        ^                       |
                        |        |                       |
                  Filter env   Amp env                   |
                                 |                       |
        Sub ------------------> Amp ---------------------+

Pitch env --> Osc 1 and Osc 2
LFO 1, LFO 2, LFO 3 --> two destinations each
```

There is one voice. The oscillators, the filter, the amplifier and the drive
are mono. Width and the delay make the signal stereo.

### Limits

- The envelopes have no curve control: attack is linear, decay and release
  are exponential.
- The pitch bend range is 2 semitones.
- The wavetables are fixed: the plugin loads no wavetable files.
- The editor is 1240 by 934 units at 100 %.

### Repository layout

<details>
<summary>Signal processing, editor and source files</summary>

| Path | Content |
| --- | --- |
| `dsp/oscillator.h` | Saw, square and triangle. |
| `dsp/wavetable.h` | The tables, the sizes for high notes, and the reader. |
| `dsp/virus_tables.h` | The harmonics of the Virus tables. `tools/virus_tables.py` writes it. |
| `dsp/filter.h` | The ladder filter and the state-variable filter. |
| `dsp/envelope.h` | The envelope. |
| `dsp/drive.h` | The seven drive processes. |
| `dsp/delay.h` | The ping-pong delay. |
| `dsp/lfo.h` | The LFO and the list of destinations. |
| `plugin/Parameters.hpp` | The parameter list of this file. |
| `plugin/Pattern.hpp` | The steps and their text form. |
| `plugin/Presets.hpp` | The factory presets and the delay presets. |
| `plugin/BasslinerSequencer.hpp` | The timing of the steps, and the keys. |
| `plugin/BasslinerDSP.hpp` | The voice: the signal path of this file. |
| `plugin/BasslinerPlugin.cpp` | The DPF plugin. |
| `plugin/BasslinerShared.hpp` | What the plugin shows to the editor, and the state keys. |
| `plugin/BasslinerUIModel.hpp` | The geometry and the text of the editor. |
| `plugin/BasslinerUI.cpp` | The editor. |
| `plugin/ui/` | Drawing and pointer code that the editor shares with the other plugins. |
| `tests/` | One test program for each area. |
| `tools/` | `install.cmake`, `warnings.cmake`, `patch_dpf.py`, `screenshots.sh`. |
| `assets/ui/runtime/` | The fonts of the editor. |
| `docs/screenshots/` | Pictures of the editor, made by `just screenshots`. |

</details>

<details>
<summary>How the editor handles LFO assignment</summary>

The editor is one NanoVG canvas in one DGL widget, as in the other plugins.
DPF is at revision `4238e1c7`. DGL has no drag-and-drop between controls and
no control library that the editor uses: the editor gets pointer events and
draws everything itself. So the LFO drag is a state of the editor.

1. `onMouse` with a press on an LFO tab stores the tab and the position. It
   is a click until the pointer moves 4 units.
2. `onMotion` then starts the drag. The editor draws a small box with the
   LFO number at the pointer. It asks the layout model which knob is under
   the pointer, and outlines that knob.
3. The cursor shows the result: `Window::setCursor(kMouseCursorHand)` over a
   knob that can take the LFO, `kMouseCursorNotAllowed` when both
   destinations of the LFO are in use.
4. `onMouse` with a release over a knob sets two parameters: the destination
   and its amount. Each change is between `editParameter(index, true)` and
   `editParameter(index, false)`, so the host records it as one user action.
5. A release at another place ends the drag and changes nothing. Escape does
   the same.

The window keeps the pointer while a button is down, on all three systems, so
the drag does not break when the pointer leaves the window:

| System | Why the window keeps the pointer |
| --- | --- |
| macOS | AppKit sends the drag and the release to the view that got the press. |
| Windows | pugl calls `SetCapture` for the time that a button is down (`pugl-upstream/src/win.c`). |
| Linux (X11) | The X server gives the window the pointer for the time that a button is down. |

The connections are parameters. Nothing else stores them, so a host session,
a preset and an undo in the host keep them with no extra code.

The geometry and the hit tests go into `plugin/BasslinerUIModel.hpp`, as in
the other plugins. A test can then check without a window which knob a drop
lands on, and which destination it gets.

</details>

## Build

Install CMake 3.15 or newer, Ninja, a C++17 compiler, Python 3, Git and
[`just`](https://github.com/casey/just). The first CMake run downloads the
pinned DPF revision. On Windows, use MinGW-w64 and PowerShell. On Debian and
Ubuntu, install `pkg-config libx11-dev libxext-dev libxrandr-dev libxcursor-dev libgl1-mesa-dev libdbus-1-dev`.

```sh
just build
just test
```

The bundles go to `output/`. Run `just install` to copy them to the
[plugin folders](#install) or `just ui` to hear the pattern with A1 held.

<details>
<summary>Commands and validation</summary>

| Command | What it does |
| --- | --- |
| `just build` | Builds everything. The bundles go to `output/`. |
| `just test` | Builds and runs the tests. They need no window and no DPF. |
| `just warnings` | A strict compiler warning pass over the headers. |
| `just install` | Copies the bundles to the plugin folders of the current user. |
| `just ui` | Opens the standalone editor. It holds the key A1, so the pattern plays. |
| `just screenshots` | Writes a picture of every editor state to `docs/screenshots/`. |
| `just validate` | Validate LV2 on macOS and Linux. On macOS, also install and run `auval`. |
| `just validate-hosts` | `pluginval` and `clap-validator`, when they are installed. |

</details>

## References

[Parameters and automation](#parameters-and-automation) · [MIDI](#midi) · [Presets and state](#presets-and-state) · [DSP](#dsp) · [Sources](#sources)

### Parameters and automation

Each ID is a stable parameter index. The key is the LV2 symbol. A host can
automate **Position** and the LFO amounts. The wavetable selector and the six
LFO destinations are excluded from automation. The defaults match **Init**.

<details>
<summary>All 72 parameters</summary>

| ID | Parameter | Key | Range or values | Default | Automation |
| ---: | --- | --- | --- | --- | --- |
| 0 | Sequencer | `seq` | 0 = Off, 1 = On | 1 = On | Yes |
| 1 | Seq Rate | `seq_rate` | 0 = 1/4, 1 = 1/8, 2 = 1/8T, 3 = 1/16, 4 = 1/16T, 5 = 1/32 | 3 = 1/16 | Yes |
| 2 | Seq Steps | `seq_steps` | 1 to 16 | 16 | Yes |
| 3 | Seq Swing | `seq_swing` | 0 to 100 % | 0 | Yes |
| 4 | Seq Latch | `seq_latch` | 0 = Off, 1 = On | 0 = Off | Yes |
| 5 | Seq Restart | `seq_restart` | 0 = Bar, 1 = Note | 0 = Bar | Yes |
| 6 | Osc 1 Wave | `osc1_wave` | 0 = Saw, 1 = Square, 2 = Triangle, 3 = Table | 0 = Saw | Yes |
| 7 | Osc 1 Tune | `osc1_tune` | -24 to +24 st | 0 | Yes |
| 8 | Osc 1 Width | `osc1_width` | 5 to 95 % | 50 | Yes |
| 9 | Osc 1 Table | `osc1_table` | 0 to 23, see [The wavetables](#the-wavetables) | 0 = Classic | No |
| 10 | Osc 1 Position | `osc1_position` | 0 to 100 % | 0 | Yes |
| 11 | Osc 2 Wave | `osc2_wave` | 0 = Saw, 1 = Square, 2 = Triangle | 1 = Square | Yes |
| 12 | Osc 2 Tune | `osc2_tune` | -24 to +24 st | -12 | Yes |
| 13 | Osc 2 Detune | `osc2_detune` | -50 to +50 ct | 0 | Yes |
| 14 | Osc 2 Level | `osc2_level` | 0 to 100 % | 0 | Yes |
| 15 | Filter Type | `filter_type` | 0 = Low-pass 24 dB, 1 = Low-pass 12 dB, 2 = Band-pass 12 dB, 3 = High-pass 12 dB | 0 = Low-pass 24 dB | Yes |
| 16 | Filter Cutoff | `filter_cutoff` | 20 to 20000 Hz, logarithmic | 20000 | Yes |
| 17 | Filter Resonance | `filter_resonance` | 0 to 100 % | 0 | Yes |
| 18 | Filter Env Amount | `filter_env` | -100 to +100 % | 0 | Yes |
| 19 | Filter Key Follow | `filter_key` | 0 to 100 % | 100 | Yes |
| 20 | Amp Attack | `amp_attack` | 0.5 to 5000 ms, logarithmic | 0.5 | Yes |
| 21 | Amp Decay | `amp_decay` | 1 to 5000 ms, logarithmic | 240 | Yes |
| 22 | Amp Sustain | `amp_sustain` | 0 to 100 % | 100 | Yes |
| 23 | Amp Release | `amp_release` | 1 to 5000 ms, logarithmic | 60 | Yes |
| 24 | Filter Attack | `filter_attack` | 0.5 to 5000 ms, logarithmic | 0.5 | Yes |
| 25 | Filter Decay | `filter_decay` | 1 to 5000 ms, logarithmic | 180 | Yes |
| 26 | Filter Sustain | `filter_sustain` | 0 to 100 % | 0 | Yes |
| 27 | Filter Release | `filter_release` | 1 to 5000 ms, logarithmic | 90 | Yes |
| 28 | Drive Type | `drive_type` | 0 to 7, see [Drive](#drive) | 0 = Off | Yes |
| 29 | Drive Amount | `drive_amount` | 0 to 100 % | 0 | Yes |
| 30 | Drive Mix | `drive_mix` | 0 to 100 % | 100 | Yes |
| 31 | Delay Time | `delay_time` | 0 = 1/32, 1 = 1/16T, 2 = 1/16, 3 = 1/8T, 4 = 1/8, 5 = 3/16, 6 = 1/4T, 7 = 1/4, 8 = 3/8 | 5 = 3/16 | Yes |
| 32 | Delay Feedback | `delay_feedback` | 0 to 90 % | 0 | Yes |
| 33 | Delay Low Cut | `delay_low_cut` | 20 to 2000 Hz, logarithmic | 250 | Yes |
| 34 | Delay Mix | `delay_mix` | 0 to 100 % | 0 | Yes |
| 35 | Volume | `volume` | -60 to +6 dB | -6 | Yes |
| 36 | LFO 1 Shape | `lfo1_shape` | 0 = Sine, 1 = Triangle, 2 = Saw down, 3 = Saw up, 4 = Square, 5 = Random | 0 = Sine | Yes |
| 37 | LFO 1 Rate | `lfo1_rate` | 0 = 4 bars, 1 = 2 bars, 2 = 1 bar, 3 = 1/2, 4 = 1/4, 5 = 1/4T, 6 = 1/8, 7 = 1/8T, 8 = 1/16, 9 = 1/16T, 10 = 1/32 | 6 = 1/8 | Yes |
| 38 | LFO 1 Phase | `lfo1_phase` | 0 to 360 degrees | 0 | Yes |
| 39 | LFO 1 Fade | `lfo1_fade` | 0 to 2000 ms | 0 | Yes |
| 40 | LFO 1 Restart | `lfo1_restart` | 0 = Free, 1 = Each note, 2 = Each step | 0 = Free | Yes |
| 41 | LFO 1 Destination 1 | `lfo1_dest1` | 0 to 10, see [Destinations](#destinations) | 0 = None | No |
| 42 | LFO 1 Amount 1 | `lfo1_amount1` | -100 to +100 % | 0 | Yes |
| 43 | LFO 1 Destination 2 | `lfo1_dest2` | 0 to 10 | 0 = None | No |
| 44 | LFO 1 Amount 2 | `lfo1_amount2` | -100 to +100 % | 0 | Yes |
| 45 | LFO 2 Shape | `lfo2_shape` | As LFO 1 | 0 = Sine | Yes |
| 46 | LFO 2 Rate | `lfo2_rate` | As LFO 1 | 6 = 1/8 | Yes |
| 47 | LFO 2 Phase | `lfo2_phase` | 0 to 360 degrees | 0 | Yes |
| 48 | LFO 2 Fade | `lfo2_fade` | 0 to 2000 ms | 0 | Yes |
| 49 | LFO 2 Restart | `lfo2_restart` | As LFO 1 | 0 = Free | Yes |
| 50 | LFO 2 Destination 1 | `lfo2_dest1` | 0 to 10 | 0 = None | No |
| 51 | LFO 2 Amount 1 | `lfo2_amount1` | -100 to +100 % | 0 | Yes |
| 52 | LFO 2 Destination 2 | `lfo2_dest2` | 0 to 10 | 0 = None | No |
| 53 | LFO 2 Amount 2 | `lfo2_amount2` | -100 to +100 % | 0 | Yes |
| 54 | LFO 3 Shape | `lfo3_shape` | As LFO 1 | 0 = Sine | Yes |
| 55 | LFO 3 Rate | `lfo3_rate` | As LFO 1 | 6 = 1/8 | Yes |
| 56 | LFO 3 Phase | `lfo3_phase` | 0 to 360 degrees | 0 | Yes |
| 57 | LFO 3 Fade | `lfo3_fade` | 0 to 2000 ms | 0 | Yes |
| 58 | LFO 3 Restart | `lfo3_restart` | As LFO 1 | 0 = Free | Yes |
| 59 | LFO 3 Destination 1 | `lfo3_dest1` | 0 to 10 | 0 = None | No |
| 60 | LFO 3 Amount 1 | `lfo3_amount1` | -100 to +100 % | 0 | Yes |
| 61 | LFO 3 Destination 2 | `lfo3_dest2` | 0 to 10 | 0 = None | No |
| 62 | LFO 3 Amount 2 | `lfo3_amount2` | -100 to +100 % | 0 | Yes |
| 63 | Sub Wave | `sub_wave` | 0 = Sine, 1 = Triangle, 2 = Square | 0 = Sine | Yes |
| 64 | Sub Octave | `sub_octave` | 0 = 0, 1 = -1, 2 = -2 octaves | 1 = -1 | Yes |
| 65 | Sub Level | `sub_level` | 0 to 100 % | 0 | Yes |
| 66 | Pitch Env Amount | `pitch_env_amount` | -24 to +24 st | 0 | Yes |
| 67 | Pitch Env Decay | `pitch_env_decay` | 1 to 1000 ms, logarithmic | 40 | Yes |
| 68 | Drive Tone | `drive_tone` | 200 to 20000 Hz, logarithmic | 20000 | Yes |
| 69 | Width | `width` | 0 to 100 % | 0 | Yes |
| 70 | Slide Time | `slide_time` | 5 to 1000 ms, logarithmic | 150 | Yes |
| 71 | Accent | `accent` | 0 to 100 % | 50 | Yes |

</details>

### MIDI

| Message | Effect |
| --- | --- |
| Note on | Sets the pitch of the pattern and starts the sequencer. |
| Note off | Stops the sequencer when no key is held, unless Latch is on. |
| Pitch bend | Moves the pitch by up to 2 semitones. |
| All notes off | Stops the sequencer and the note. |

The plugin reads notes on all channels. Other messages have no effect.

### Presets and state

A preset loads the sound and all 16 steps. Try keys from E1 to A1 (41–55 Hz).
The session stores the pattern and editor size alongside the parameters.

<details>
<summary>All 27 factory presets</summary>

| No. | Preset | Pattern | Sound |
| --- | --- | --- | --- |
| 0 | Init | A note on every step | One saw, filter open. |
| 1 | Offbeat classic | A note on the second eighth of each beat | Saw and square an octave apart, short filter envelope. |
| 2 | Rolling midbass | Three sixteenths after each beat | Two saws, Rectify, Midbass slap delay. |
| 3 | Triplet bass | Triplets, with a rest on the beat | Square, Low-pass 24 dB with resonance. |
| 4 | Gallop | An eighth and two sixteenths | Saw, Hard drive. |
| 5 | Octave jumper | Sixteenths that jump an octave | Saw and square, Trance 3/16 delay. |
| 6 | Growl | Three sixteenths after each beat | Throaty table with a triangle an octave down, Hard drive. LFO 1 goes through the table in each step, LFO 2 moves Cutoff. |
| 7 | Sub and click | A note on the second eighth of each beat | Triangle, very short filter envelope. |
| 8 | Rolling octave | Three sixteenths after each beat, two of them an octave up | Two saws, Light drive. |
| 9 | Offbeat lift | Two offbeat notes, then three sixteenths that go up an octave | Saw and square, Offbeat 1/4 delay. |
| 10 | Skip roll | Two offbeat notes, two sixteenths and a rest | Narrow square, Low-pass 12 dB, Midbass slap delay. |
| 11 | Acid seventh | Sixteenths with a low octave, a minor seventh and a fifth | Saw, high resonance, Soft drive, Trance 3/16 delay. |
| 12 | Minor climb | A minor chord that goes up into the next octave | Saw and square, Low-pass 12 dB, Trance 3/16 delay. |
| 13 | Wide arp | A line of one bar over two octaves, in a minor key | Classic table, LFO 1 on Cutoff, Wide 1/8 delay. |
| 14 | Low drop | Two low notes, then the key, with a rest at the end of each half bar | Square with a triangle an octave down, Hard drive. |
| 15 | Top hop | Two sixteenths, a rest and a sixteenth, with notes an octave up | Two saws an octave apart, Digital drive, Triplet delay. |
| 16 | Ramp roll | Sixteenths that get longer and louder through each beat | Two saws, sub, Soft drive. |
| 17 | Dotted push | A note on every third sixteenth, then two short notes an octave up; 12 steps | Square and saw, sub, Wide 1/8 delay. |
| 18 | Three three two | Three, three and two sixteenths, two times; the last note has a slide into it | Two saws, Low-pass 12 dB, sub, Light drive, Midbass slap delay. |
| 19 | Octave weave | Sixteenths: the key, an octave down, an octave up, the key; the low note slides up | Resonant table, sub, LFO 1 on Position, Width, Trance 3/16 delay. |
| 20 | Phrygian line | Sixteenths with a minor second and a high minor third | Narrow square and saw, resonance, sub, Hard drive, Offbeat 1/4 delay. |
| 21 | Rolling line | Sixteenths around the key: a tone down, an octave down, the key, a tone up | Two saws, sub, Soft drive, Width. |
| 22 | Third drop | Three sixteenths after each beat, with a minor third down | Finger Bass table, sub, Light drive, Width. |
| 23 | Fourth hit | Sixteenths with a fourth on step 6 and a high fourth on step 12; 12 steps | Square and saw, sub, Trance 3/16 delay. |
| 24 | Low and high | The key an octave down on every other sixteenth, and a line above it | Two saws an octave apart, Low-pass 12 dB, sub, Width, Trance 3/16 delay. |
| 25 | Five roll | The key, a minor seventh that slides to a minor third; 5 steps | FM Grit table and a saw, sub, Width, Wide 1/8 delay. |
| 26 | Minor acid | A line of one bar in a minor key; four slides | Saw, high resonance, Hard drive, strong accents, Offbeat 1/4 delay. |

Presets 8 to 15 have patterns after the Trance bank of HY-SeqCollection2
by HY-Plugins, with changes.

Presets 16 to 20 have patterns after the factory bank of HY-SEQ32 by
HY-Plugins, with changes. A rise of the velocity there is an accent here.

Presets 21 to 26 have patterns after the Aequor Sound basses and the Acid
bank of HY-SeqCollection2, with changes. The notes are moved so that the
main note of the line is the held key.

</details>

<details>
<summary>All eight delay presets</summary>

A delay preset sets the four controls. It is not a parameter: the editor
shows the name of the preset whose values are set, and "Custom" for other
values.

| Preset | Time | Feedback | Low cut | Mix | Use |
| --- | --- | --- | --- | --- | --- |
| Off | 1/8 | 0 % | 250 Hz | 0 % | No delay. |
| Trance 3/16 | 3/16 | 38 % | 300 Hz | 18 % | The classic dotted delay. |
| Wide 1/8 | 1/8 | 30 % | 300 Hz | 15 % | Even repeats, left and right. |
| Offbeat 1/4 | 1/4 | 45 % | 400 Hz | 20 % | Long repeats for a slow pattern. |
| Triplet | 1/8T | 35 % | 300 Hz | 16 % | For a triplet pattern. |
| Midbass slap | 1/16 | 12 % | 600 Hz | 14 % | One short repeat that makes a midbass wider. |
| Midbass room | 1/32 | 25 % | 800 Hz | 10 % | A very short delay, close to a small room. |
| Dub 3/8 | 3/8 | 55 % | 500 Hz | 22 % | Long and dense. |

</details>

#### State

The state holds what is not a parameter.

| Key | Content |
| --- | --- |
| `ui_scale` | The editor size in percent: 100, 150 or 200. |
| `pattern` | The 16 steps as text. For each step: `0` for a rest or `1` for a note, the offset plus 12 as two digits, the octave plus 2 as one digit, the gate in percent as three digits, and one digit for the marks: 1 for Slide plus 2 for Accent. Text without the last digit, as version 0.1.0 wrote it, also loads. |

### DSP

The sub oscillator bypasses the filter and drive. The signal stays mono until
the width stage. Adding the side signal on the left and subtracting it on
the right preserves the mono sum.

<details>
<summary>Oscillator and wavetable processing</summary>

Saw and square use PolyBLEP to reduce aliasing at waveform discontinuities.
The triangle uses no correction. Bassliner stores each wavetable frame at
nine harmonic resolutions and selects one according to pitch. Higher notes
use fewer harmonics.

</details>

<details>
<summary>Drive equations and gain compensation</summary>

The processes follow the Distortion of the Access Virus, as documented in
[Pathogen FX](https://github.com/HelgeSverre/pathogen-fx). Bassliner uses the
laws that are formulas. It does not use the four curve tables from the Virus
ROM: Light, Soft and Hard are new curves with the same idea.

How Amount works for each process, with Amount as a number `a` from 0 to 1:

| Type | Law |
| --- | --- |
| Light, Soft, Hard | `drive` goes from 1 to 8 on an exponential scale. `y = shape(drive * x) * level`. `level` goes down while `drive` goes up, so the loudness stays about the same. |
| Digital | `gain` goes from 1 to 60 on an exponential scale. `y = clamp(gain * x, -1, 1) * level`. |
| Rectify | The gain of the positive half goes from +2 at `a = 0`, through +1 at 0.25 and 0 at 0.5, to -2 at 1. The negative half keeps its gain. At 0.5 only the negative half is left; at 1 the wave is folded to one side and is an octave higher. A high-pass filter at 20 Hz removes the DC. |
| Bits | The step size goes from 1/256 of full scale to 1/4 of full scale on an exponential scale: from 256 levels to 4 levels. |
| Rate | The signal is sampled again at a rate from 48 kHz down to 400 Hz on an exponential scale. The rate is in Hz, so the sound is the same at every host sample rate. |

At Amount 0, Light, Soft, Hard and Digital change the signal very little.
Rectify at 0 already doubles the positive half; that is how the Virus does
it, and it is the reason to use Rectify at a low Amount.

</details>

<details>
<summary>Ping-pong delay and feedback filters</summary>

```
in --+--> [ high-pass, low-pass ] --> [ delay L ] --+--> left
     ^                                              |
     |                                              v
     +------------- feedback <------------- [ delay R ] --> right
```

Both delays have the same length, which is Time. In front of the left delay
are a high-pass filter at Low cut and a low-pass filter at 8 kHz. So every
repeat, also the first one, has lost its low end and does not fight with the
bass itself. The path from the right delay back has the Feedback gain.

</details>

### Sources

| Source | What it documents |
| --- | --- |
| [Wavetable generator](dsp/wavetable.h) and [Virus TI frame data](dsp/virus_tables.h) | Formula tables, frame counts and oscillator interpolation. |
| [Pathogen FX distortion](https://github.com/HelgeSverre/pathogen-fx/blob/main/docs/dsp/distortion.md) | The Access Virus drive processes that informed Bassliner’s drive stage. |
| [Programs](plugin/Presets.hpp) and [pattern encoding](plugin/Pattern.hpp) | Factory settings and patterns adapted from HY-SeqCollection2, HY-SEQ32 and Aequor Sound. |
| [Parameter definitions](plugin/Parameters.hpp) | Host symbols, defaults, ranges and automation support. |
| [Editor design](https://claude.ai/artifact/JNUfay5on1C5XQpjb7PsAj) | Original editor design study. |

## Licence and credits

Bassliner uses the [MIT licence](LICENSE). [DPF](https://github.com/DISTRHO/DPF)
uses the ISC licence. [Schibsted Grotesk](assets/ui/ui-font-OFL.txt) and
[JetBrains Mono](assets/ui/ui-mono-OFL.txt) use the SIL Open Font License.
