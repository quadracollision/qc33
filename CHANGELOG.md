# Changelog

## v0.1.5

- Hide the sound knobs in Notes and point to Step FX for per-step sound edits. Drum-kit Decay, Color, and Punch are available through Synth Mod.
- Copy the selected pattern to the next empty slot on its track with HOME+ARP. The copy includes chords, step effects, and sound settings, and becomes the selected pattern.
- Start new projects with note hold capture off. Use GLO+REC in Notes to toggle it.
- Fit the hold-capture shortcut and its current state above the Notes footer.
- Remove the drum-key legend below ALGO on the Piano screen.
- Make ALGO in Notes change the selected step and set the sound for new notes on empty steps in the same pattern. Existing steps keep their sounds. Use ALGO in Params to change the pattern instrument.

## v0.1.4

- Keep the mixer effect picker closed until SELECT is turned. Use ARP to add an insert and SEL to bypass an effect while editing it.
- Hide applied effects from the selected step’s Available list until they are removed. Synth Mod can still use four slots.
- Add a project setting to toggle hold capture in Notes with GLO+REC.
- Raise sample polyphony to 32 voices, keep the shared audio budget for synths, and add 2 dB of mix headroom before the limiter.
- Reduce audio processing overhead, move factory sample data to flash, and share the step grid across display passes.
- Make the indexed display renderer standard for hardware and the browser. It saves 24.7 KiB of RAM on the FM-1.

## v0.1.3

- Notes REC captures how long you hold a note, including short taps and holds across multiple steps. It works while stopped and during pattern playback and uses the pattern’s tempo and Sync setting.
- A chord shares one hold, measured from the first recorded key press to the last release. Removing an existing pitch with REC leaves the other notes’ hold intact.
- The hold bar grows across the Notes grid while you play, and the Hold readout updates with it. Release the keys to set the length. Adjust it with K2 and use SAVE to keep it with the project.

## v0.1.2

- Step FX and the Home Mixer share effect controls. SELECT browses effects or parameters, PRESET selects an applied effect or insert, ARP adds, and EDIT removes. FX opens or closes the parameter view, where K1–K4 edit from the highlighted parameter onward.
- Selecting an empty mixer insert opens the effect list automatically. ARP adds to the selected empty insert. GLO+ARP replaces an occupied insert.
- Turning PRESET in Step FX keeps you on the current pattern. GLO+EDIT resets the selected step’s instrument assignment.
- REC opens the Sampler recorder. GLO+LFO toggles slice audition in the marker view.
- HOME+PLAY stops playback across screens, including the Sampler recorder menu. The stop shortcut appears while playback is running.

## v0.1.1

- Step FX applies ALGO instrument changes to the selected step when a step key and the encoder are used together.
- The Step FX instrument label follows the selected step’s sound assignment, including on steps covered by held notes.
