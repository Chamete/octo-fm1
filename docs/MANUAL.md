# OCTO manual

OCTO is an eight-track groovebox and synthesizer for the M-VAVE FM-1. A **clip** is eight tracks that play together, with their steps, sounds and effects. A **project** keeps 16 clips and a song. Tracks 1 to 4 start as drums and 5 to 8 as synths, but any track can be anything.

![The steps of a track](img/steps.png) ![A track's sound, with its wave](img/sound.png)

## Your first beat

1. Press **SEQ** until you see the grid. The 16 white keys are the 16 steps.
2. Choose a track with black keys 1 to 8, which also play it, or silently with **SELECT**.
3. Press a white key to put a step there, and again to take it away.
4. Press **PLAY**.
5. Turn **ALGORITHM** to change the engine and **PRESETS** to change the sound.
6. Turn **K1** to **K4** for the four values on the screen.

## True everywhere

- The number in colour at the top is the track. A page without it is for all of them.
- The line under the picture says what the knob you turned does.
- The four values at the bottom are always K1 to K4, in that order.
- The same button again goes to its next page.
- **SEQ** takes you back to the steps from anywhere.

## Buttons

| Button | Tap | Hold |
| --- | --- | --- |
| SEQ | Steps; again: the keys are notes, or steps | |
| EDIT | The track's sound; again: its other values | |
| ENV | The track's envelope | |
| LFO | The track's LFO | |
| ARP | Arpeggiator; again: on or off | |
| FX | The track's effects; again: the shared ones | Half a second: live effects |
| GLO | Mixer; again: tempo | With a key 1 to 8: choose a track silently. Nearly a second: settings |
| HOME | Clips; again: the song | |
| SAVE | Save the project | Half a second: LOAD, SAVE, NEW |
| SEL | | Mute tracks with the keys |
| PLAY | Play and stop | |
| REC | Record on or off | |
| OCT- / OCT+ | Keys as notes: the octave. Keys as steps: the 16 before or after | |

## Steps

Hold a step for half a second, or hold it and turn a knob straight away:

| Knob | Value |
| --- | --- |
| K1 NOTE | The note. SELECT turns it too |
| K2 OCT | DOWN, MID or UP |
| K3 STYLE | ACCENT is louder, SLIDE glides to the next note, BOTH does both |
| K4 TIME | A filled dot plays the note, a ring holds the one before, a dash is a rest |
| ALGORITHM CHANCE | How often it plays, from 100% to 10% |

**A sound of its own for one step:** hold the step and press **EDIT** or **FX**. While you hold it, K1 to K4 change only that step. A notch marks those steps in the grid.

**More than 16 steps:** on the TEMPO page, K3 sets this track's length and K4 every track's, up to 64. OCT- and OCT+ show the others.

## Playing and recording

![The arpeggiator](img/arp.png)

Press **SEQ** again and the 27 keys are notes. With **PLAY** and **REC** on, what you play is recorded on the nearest step.

**Arpeggiator:** press **ARP**, and again to turn it on. Hold a chord. RATE is the speed, MODE the order, OCT the octaves and GATE how long each note lasts.

## Sound

| Engine | For |
| --- | --- |
| KICK, SNARE, CLAP, HAT, PERC | Drums |
| BASS | Basses |
| ACID | Bass in the style of a 303 |
| SUPER | Wide saws |
| CHORD | Chords from one key |
| FM | Bells, keys and brass |
| WAVE | Folded waves |

**LFO** moves a value all the time, with the tempo. **ENV** moves it once with every note. DEPTH is how far and DEST is what it moves. With DEPTH at 0 they do nothing. The dot shows where each one is now.

![The LFO](img/lfo.png) ![The envelope](img/env.png)

## Effects and mixer

![The mixer](img/mix.png)

**FX**, pressed again and again, goes through five pages:

| Page | Knobs |
| --- | --- |
| FX | FILTER, DRIVE, DELAY and VERB of the track. The filter takes highs away to the left, lows to the right |
| SPACE | The echo (TIME, FEEDB), the reverb's SIZE, and the TONE of both |
| MASTER | FILTER, DRIVE and COMP of the whole mix |
| SIDECHAIN 1 | SRC is the track that pushes, usually the kick. AMT is how far this track gives way |
| SIDECHAIN 2 | How: THRES, RATIO, ATK and REL |

**When the clip changes, effects you moved go back to how you saved them.** To keep them, press SAVE.

**Mixer:** press **GLO**. K1 to K4 are the levels of tracks 1 to 4 or 5 to 8.

**Mutes:** hold **SEL** and press keys 1 to 8. The three highest black keys are shortcuts: SWAP mutes what plays and plays what was muted, SOLO leaves the chosen track alone, ALL plays everything.

## Live effects

![Live effects](img/live.png)

Hold **FX** for half a second and let go. **A black key chooses the effect and a white key plays it:** further right is more. When you let go, the music is where it would have been.

| Black key | Effect |
| --- | --- |
| 1 REPEAT | Repeats the last steps, from 1/64 to a bar |
| 2 REVERSE | Backwards |
| 3 SCRATCH | Like a hand on vinyl |
| 4 STOP | Slows down to a stop |
| 5 PITCH | Down or up, an octave at most |
| 6 LOW | Only the lows |
| 7 HIGH | Only the highs |
| 8 CRUSH | Few bits |
| 9 ECHO | Echo |
| 10 VERB | Reverb |
| 11 GATE | Cuts the sound in time |

- **Several at once:** hold several black keys and press a white one. LOW and HIGH do not go together, nor do REVERSE, SCRATCH and STOP.
- **On one track:** turn SELECT from ALL to the track.
- **Quickly:** from any page, hold FX and press a white key within half a second.
- **Recorded:** with PLAY and REC on, the effects stay on the clip's steps. To clear one, hold its black key and turn K4 until it says CLEARED.

## Clips and song

![The clips](img/clips.png) ![The song](img/song.png)

Press **HOME**. Each white key is a clip.

- **Launch:** press its key. It comes in at the next bar.
- **New:** press an empty one. It starts with the sounds of the one that plays.
- **Copy:** hold a clip and press the key it goes to.
- **Clear:** hold a clip and turn K4 all the way.

**Song:** press **HOME** again. Each white key adds its clip. K1 chooses the part, K2 its clip, K3 how many times it plays, and K4 takes it away. From that page, PLAY plays the song.

## Projects

![The project menu](img/project.png)

- **Save:** tap **SAVE**. The first time it asks for a name: K1 turns the last letter, K2 adds or erases one.
- **Open, save under another name, or start again:** hold **SAVE** for half a second. Turn to choose, SAVE accepts.
- **Delete a project:** in LOAD, turn K4 all the way and choose DELETE IT.

**Nothing is saved by itself.** The SAVE button is lit while there are changes to save. Only the settings save themselves.

**NO ROOM:** the first time you save, OCTO may find another firmware's data where its projects go. KEEP IT leaves that data alone and does not save. ERASE IT erases it for good and saves your project.

## Tempo and sync

Press **GLO** twice. K1 is the tempo, the same for the whole project, and K2 is the clip's SWING.

To play in time with a computer, connect the FM-1 by USB and open the settings, page MIDI, K3 SYNC. With IN the FM-1 follows MIDI clock; with OUT it sends it. In Ableton Live, turn on Sync for the FM-1's MIDI output (IN) or input (OUT).

## Settings

Hold **GLO** for nearly a second. GLO goes to the next page.

| Page | Settings |
| --- | --- |
| SCREEN | COLOR: one for all, or one per track. POPUP: large values while you turn. LIGHTS: the keys' brightness. LOOK: DARK, COLOR (the whole screen in the track's colour) or PLAIN (dark, without the octopus) |
| PLAY | CLICK: metronome, and its LEVEL. TOUCH: harder is louder. HOLD: how long to hold a step |
| MIDI | IN: a channel for each track, or all of them for the chosen one. CHAN: the first channel. SYNC: the tempo |
| INFO | The processor's load, and sound dropouts |

## The octopus

![The octopus](img/octopus.png)

Each arm is a track. It dances after 15 seconds without a touch while music plays, and falls asleep after a minute of silence. Any button, key or knob brings your page back and changes nothing else, except PLAY, which still plays or stops. To turn it off: settings, SCREEN, LOOK, PLAIN.
