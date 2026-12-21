"""Build the display face from the bundled bold subset and Google Fonts Orbitron variable TTF."""
from pathlib import Path
import sys
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.pens.recordingPen import DecomposingRecordingPen
from fontTools.pens.transformPen import TransformPen

out = Path(__file__).resolve().parents[2] / "Content/GuideFonts"
base = TTFont(out / "NotoSC-Bold.ttf")
latin = instantiateVariableFont(TTFont(sys.argv[1]), {"wght": 700})
assert base["head"].unitsPerEm == latin["head"].unitsPerEm == 1000
for tag in ("GPOS", "GSUB", "STAT"):
    del base[tag]
glyphs = TTFont(out / "NotoSC-Bold.ttf").getGlyphSet()
tech = latin.getGlyphSet()
cmap = latin.getBestCmap()
for cp, key in base.getBestCmap().items():
    ascii_face = 32 < cp < 127 and cp in cmap
    source = tech[cmap[cp]] if ascii_face else glyphs[key]
    pen = TTGlyphPen(None)
    scale = .86 if ascii_face else .96
    recording = DecomposingRecordingPen(tech if ascii_face else glyphs)
    source.draw(recording)
    recording.replay(TransformPen(pen, (scale, 0, .135, 1, 0, 0)))
    shape = pen.glyph()
    shape.recalcBounds(base["glyf"])
    base["glyf"][key] = shape
    base["hmtx"][key] = round(source.width * scale), shape.xMin
for record in base["name"].names:
    value = {0: "Copyright 2014-2021 Adobe and 2018 The Orbitron Project Authors",
             1: "Corridor Vector", 2: "Bold", 3: "CorridorVector-Bold-1",
             4: "Corridor Vector Bold", 6: "CorridorVector-Bold",
             16: "Corridor Vector", 17: "Bold"}.get(record.nameID)
    if value:
        record.string = value.encode(record.getEncoding())
base.save(out / "CorridorVector.ttf")

