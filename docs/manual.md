# QC-33 FM-1 manual

Turn **SELECT** to move through the current screen. Press **SEL** to choose an item or open Params. The Virtual FM-1 labels the **SEL** button **SCL**. For shortcuts such as **HOME+PLAY**, hold the first button and press the second.

## Make your first loop

1. Press **HOME** and highlight an empty pattern on the **Drums** track.
2. Press **ENV** for Notes, then **REC**. Tap **C** for a kick, **D** for a snare, or **F♯** for a closed hat. Hold several keys together to put multiple hits on one step. Releasing the last key advances the cursor while stopped.
3. Press **REC** again, then **PLAY** to hear the pattern loop. Press **HOME** while it plays to see which pattern is running. Once you have a second pattern with notes, highlight it and press **PLAY** to queue it for the next bar.
4. Hold **HOME**, press **PLAY** to stop, then press **SAVE**.

## Screens

- [Track grid](#track-grid)
- [Notes](#notes)
- [Piano](#piano)
- [Synth parameters](#synth-parameters)
- [Presets](#presets)
- [Step FX](#step-fx)
- [Step FX parameters](#step-fx-parameters)
- [Track mixer](#track-mixer)
- [Mixer effects](#mixer-effects)
- [Arrangement](#arrangement)
- [Sampler](#sampler)
- [Projects](#projects)

## Track grid

![Track grid with playing and queued patterns](card.png)

Press **HOME** to see the pattern columns. Turn **SELECT** to move across tracks. Use **OCT+** to move up a pattern and **OCT−** to move down. Turn **PRESET** to move through slots on the selected track. The first 12 white keys also select the visible cards, from top to bottom in each column.

- **PLAY** launches the highlighted pattern. If another pattern is running, it queues your choice for the next bar. **ON** marks a running pattern and **Q** a queued pattern. Press **PLAY** again on the queued card to cancel it, or on the running card to queue it off.
- **HOME+PLAY** stops all tracks. **K4** sets the project BPM from Home.
- **ENV** opens Notes for the highlighted card. **GLO** opens its track mixer. **SEQ** opens the arrangement.
- To delete a stopped pattern and its arrangement clips, highlight it, hold **HOME**, and press **EDIT** twice within four seconds. **SAVE** keeps the deletion after reboot.

## Notes

![Notes grid with a three-note chord and extended hold](screens/notes.png)

Press **ENV** from Home. Turn **SELECT** to choose a step. Turn **ALGO** to assign a sound to the selected step. The Notes screen marks an assignment with **Step only**. New notes on empty steps use the last sound you picked with ALGO, shown as **Entry sound**. Open Step FX and add **Synth Mod** to edit a drum hit’s **Decay**, **Color**, or **Punch**. Each target uses one of the four modulation slots. FM engines expose their envelope parameters in the same menu. The entry sound resets when you switch patterns. Open Params with **SEL** and turn **ALGO** there to change the pattern instrument.

Press **REC** to enter notes. Play one key or hold up to five together for a chord. With hold capture on, the hold bar grows across the grid and the Hold readout updates as you play. Release the keys to set the length. A chord shares one hold, measured from the first recorded key press to the last release. Playing a pitch already on that step removes it. With playback stopped, releasing all held keys advances to the next step. Turn **SELECT** back to revisit a step. While recording during playback, the first key lands at the playhead. With REC off, the screen shows the note or drum name for each held key.

Hold capture starts off in new projects. Hold **GLO** and press **REC** in Notes to toggle hold capture. Its current state appears in the Notes footer. With capture off, recording keeps the step’s existing hold. Use **K2** to edit it manually. The project saves the setting.

| Control | Use |
| --- | --- |
| **GLO + white key** | Toggle the matching visible step. |
| **EDIT** | Clear the selected step, including its notes and step effects. |
| **K1** | Set the pattern length, up to 64 steps. |
| **GLO+K1** | Set how many steps fit in a bar. At **Sync 0**, the full pattern fits in one bar. |
| **K2** | Shorten or lengthen the note hold. **GLO+K2** adjusts by whole steps. **GLO+K3** fine-tunes the hold. |
| **K3 / K4** | Set release or drum decay, then tone or sample slot. **GLO+K4** adjusts synth shape. |

Use **PLAY** to listen to the pattern and **SEL** to open its synth controls.

## Piano

![Live piano with three held keys](screens/piano.png)

Press **ENV** again from Notes to open the live keyboard. This switches REC off. Play the FM-1 keys or send MIDI to audition the current instrument. Press **ENV** to return to the step grid.

**OCT−** and **OCT+** shift the keyboard for synths. For a drum kit, tap the key you want to tune and then use the octave buttons. Subsequent hits from that key play at the new tuning.

## Synth parameters

![FM operator controls with the selected parameter assigned to K1](screens/synth-params.png)

Press **SEL** to open Params. Turn **SELECT** to move the highlighted parameter. **K1** edits that parameter, and **K2–K4** edit the next three shown on screen. Turn **PRESET** to jump between sections, such as operators and envelopes. Hold **GLO** while turning an assigned knob to restore its default.

Turn **ALGO** to change the engine. You can also highlight **Engine**, press **SEL**, scroll with **SELECT**, then press **SEL** to confirm. Use the same process for **Sample** on engines that offer that picker. **GLO+SEL** closes an open picker.

Play the keys while adjusting the knobs. Parameter names and sections follow the selected engine. A kick has controls such as pitch drop and click, while FM exposes operator ratios, levels, and envelopes.

## Presets

![Factory preset browser with a sound highlighted for audition](screens/presets.png)

Hold **GLO** and press **SEL** from Params to browse presets for the pattern. The same shortcut from Step FX targets the selected step.

- Turn **SELECT** to browse, then play the keys or send MIDI to audition the highlighted sound. **ARP** switches between Factory and User. **SEL** loads the sound. **EDIT** closes the browser.
- Press **SAVE** in the browser to store the current sound. Turn **PRESET** to choose a user slot, **SELECT** to move through the name, and **ALGO** to change the character. Press **SEL** to save. Press it again to confirm overwriting an occupied slot.

The 16 user slots carry across projects. A user preset assigned to a step keeps its sound settings when you later edit the user slot. Sample presets refer to audio in the sample bank.

## Step FX

![Available effects and effects applied to step 5](screens/step-fx.png)

Press **FX** to open the effect list. Use a white key to choose a step on the displayed page. For patterns longer than 16 steps, use **OCT−/OCT+** to change pages.

1. Turn **SELECT** to highlight an effect in **Available** and press **ARP** to add it.
2. Turn **PRESET** to highlight an effect in **Applied**. Press **FX** to edit it, or **EDIT** to remove it.
3. Adjust step velocity with **K2**. Use **GLO+K2** to shift the step pitch or chord.

Turn **ALGO** here to assign an instrument to the selected step. Press **GLO+EDIT** to return that step to the pattern instrument. On a sample pattern, **GLO+ENV** opens sample fades.

## Step FX parameters

![Stutter repeats, pitch speed, and length knobs](screens/step-fx-params.png)

Press **FX** from the effect list with an applied effect highlighted. Turn **SELECT** to choose the first parameter, then turn the displayed **K1–K4** knobs to edit. Turn **PRESET** to switch between the step’s applied effects. Press **FX** to return to the list. **EDIT** removes the selected effect.

- **Stutter** repeats a hit. Set **Repeats** and **Pitch speed** to change the rhythm and pitch of the repeats. A pitch-speed value of 32 is normal.
- **Nudge** delays the hit within the step. The colored part of its pad shifts right as you add delay.
- **Synth Mod** targets a parameter of the instrument playing that step. Choose the parameter and the step value in the effect editor.

Use **Length** to extend an effect over later steps. You can also select a later cell under an extended note and add FX there. Pitch, filter, EQ, pan, volume slide, and live synth changes can affect the held note as it passes that cell.

## Track mixer

![Mixer strip open beside the other tracks' pattern cards](screens/mixer.png)

From **HOME**, press **GLO**. The selected track’s column becomes its mixer strip, while the other columns show their patterns. Press a white key in a different column to move the mixer to that track.

- **K1** sets track pan. **K2** sets track volume.
- Turn **PRESET** to select an empty insert. Turn **SELECT** to browse available mixer effects, then press **ARP** to add the highlighted effect to that insert and open its controls. To replace an effect, focus its slot with **PRESET**, highlight the new effect with **SELECT**, then press **GLO+ARP**.
- Turn **PRESET** to choose an existing insert, then press **FX** to open it. A track can hold four inserts.
- Press **GLO** to close the mixer.

## Mixer effects

![Reverb parameters on the Leads track](screens/mixer-fx.png)

Turn **SELECT** to highlight a parameter for **K1**. **K2–K4** control the next three rows, so turning SELECT also brings later parameters within reach. Turn **PRESET** to switch inserts.

Press **SEL** to toggle bypass. Press **EDIT** to remove the insert. Press **FX** to go back to the track strip. Press **GLO** to return to the track grid.

## Arrangement

![Patterns placed as clips in the song arrangement](screens/arrangement.png)

Press **SEQ**. Turn **SELECT** to choose the track and **PRESET** to choose a pattern. The pattern next to **Place** is the one you’re about to add.

1. Set the clip length in beats with **K3**. Four beats fill one column.
2. Press the white key for the bar where the clip should start. A different pattern at the same start replaces the old clip. Placing the same pattern at that start removes it. **GLO + white key** removes a clip under that bar.
3. Use **OCT−/OCT+** to change pages. Press **PLAY** to run the arrangement. Stop playback before placing or removing clips.

## Sampler

![Sampler with waveforms and separate start and end controls](screens/sampler.png)

Press **LFO** to open Sampler. It shows the waveform of the most recent hit in the selected pattern, whether the hit is a synth, drum, or sample. Turn **SELECT** to pick a step and press **GLO+PLAY** to audition it while stopped.

### Trim a sample on a step

1. Select the step and press **EDIT** to open its range. Turn **ALGO** to choose a sample from the bank for that step.
2. Turn **K1** to set the start and **K2** to set the end. **PLAY** auditions the result. Press **ARP** if you need to enable an empty step. **GLO+ARP** clears that step’s range.
3. Press **EDIT** to return to Sampler. You can reuse one sample on several steps and trim each occurrence differently. Add **Stutter** or **Reverse** in Step FX to vary the hits.

### Record and place a take

1. Stop playback. From Sampler, press **REC** to open the recorder.
2. Choose **FM-1 audio**. Press **REC** and play the instrument on the FM-1. Press **REC** again to finish or **HOME** to cancel. For external audio on the hardware, turn **SELECT** to **USB audio** and send audio to the FM-1 from a computer.
3. Press **PLAY** to audition the take. Choose a destination with **PRESET** or a white key, then press **SEL** to place it on that step. **ARP** uses the take as the pattern’s instrument.
4. Press **EDIT** to return to Sampler, then **SAVE** to keep your project’s assignments.

The default compressed bank holds eight samples and about 5.75 seconds of audio in total, including the two factory sounds. A live take can run up to two seconds, subject to the space available.

### Use slice markers

In Sampler’s marker view, **K1/K2** move the cursor, **K3** selects a marker, and **K4** zooms. **ARP** assigns the marker to the step. **GLO+ENV** switches between cutting at the next marker and playing through to the end. **GLO+LFO** switches the white keys between step selection and slice audition.

## Copy a pattern

On Home, highlight a pattern, hold **HOME**, and press **ARP**. The copy goes to the next empty slot on the same track and is selected for editing. The search wraps to the top of the track. Playback continues from the original.

## Projects

![Projects menu with save, load, and new project actions](screens/projects.png)

Stop playback, hold **HOME**, and press **SAVE** to open Projects. Turn **SELECT** to choose **Save project**, **Load saved project**, or **New blank project**, then press **SEL**. Loading or starting fresh asks for a second press if the current project has unsaved changes.

**SAVE** also saves directly from the main screens. QC-33 stores one project on the device and restores it at startup. Starting a blank project leaves the stored project available until you save over it.

To keep several projects, [export the project and its sample bank to a computer](../README.md#import-a-blacklang-project). The bank stores the audio used by the project’s sample assignments.
