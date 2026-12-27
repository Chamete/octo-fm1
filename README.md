# OCTO

An eight-track groovebox and synthesizer firmware for the **M-VAVE FM-1**: drum machine and synths in one, with a screen made to be read at a glance.

![Steps](docs/img/steps.png) ![Sound](docs/img/sound.png) ![Clips](docs/img/clips.png) ![Mixer](docs/img/mix.png)

- Eight tracks, any of them a drum or a synth: 11 engines, 63 presets
- Up to 64 steps a track, with accents, slides, ties, chance, and sounds of their own on single steps
- An LFO, an envelope and an arpeggiator on every track
- Filter, drive, delay and reverb per track; filter, drive, compressor and sidechain for the mix
- Eleven effects to play live and record into the clip
- 16 clips, a song, and named projects
- MIDI over USB, with clock in and out

**[Read the manual](docs/MANUAL.md)**

## Before you install

- **Back up first.** OCTO does not read other firmwares' projects or samples.
- Projects are kept in the FM-1's own memory. If another firmware left data there, OCTO asks before it erases it. Its settings use two sectors of their own (0x9E000 and 0xAA000) without asking.
- Tested on one FM-1, with the older flash chip (0x856014): installed over M-VAVE's V15 and over PEAK 0.18.1, and both installed over OCTO. The newer chip (0xB36014) is accepted but has **not been tested** with OCTO.
- No Bluetooth.

## Install

Download `octo-X.Y.fwsc` from this repository's releases and send it with an FM-1 installer, such as the one on The Firmware Hub, or from a computer with Python:

    python3 -m pip install mido python-rtmidi
    python3 base/tools/fm1_install.py octo-X.Y.fwsc

The package carries the update loader, so another firmware can be installed the same way afterwards.

### Going back to M-VAVE's firmware

M-VAVE's V15 installs over OCTO in the same way (tested once). V15 keeps its settings and sounds where OCTO and other firmwares keep theirs, and an install does not clean that area, so its sounds may come out wrong. It also erases that area: on the FM-1 tested, OCTO's projects were gone afterwards. Try V15's **System > Reset Patches** first. OCTO does not write to the factory voices (0xEA000 to 0xFBFFF), but other firmwares may have: if yours are gone, only a full backup of the flash brings them back.

## Build

    base/tools/setup_toolchain.sh --only jieli,ac79-sdk,python
    ./build.sh                  # app/build/octo.fwsc
    sh tests/run_tests.sh       # the simulator's scripts and the sound checks (needs Pillow and numpy)

`app/` is OCTO. `base/` is a copy of [fm1-base](https://github.com/charlesvestal/fm1-base) with [felucca-bsp](https://github.com/hugelton/felucca-bsp) in `base/bsp/`, changed as [base/CHANGES-OCTO.md](base/CHANGES-OCTO.md) says.

## Credits and licence

OCTO is MPL-2.0 ([LICENSE](LICENSE)). It is built on fm1-base by Charles Vestal and its contributors and on felucca-bsp by Leo Kuroshita (Hügelton Instruments), both MPL-2.0; [base/LICENSING.md](base/LICENSING.md) lists every part. The screen's typeface is Barlow Semi Condensed (SIL OFL 1.1). Its page layout takes ideas from PEAK by ArchivOne. All sounds are made in code: there are no samples.

M-VAVE and FM-1 belong to their owner. OCTO is not affiliated with M-VAVE.
