# QC-33 for M-VAVE FM-1

QC-33 runs on the FM-1 as an eight-track sequencer. Each track has 16 patterns of up to 64 steps. A pattern can play a sample or use one of 42 real-time synthesis engines. Sample patterns support slice markers, pitch, reverse and stutter. USB MIDI and TRS MIDI can play the selected instrument. PLAY from SONG runs the arrangement.

The audio engine supports up to 32 simultaneous voices. Sample playback can use all 32, and heavier engines use more of the shared audio budget. Under load the engine drops release tails first. The instrument mix has 2 dB of extra headroom before the master limiter. The FM-1 renders audio one block ahead (about 2.9 ms) to absorb short processing spikes.

[Read the screen-by-screen manual](docs/manual.md) for a first loop and the controls for each screen.

## Screen gallery

| Track grid | Arrangement | Track mixer |
| --- | --- | --- |
| ![Playing and queued patterns on the track grid](docs/card.png) | ![Song clips across eight tracks](docs/screens/arrangement.png) | ![Track mixer open beside the pattern columns](docs/screens/mixer.png) |

| Notes | Piano | Synth parameters |
| --- | --- | --- |
| ![Chord entry and step lengths](docs/screens/notes.png) | ![Live piano with a held chord](docs/screens/piano.png) | ![FM operator controls](docs/screens/synth-params.png) |

| Step FX | Step FX parameters | Mixer effects |
| --- | --- | --- |
| ![Available and applied effects for one step](docs/screens/step-fx.png) | ![Stutter repeat, pitch, and length knobs](docs/screens/step-fx-params.png) | ![Reverb controls in the track mixer](docs/screens/mixer-fx.png) |

| Presets | Sampler | Projects |
| --- | --- | --- |
| ![Factory preset browser](docs/screens/presets.png) | ![Sampler waveform and step range](docs/screens/sampler.png) | ![Project save and load menu](docs/screens/projects.png) |

## Sound engines

| Group | Sources |
| --- | --- |
| Sample | Sample |
| FM | FM 2-Op, FM Stack, FM Twin, FM Feedback, FM Bell, FM Brass, FM 6-Op, FM Fold |
| Pitched | Analog, PWM, Dual Saw, Osc Sync, Morph, Phase Dist, Ring Mod, Wavefold, Wavetable, Additive, Organ, Pluck, Modal, Formant, Noise, Supersaw, Pulse Stack, Bowed String, Reed Pipe, Grain Cloud, VOSIM, Chip, Chaos PM, Wave Terrain, Electric Tines |
| Drums | Kick, Snare, Hat, Clap, Rim, Tom, Cowbell, Shaker, Cymbal |

From HOME, press ENV to open Sound. Turn ALGO to browse sources, or hold GLO while turning ALGO to jump between groups. K1 and K4 adjust the selected engine’s shape and tone controls. K3 sets release or drum decay. The physical keys audition notes. The original FM sound is the FM 2-Op source, and existing project source IDs are preserved.

PARAMS labels each engine's sound controls by what they change. Kick has Pitch drop, Click, Decay, Sweep time and Body drive. Morph has Pulse width, Wave morph, Release and Sub level. Wavetable has Table mix, Table position, Release, Scan depth, Scan time and Phase offset. With volume and pan, those engines have seven, six and eight controls respectively. FM engines also expose their operator and envelope controls.

## Build

From the QC-33 repository root on Linux x86-64:

```sh
tools/fetch-base.sh
base/tools/setup_toolchain.sh --only jieli,ac79-sdk
python3 base/tools/build.py app
```

Python 3 with Pillow is needed by the base's font builder. The firmware package is `app/build/blacklang.fwsc`.

`tools/fetch-base.sh` prepares the pinned base with QC-33’s indexed display renderer. The same source builds for the browser with Emscripten:

```sh
FM1B_EMU="resample midi port" python3 base/tools/build.py app --web
```

The browser firmware is `app/build/emu/app.wasm`.

## Virtual FM-1

