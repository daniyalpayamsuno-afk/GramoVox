"""Verify artwork exports and build a ZIP that preserves the hidden workflow directory."""
from pathlib import Path
import hashlib
import json
import re
import shutil
import sys
import zipfile

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
APPROVED = ROOT/"References/Approved"
QA = ROOT/"QA"


def create_comparison():
    original = APPROVED/"gramovox-ivory-voice-original.png"
    rebuilt = APPROVED/"gramovox-reference-assembled@3x.png"
    result = Image.new("RGB",(1308,444),"#1d1714")
    d = ImageDraw.Draw(result)
    font = ImageFont.truetype(ROOT/"Assets/Fonts/source-sans-3-bold.ttf",18)
    for path,heading,x in [(original,"Approved reference",8),(rebuilt,"Reconstructed production layers",660)]:
        with Image.open(path) as src:
            sized = src.convert("RGB").resize((640,400),Image.Resampling.LANCZOS)
        result.paste(sized,(x,36))
        d.text((x,8),heading,font=font,fill="#ffe9c3")
    result.save(QA/"reference-comparison.png")
    with Image.open(rebuilt) as im:
        im.resize((960,600),Image.Resampling.LANCZOS).save(QA/"assembled-preview.png")


def verify():
    inventory = json.loads((ROOT/"Specifications/asset-manifest.json").read_text(encoding="utf-8"))["assets"]
    for entry in inventory:
        p = ROOT/entry["filename"]
        assert p.is_file() and hashlib.sha256(p.read_bytes()).hexdigest()==entry["sha256"], entry["filename"]
        if p.suffix==".png":
            with Image.open(p) as im:
                assert list(im.size)==entry["pixelSize"], entry["filename"]
                im.verify()
    sizes={
        "References/Approved/gramovox-reference-assembled@3x.png":(2304,1440),
        "References/Approved/gramovox-reference-assembled@5x.png":(3840,2400),
        "References/Extremes/gramovox-reference-minimum@3x.png":(2304,1440),
        "References/Extremes/gramovox-reference-maximum@3x.png":(2304,1440),
        "References/Extremes/gramovox-reference-bypassed@3x.png":(2304,1440),
        "QA/minimum-editor.png":(640,400),
        "QA/assembled-preview.png":(960,600),
    }
    for name,size in sizes.items():
        with Image.open(ROOT/name) as im:
            assert im.size==size, (name,im.size)
            im.verify()
    controls=json.loads((ROOT/"Specifications/parameter-map.json").read_text())["controls"]
    presets=json.loads((ROOT/"Presets/factory-presets.json").read_text())
    assert len(controls)==8 and len(presets)==50
    expected={p["id"]:p["example"] for p in controls}
    assert presets[0]["parameters"]==expected
    cpp=(ROOT/"Sources/PluginEditor.cpp").read_text(encoding="utf-8")
    for resource in re.findall(r'readImage\("([^"]+)_png"\)',cpp):
        assert (ROOT/"Assets/Runtime"/(resource+".png")).is_file(), resource
    require=[".github/workflows/build.yml","Sources/GramoDSP.h","Specifications/visual-telemetry.json","QA/ctest-results.txt"]
    assert all((ROOT/path).is_file() for path in require)
    return len(inventory)


def bundle(out):
    preview=out/"GramoVox-Ivory-Voice-preview.png"
    shutil.copyfile(QA/"assembled-preview.png",preview)
    path = out/"GramoVox-Ivory-Voice-source.zip"
    names = []
    with zipfile.ZipFile(path,"w",compression=zipfile.ZIP_DEFLATED,compresslevel=5) as archive:
        for item in sorted(ROOT.rglob("*")):
            if item.is_file() and "__pycache__" not in item.parts:
                name=(Path("GramoVox")/item.relative_to(ROOT)).as_posix()
                archive.write(item,name)
                names.append(name)
    with zipfile.ZipFile(path) as archive:
        assert archive.testzip() is None
        assert archive.namelist()==names
        assert "GramoVox/.github/workflows/build.yml" in names
    print(f"ZIP CRC verified for {len(names)} files. Archive size {path.stat().st_size:,} bytes.")


if __name__=="__main__":
    create_comparison()
    print(f"Verified {verify()} artwork/font entries, preview dimensions, parameter map, and 50 presets.")
    if len(sys.argv)>1:
        bundle(Path(sys.argv[1]).resolve())
