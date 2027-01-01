#!/usr/bin/env python3
"""Makes OCTO's browser page, index.html, from base/web/emu/index.html: a short click held long enough for the
firmware to see it, and a few lines of help. Run it again when base/ changes."""
from pathlib import Path

HERE = Path(__file__).resolve().parent
page = (HERE.parents[2] / "base/web/emu/index.html").read_text()


def sub(old, new):
    global page
    assert page.count(old) == 1, (page.count(old), old)
    page = page.replace(old, new)


# a tap on a trackpad can be shorter than the firmware's look at the panel: at least 50 ms, as a key of the keyboard
sub("""    btnHeldBy.set("p" + e.pointerId, b.bit);
    syncButtons();""", """    holdDown("p" + e.pointerId, "btn", b.bit);""")
sub("""    keyHeldBy.set("p" + e.pointerId, i);
    syncKeys();""", """    holdDown("p" + e.pointerId, "key", i);""")
sub("""    if (!keyHeldBy.has(id)) return;""", """    if (!keyHeldBy.has(id) || !e.buttons) return;""")
sub("""  const id = "p" + e.pointerId;
  if (btnHeldBy.delete(id)) syncButtons();
  if (keyHeldBy.delete(id)) syncKeys();""", """  letGo("p" + e.pointerId);""")
# the MIDI choice shows once MIDI is allowed
sub("</style>", "[hidden] { display: none !important; }\n</style>")
sub("""<h1>{{NAME}}</h1>
""", """<h1>{{NAME}}</h1>
  <p>An eight-track groovebox for the M-VAVE FM-1. This is the real firmware, running in your browser.</p>
""")
sub("""<details class="speak" id="speak">""", """<section class="help" aria-label="How to play">
  <div>
    <h2>Your first beat</h2>
    <ul>
      <li>The 16 white keys are the 16 steps: click some, then press <b>PLAY</b>.</li>
      <li>Black keys 1 to 8 choose the track: drums first, then synths.</li>
      <li><b>ALGORITHM</b> changes the engine, <b>PRESETS</b> the sound, <b>KNOB 1</b> to <b>4</b> the four values on the screen.</li>
      <li><b>SEQ</b> brings you back to the steps.</li>
    </ul>
  </div>
  <div>
    <h2>Mouse and keyboard</h2>
    <ul>
      <li>Turn a knob by dragging it up or down, or with the wheel.</li>
      <li>Shift-click holds a button or a key down until you click it again.</li>
      <li><kbd>Q</kbd>–<kbd>I</kbd> and <kbd>A</kbd>–<kbd>K</kbd>: white keys. <kbd>1</kbd>–<kbd>0</kbd>: black keys.
        <kbd>P</kbd>: PLAY. <kbd>O</kbd>: REC. <kbd>Esc</kbd>: HOME.</li>
      <li><b>SAVE</b> keeps your project in this browser only.</li>
    </ul>
    <p><a href="https://github.com/Chamete/octo-fm1/blob/main/docs/MANUAL.md">Manual</a> ·
      <a href="https://github.com/Chamete/octo-fm1/releases">Get it for your FM-1</a></p>
  </div>
</section>

<details class="speak" id="speak">""")
(HERE / "index.html").write_text(page)