Run the compiled package in the [Virtual FM-1 emulator](https://github.com/joakimeriksson/fm1-emu/releases/tag/v0.5.1) on Linux x86-64:

```sh
tools/fetch-emulator.sh
tools/play-emulator.sh
```

The launcher keeps project saves in `emulator/blacklang-virtual-flash.bin` and uses the emulator's screen, keys, and audio. It loads rebuilt firmware into the virtual device and carries over projects and samples. Start with `--bench 750` to initialize a flash image from the package in a headless session. The device build uses the [pinned fm1-base checkout](https://github.com/charlesvestal/fm1-base/tree/0a31f39f6cf4d263e34debda6ebf03375c799ffb) and its felucca-bsp submodule.

## Panel

| Control | What it does |
| --- | --- |
| HOME | Track columns and pattern cards. OCT+ moves up one pattern and OCT− moves down one pattern in the current track. Each list scrolls as you reach the edge. The first 12 white keys highlight a visible card, top to bottom in each column from left to right. SELECT moves between track columns. |
| SELECT / PRESET | Move the highlight across tracks or pattern slots. Browsing does not change which pattern plays. |
| SEL | Opens PARAMS from Notes, Step FX, or HOME. Turn SELECT to scroll through the full parameter list, with up to 32 controls on FM 6-Op. K1 edits the highlighted parameter and K2–K4 edit the next three. PRESET jumps between sections. At the top of the list, SEL opens or confirms the Engine or Sample dropdown, and GLO+SEL cancels it. GLO plus a knob resets its assigned value. The native Virtual FM-1 labels SEL as SCL. |
| ALGO | Assigns a sound to the selected step in Notes. New notes on empty steps use the last sound you picked in that pattern. Use PARAMS to change the pattern’s default sound. |
| ENV / EDIT | ENV opens Notes and switches between the grid and the live piano keyboard. Piano turns recording off. EDIT clears the selected step in the Notes grid. SELECT moves the cursor one step at a time, scrolling by a row as needed. K1 sets up to 64 steps. GLO+K1 changes Sync, the number of steps played per bar. Sync 0 fits the full pattern into a bar. GLO plus a white key toggles the corresponding visible step. |
| Notes / REC | ALGO picks the selected step’s sound. For a step using the pattern sound, K3 sets release or drum decay, K4 sets tone or the sample slot, and GLO+K4 sets synth shape. Press REC and play one note or hold up to five notes together. Hold capture starts off in new projects. Hold GLO and press REC in Notes to toggle it. With capture on, REC shows the hold bar growing and records its length on release. With capture off, the step keeps its existing hold, which defaults to one step. The project saves this setting. While stopped, releasing all keys advances one step. During playback, the first key starts recording at the playhead. K2 adjusts hold in fractions of a step, GLO+K2 moves by whole steps, and GLO+K3 fine-tunes the hold. The grid shows partial and multi-step holds. The project holds up to 192 chord steps. |
| FX | Opens the effect list. A white key picks a step. Turn SELECT to scroll Available and press ARP to add the highlighted effect. An effect moves to Applied until you remove it. Synth Mod stays available until all four slots are used. Press FX again to open the applied effect editor. SELECT moves through parameters. K1 edits the highlighted parameter and K2–K4 edit the next three. PRESET switches applied effects. Use the Length dial to set how many steps the effect covers. In the list, PRESET scrolls Applied and K2 sets velocity. GLO+K2 transposes the step or chord. EDIT removes the selected applied effect, and SEL opens synth PARAMS. On a sample pattern, GLO+ENV toggles sample fades, where SELECT scrolls between fade in and fade out. |
| LFO | Opens Sampler. Turn SELECT to move between steps. Press EDIT for that step's range. Turn ALGO to choose a sample, K1 to set its start, and K2 to set its end. PLAY auditions the range, ARP enables the step, and GLO+ARP clears the step's range. Press EDIT again to return to marker editing. REC opens the recorder. GLO+LFO switches the white keys between step selection and slice audition in the marker view. |
| GLO from HOME | Replaces the selected track's pattern column with its mixer strip. The other tracks keep their pattern lists. Press a white key in another column to move the mixer there, or press GLO again to close it. K1 pans and K2 sets volume. Turn SELECT to browse effects. Turn PRESET to select an empty insert, then press ARP to add the highlighted effect there. GLO+ARP replaces the selected occupied insert. EDIT removes the selected insert. FX opens its parameters or returns to the strip. In the editor, turn SELECT to assign the highlighted parameter to K1 and the next three rows to K2–K4. SEL toggles bypass. |
| SEQ | Song arrangement. Turn SELECT to choose the track and PRESET to choose the pattern shown next to Place. The white keys map to the displayed bars from left to right. A key places that pattern, replaces a different pattern starting there, or removes the same pattern. Hold GLO with a white key to remove a clip under that bar. K3 sets clip length in beats. OCT− / OCT+ page through the song. |
| PLAY | From HOME, PLAY starts the highlighted pattern or queues it for the next bar during playback. Press PLAY on a running pattern to queue it off, or press PLAY on a queued pattern before the bar to cancel. Hold HOME and press PLAY to stop all tracks. From the pattern editor or SONG, PLAY starts and stops the open pattern or arrangement. Returning to HOME keeps playback running. |
| Copy pattern | On Home, hold HOME and press ARP. The pattern is copied to the next empty slot on its track, wrapping to the top if necessary. A slot with edits, an arrangement clip, or a playback assignment is skipped. The copy is selected, and playback continues from the original slot. |
| Delete pattern | Highlight a stopped pattern on HOME. Hold HOME and press EDIT twice to delete it and its arrangement clips. If the pattern is playing, HOME+PLAY stops playback. Press SAVE to keep the deletion after reboot. |
| SAVE / Projects | Stop playback, then press SAVE to store the current project. Hold HOME and press SAVE to open Projects. Turn SELECT and press SEL to save, reload the last save, or start a blank project. Starting a blank project leaves the saved project in flash until you press SAVE. Startup opens the last saved project or starts blank when there is no save. |

**Step FX values.** Cutoff stops the track's voice. Slide sets glide time relative to the next active step (64 is its full distance). Stutter sets repeats per step and pitch speed (32 is normal). Nudge introduces up to 91 ms of delay. Its colored fill starts farther right in the step pad as the delay increases. Slice uses a zero-based marker, with a switch to end at the next marker. Reverse plays backward and can use the same markers. ADSR exposes attack and release, Filter exposes cutoff, and EQ has low and high gain (64 is neutral). Each step can hold one of each available effect, with space for 160 additional effects across the project beyond the first effect on each step.

The knob labels below assume SELECT is on the first parameter.

In Notes, all held notes or drum keys show their names with REC off. The last played key stays visible briefly after release. With REC on, a new pitch adds to the selected step and an existing pitch is removed. When stopped, releasing all keys advances to the next step. Turn SELECT back to edit the previous step.

**Synth Mod** sets one synth parameter for notes or chords triggered on that step. K1 selects the target and K2 sets its step value. Add up to four Synth Mods on a step to change different parameters. The base synth patch stays the same.

**Step FX length** defaults to one step. Increasing it carries the effect across following steps, counting empty steps too. A newer instance of the same effect takes over. Lengths and Synth Mods use the same sparse storage as additional step effects.

**FX on held notes.** Extend the note with K2 in Notes, then open FX and select a later cell under its hold bar. The cell can stay empty. GLO+K2 sets a pitch offset there. Filter, EQ, pan, crush, arpeggio, volume slide, pitch envelope, cutoff, and live synth parameter changes also affect the held voice there. Pitch and effect settings carry through the rest of the hold until you change them again. Effects such as Ratchet and Nudge still apply at note starts.

**Instruments per step.** In FX, select a step and turn ALGO. The step uses that instrument and its chord stays together. GLO+ALGO jumps through source groups, or chooses a sample slot when the step uses Sample. GLO+EDIT returns the step to the pattern instrument. Notes and Params still set the pattern instrument used by steps without an assignment. A different engine starts with its default patch and can be shaped with Synth Mod. Step instrument assignments share the project's 160 sparse records with extra step FX. Saves with assignments require the firmware version that supports them.

## Presets

Hold **GLO** and press **SEL** from **Params** to browse sounds for the pattern. Use the same shortcut from **Step FX** to browse sounds for the selected step.

- Turn **SELECT** to browse and play the physical keys or MIDI to audition. **ARP** switches between the 18 factory sounds and 16 user slots. Press **SEL** to load the highlighted sound or **EDIT** to close the browser.
- Press **SAVE** in the browser to store the current pattern or step sound. Turn **PRESET** to choose a slot, **SELECT** to move the name cursor, and **ALGO** to change a character. Press **SEL** to save and press it again to confirm replacing an occupied slot.
- A step keeps the sound settings it was assigned, including its engine and synth parameters. You can reuse or overwrite user slots across projects. Sample presets refer to the audio in their sample-bank slots.

## Drum kits

New projects start with **Studio Kit** on the Drums track. Studio, CR-78, Club, Linn, Rhythm King, and 505 kits are available under ALGO or in the Params source picker. The kits use individual drum one-shots built into the firmware. The existing single-drum sources still load in saved patterns. [Sample credits](app/assets/DRUM_SAMPLES.md)

Play or record a kit through the same keyboard used for synths. The recurring roles are C for kick, D for snare, F♯ for closed hat, and A♯ for open or metal hat. Other keys play each kit's percussion. Tap a key, then use OCT− or OCT+ to tune subsequent hits from that key. Each kit remembers the keys you retuned during the session, and recorded hits keep their pitches when you save the project. Hold multiple keys during REC to stack hits on one step.

Analog includes a resonant two-pole filter, a filter envelope and a sub oscillator. Wavetable scans five harmonic spectra and uses band-limited versions as pitch rises. Osc Sync runs its reset at twice the output rate.

Electric Tines responds to playing velocity with more hammer and bell harmonics on harder strikes. Params has Pickup drive, Bell mix, and Tine sustain. Organ adds Sub drawbar, Percussion, and Key click. Modal gives each resonant mode its own decay and exposes Material, Strike position, and Exciter. These controls can also be modulated in Step FX.

Supersaw mixes a centered saw with six detuned oscillators. Params has Stereo width, Stack mix, and Pitch drift. Pulse Stack adds two pulse oscillators with opposing pulse-width modulation and an octave-down triangle. Params has PWM rate, PWM depth, and Sub level. Both engines' new controls are available in Step FX.

Pluck models the excitation at the pick position, energy loss along the string, and body resonance. On Grain Cloud, select the source in Params to switch between wavetables and a sample bank slot. Record a take in Slice to use your own audio. Grain size, density, position, and scatter control how it is played. An empty sample slot falls back to wavetables. Bowed String and Reed Pipe use note velocity to change bow force and breath pressure.

FM engines have independent attack and decay times for every operator, in the Operator envelopes section of Params. An Instant attack starts at full amplitude and Hold keeps the operator at full amplitude after attack. The shared amp envelope still controls the note's final output. Step FX can set an operator's envelope times at note onset.

- **Chance** uses K1 for trigger probability. **Loop Condition** uses K1 for the number of pattern passes and K2 for the pass that plays the step. Both conditions must pass when they are combined.
- **Ratchet** uses K1 for 2–8 hits, K2 for velocity taper, and K4 for even, tightening, or widening spacing.
- **Pitch Envelope** uses K1 for a starting offset of ±24 semitones and K2 for the settling time as a fraction of the step.
- **Synth Ramp** uses K1 for a continuously adjustable synth parameter, K2 for its end value, and K4 for the ramp duration in steps. The ramp runs while the note sounds and can start at a Synth Mod value.
- **Early Nudge** uses K1 to lead the grid by up to half a step, rounded to the sequencer clock. A step at the moment playback starts or changes patterns plays on the grid.

Pitch transposes the step by up to two octaves. Gate controls how long the note sounds within the step. Pan sets stereo position. Crush reduces resolution and can hold each output sample. Arpeggio cycles the played note and two semitone offsets. Volume Slide raises or lowers the level over the step.

**Mixer inserts.** The mixer includes the desktop QC-33's Delay, Reverb, Compressor, Equalizer, Saturation, Overdrive, Chorus, Flanger, Bitcrush and Filter. Bitcrush sets bit depth, sample hold and wet mix. Filter sets cutoff, resonance and low-pass, high-pass or band-pass mode. Additional inserts are Tremolo, Auto Pan and Stereo Width.

## Import a BlackLang project

Close the virtual FM-1 after its first run. Importing replaces the project's saved data and sample bank in the virtual flash. Convert a desktop BlackLang JSON project and its referenced audio, then open the virtual FM-1 again:

```sh
python3 tools/project.py MyProject.json /tmp/blacklang-import --sample-dir /path/to/samples --virtual
tools/play-emulator.sh
```

The converter also writes `project.bl1` and `samples.blk` for the fm1-base companion file service. Two short factory samples are available before a custom bank is installed.

The FM-1 keeps one saved project internally. To archive projects on a computer over USB MIDI, use the companion tool from the repository root. Save on the device before exporting. If a project uses custom samples, archive its sample bank alongside it.

```sh
python3 base/tools/fm1_companion.py get project.bl1 MyProject.bl1
python3 base/tools/fm1_companion.py put MyProject.bl1 project.bl1
```

Existing four-pattern saves load into slots 1–4 of each track. The next SAVE writes the expanded project format.

The converter preserves track and pattern names, track layout, active steps, pitch, velocity, sync, sample markers, and arrangement clips. When a project has a chain and an empty arrangement, the converter places the chain on the song timeline. Use `--source 'Pattern name=fm'` to make a sample pattern use a synth, and `--bpm` to set the session tempo explicitly.

The sample bank holds up to eight distinct samples. At 22.05 kHz mono, there is room for about 2.88 seconds of 16-bit PCM or 5.75 seconds with `--sample-format mulaw`. The converter reads integer PCM WAV on its own. Other formats use `ffmpeg` and `ffprobe` when available. It reports over-capacity projects and missing audio. The mixer supports four effects per track using compact FM-1 implementations. The importer translates desktop mixer controls to their closest device settings. The hardware stores up to 64 clips and 16 slice markers per pattern. The song editor places clips at bar starts, and imported clips can start between bars.

## Record samples on the FM-1

1. Stop playback. Press LFO to open Sampler, then press REC to open the recorder.
2. Choose **FM-1 audio** to record the instrument on the current pattern. Press REC and play the keys. For external audio, turn SELECT to **USB audio** and send audio from a computer to the BlackLang FM-1 USB output device. The browser emulator supports FM-1 audio recording.
3. Press REC to finish or HOME to cancel. The recorder stops automatically after up to two seconds of mono audio, depending on free bank space. Each take goes into a free sample slot.
4. Press PLAY to audition the take. Choose a step with PRESET or a white key and press SEL to put the take on that step. ARP uses the take as the whole pattern's sound. SAVE keeps the step assignments and ranges.

The sampler shares an eight-slot sample bank. A fresh bank has six free slots alongside two factory sounds. The default compressed bank holds about 5.75 seconds of audio in total, and each live take can be up to two seconds. Short takes leave room for more recordings.

Each step can use its own range of the same sample. Ranges share project space with extra step effects and instrument assignments. Projects with saved ranges require a QC-33 build that supports them.

Sampler shows the waveform of the latest hit in the current pattern. It follows the sound triggered by the step, including synths, drums, and samples. Hold GLO and press PLAY to hear and see the selected step while stopped. The sample range editor keeps the full source waveform visible for trimming.

## Verify

```sh
python3 base/tools/build.py app --host
app/build/host/blacklang_host tests/panel.txt app/build/host
app/build/host/blacklang_host tests/sources.txt app/build/host
app/build/host/blacklang_host tests/sample_capture.txt app/build/host
app/build/host/blacklang_host tests/presets.txt app/build/host
app/build/host/blacklang_host tests/note_toggle.txt app/build/host
python3 tests/import_project.py
python3 tests/engines.py
python3 tests/virtual_firmware.py
```

The tests exercise panel sequencing, chord entry, save/reboot, sample slices, sound sources, song playback, mixer inserts, and companion file transfers. The virtual firmware test boots the compiled package and checks audio, flash persistence, and playback of an imported sample and FM synth.

## License

QC-33 source code is available under the [Mozilla Public License 2.0](LICENSE). See the [sample credits](app/assets/DRUM_SAMPLES.md) for the terms listed for the drum recordings.
