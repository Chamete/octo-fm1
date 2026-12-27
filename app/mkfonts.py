# Makes fonts.h: OCTO's faces, in gfx.c's glyph format. Run with fm1-base's "$PYTHON".
# Each face's box starts 2 px above the capitals, so a text's y is close to where its letters begin.
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
H = Path(__file__).resolve().parent
F = H.parent / "base/assets/fonts"
PAD = 2
FACES = [("OT", "SemiBold", 14, 32, 90, None), ("OS", "SemiBold", 18, 32, 90, None), ("OM", "SemiBold", 27, 32, 90, None), ("OL", "Bold", 36, 32, 90, None),
         ("OX", "Bold", 56, 32, 90, None), ("OH", "Bold", 74, 32, 90, " #-/%0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"),
         ("OXX", "Bold", 104, 32, 71, "#-0123456789ABCDEFG")]
out = ["/* made by mkfonts.py from Barlow Semi Condensed (SIL OFL 1.1) */"]
for name, w, px, a, z, only in FACES:
    f = ImageFont.truetype(str(F / f"BarlowSemiCondensed-{w}.ttf"), px)
    top = f.getbbox("H", anchor="ls")[1] - 2
    h = -top + max(3, px // 9)
    adv, bw, off, data = [], [], [], bytearray()
    for c in range(a, z + 1):
        ch = chr(c)
        have = only is None or ch in only
        ad = round(f.getlength("0" if ch.isdigit() else ch)) if have else 0
        x1 = f.getbbox(ch, anchor="ls")[2] if have else 0
        gw = max(ad, x1) + 2 * PAD if have and ch != " " else 0
        off.append(len(data)); adv.append(ad); bw.append(gw)
        if gw:
            im = Image.new("L", (gw, h))
            dx = (ad - f.getlength(ch)) / 2 if ch.isdigit() else 0      # figures all as wide as 0: values do not jump
            ImageDraw.Draw(im).text((PAD + round(dx), -top), ch, font=f, fill=255, anchor="ls")
            for y in range(h):
                r = [(im.getpixel((x, y)) * 15 + 127) // 255 for x in range(gw)] + [0]
                data += bytes(r[x] << 4 | r[x + 1] for x in range(0, gw, 2))
    assert len(data) < 65536, name
    for t, n, v in (("uint8_t", "adv", adv), ("uint8_t", "bw", bw), ("uint16_t", "off", off), ("uint8_t", "data", data)):
        body = "\n".join(",".join(map(str, v[i:i + 40])) + "," for i in range(0, len(v), 40))
        out.append(f"static const {t} {name}_{n}[] = {{\n{body}\n}};")
    out.append(f"static const felucca_font_t FONT_{name} = {{{h}, {PAD}, {a}, {z}, {name}_adv, {name}_bw, {name}_off, {name}_data}};")
    print(name, "h", h, len(data), "B")
(H / "fonts.h").write_text("\n".join(out) + "\n")
