"""Publish the editor coordinates and a verified inventory alongside the artwork."""
import csv
import hashlib
import importlib.util
import json
import re
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
loader = importlib.util.spec_from_file_location("build_art", ROOT / "Tools/build-art.py")
art = importlib.util.module_from_spec(loader)
loader.loader.exec_module(art)
layout = art.LAYOUT


def dump(name, item):
    (ROOT / "Specifications" / name).write_text(json.dumps(item, ensure_ascii=False, indent=2)+"\n", encoding="utf-8")


def rectangle(items):
    return "{"+", ".join(str(item)+".0f" for item in items)+"}"


def create_layout():
    rows = []
    components = []
    for dial in layout["controls"]:
        pid = dial["id"]
        r = dial["radius"]
        x,y = dial["center"]
        family = "era" if r==82 else "standard" if r==33 else "compact"
        capture = r+11
        rows.append("    {"+f"{x}.0f, {y}.0f, {r}.0f, "+rectangle(dial["label"])+", "+rectangle(dial["value"])+"}")
        components.append({
            "id": pid, "role": "Primary rotary" if pid=="era" else "Rotary",
            "parameterId": pid, "rectangle": [x-r,y-r,2*r,2*r], "zIndex": 20,
            "pivot": [x,y], "angleRangeDegreesFromTwelve": [-135,135], "sliderTravel": None,
            "hitArea": [x-capture,y-capture,2*capture,2*capture],
            "labelRect": dial["label"], "valueRect": dial["value"], "fontRole": "macro" if pid=="era" else "parameter",
            "colourRole": "oxblood", "assetFilename": f"Assets/Runtime/{family}_cap.png",
            "layers": {item: f"Assets/Runtime/{family}_{item}.png" for item in ["socket","shadow","cap","pointer"]},
            "scaling": "uniform", "stateAssets": {"focus": "native ring", "disabled": "ivory wash", "hover": "gold ring",
                       "pressed": "oxblood ring", "automation": "gold pulse"},
            "interactive": True, "animated": True, "accessibilityLabel": pid.upper(),
            "tooltip": "Drag vertically, scroll, or use arrow keys. Double-click to reset.",
            "default": dial["default"], "valueFormat": "signed percent" if pid=="tone" else dial["unit"],
        })
    for id_, key, file, label, z, animated, click in [
        ("panel","canvas","clean","Ivory Voice faceplate",0,False,False),
        ("lockup",None,"logo","D.A PRODUCTION GramoVox",3,False,False),
        ("spectrum","display","glass","Input and output spectra",6,True,False),
        ("preset-bed","preset","preset","Preset selector backing",8,False,False),
        ("previous","previous",None,"Previous preset",10,False,True),
        ("preset-name","presetName",None,"Choose preset",10,False,True),
        ("next","next",None,"Next preset",10,False,True),
        ("dropdown","dropdown",None,"Open presets",10,False,True),
        ("bypass","bypass","off","Bypass",10,True,True)
    ]:
        rect=([0,0,768,480] if key=="canvas" else layout[key] if key else [11,3,369,117])
        bounds={"preset-name":[529,41,120,33],"previous":[498,41,31,33],"next":[649,41,18,33],"dropdown":[667,41,23,33]}
        rect=bounds.get(id_,rect)
        components.append({
            "id": id_, "role": label, "parameterId": "bypass" if id_=="bypass" else None,
            "rectangle":rect,"zIndex":z,"pivot":None,"angleRangeDegreesFromTwelve":None,"sliderTravel":None,
            "hitArea":rect if click else None,"labelRect":None,"valueRect":None,"fontRole":"utility" if click else None,
            "colourRole":"ivory" if click else None,"assetFilename":f"Assets/Runtime/{file}.png" if file else None,
            "scaling":"uniform","stateAssets":{ "off":"Assets/Runtime/off.png","on":"Assets/Runtime/on.png"} if id_=="bypass" else {},
            "interactive":click,"animated":animated,"accessibilityLabel":label,"tooltip":label if click else None,
            "default":False if id_=="bypass" else None,"valueFormat":"ON / OFF" if id_=="bypass" else None,
        })
    dump("layout.json", {"units":"logical pixels","canvas":layout["canvas"],"aspectRatio":1.6,"sizes":layout["editor"],
                         "coordinates":"origin at top-left", "components":components})
    cpp = '''#pragma once
#include <juce_graphics/juce_graphics.h>
#include <array>

namespace ivoryLayout
{
struct Dial
{
    float x,y,radius;
    juce::Rectangle<float> label,value;
};
inline const std::array<Dial,8> controls {{
'''+",\n".join(rows)+'''
}};
}
'''
    (ROOT/"Sources/IvoryLayout.h").write_text(cpp,encoding="utf-8")


def parameters():
    dependency = {"era":"bandwidth, stereo fold, and amount", "tone":"signed frequency contour",
                  "grain":"signal-dependent diaphragm modulation","drive":"saturation and envelope softening",
                  "horn":"two resonances in the historical path","surface":"generated shellac bed conditional on source activity",
                  "drift":"fractional delay modulation in the wet path","mix":"dry/wet with shared timing center"}
    dump("parameter-map.json",{"pluginId":"gramovox","controls":[{
        "id":p["id"],"name":p["id"].upper(),"minimum":p["min"],"maximum":p["max"],"default":p["default"],"step":.1,
        "example":p["example"],"unit":p["unit"],"normalized":"(value-min)/(max-min)",
        "display":"integer when integral, otherwise 1 decimal. Percent suffix or space + dB.",
        "angleDegrees":"-135+270*n","automation":"APVTS host gestures; 22ms exponential DSP smoothing",
        "visualDependencies":dependency[p["id"]],"assetFamily":"era" if p["id"]=="era" else
            "standard" if p["id"] in {"tone","grain","drive"} else "compact"
    } for p in layout["controls"]],"hostUtility":{"bypass":{"default":False,"type":"bool","label":"Bypass"}}})


def tokens():
    dump("design-tokens.json",{
        "palette":{"ivory":"#FFF0CB","paper":"#F9D89D","ink":"#481710","oxblood":"#781B12",
                   "ochre":"#FBB541","sienna":"#CC4920","glass":"#27120B","traceInput":"#FFEDC5","traceOutput":"#FFAC28"},
        "typography":{"product":{"font":"Fraunces Italic variable","role":"independently composed and outlined by raster alpha",
                       "nominalSize":119,"weight":900,"alignment":"left","letterSpacing":"optical pair positioning","lineHeight":119,"fallback":"bundled alpha lockup"},
                      "brand":{"font":"Source Sans 3 Black Italic","size":16,"alignment":"left","letterSpacing":0,"lineHeight":16},
                      "parameter":{"font":"Source Sans 3 Bold","size":[15,17],"alignment":"center","letterSpacing":0,"lineHeight":20,"fallback":"JUCE system sans"},
                      "macro":{"font":"Source Sans 3 Bold","size":32,"weight":700,"lineHeight":35,"align":"center"},
                      "values":{"font":"Source Sans 3 Bold","size":[17,32],"weight":700,"lineHeight":[19,39],"alignment":"center"},
                      "utility":{"font":"Source Sans 3 Bold","size":[10.8,15],"lineHeight":[15,27],"alignment":"center"}},
        "spacing":[2,4,6,8,11,16,24,32],"radii":{"editor":14,"section":12,"screen":15,"value":5,"macroValue":19},
        "strokes":{"section":1.2,"focus":1.4,"dialTick":1.25,"pointerAccent":.6},
        "contactShadow":{"offset":[-1.2,2.8],"color":"#321506","material":"independent alpha layer"},
        "metallicHighlight":{"recipe":"fixed directional light and radial brushed microtexture","motion":"pointer only"},
        "glow":{"displayStrokeLayers":[8,5,3],"opacityPerLayer":.055,"foreground":[1.45,1.2]},
        "opacity":{"disabled":.35,"hover":.19,"pressed":.28,"controlAutomation":.72},
        "surfaceTexture":{"paper":"multiscale pigment noise, zero texture movement","knobs":"fixed satin machining"},
        "animation":{"fpsMax":30,"controlAutomationPulseMs":180,"traceVerticalAmplitudeLogicalPx":63,
                     "idle":"audio stops and traces decay", "bypass":"traces decay, ON button"},
        "display":{"type":"two input/output log-frequency band traces","historicalUnits":"none","separateFromStaticArt":True},
        "interaction":{"rotary":"vertical drag, wheel, arrow keys, Home and End; double-click default",
                       "focus":"outline","automation":"short ring, source is parameter change","save":"preset menu only"}})


def telemetry():
    dump("visual-telemetry.json",{
        "sources":[{"name":"dry input","type":"float32 mono arithmetic average","expectedRange":"nominal -1..1, accepts host headroom",
                    "destination":"ivory spectrum","updateFrequency":"sample rate, displayed at 30 Hz"},
                   {"name":"output after latency aligned mix","type":"float32 mono arithmetic average","expectedRange":"nominal -1..1",
                    "destination":"gold spectrum","updateFrequency":"sample rate, displayed at 30 Hz"}],
        "fft":{"size":2048,"window":"Hann","bins":152,"frequenciesHz":"55..min(16000, Fs*0.44)",
               "displayNormalization":"fixed decibel scale, clamp to 0..1","processingThread":"GUI"},
        "smoothing":{"risePerUiTick":.57,"fallPerUiTick":.20},"idle":"both traces decay and disappear",
        "bypass":"zeros enter capture and visible traces fade","audioThreadSafety":"preallocated 8192-frame SPSC with release/acquire atomic sequence indices and dropped frames when full; no allocation or lock in callback",
        "exampleReference":"QA/preview-spectra.json, measured with the included reproducible DSP verification program"})


def assets():
    entries = []
    for file in sorted((ROOT/"Assets").rglob("*")):
        if not file.is_file():
            continue
        name=file.name
        rgba = False
        dimensions = None
        scaling = 5 if "@5x" in name or file.parent.name=="Runtime" else 3 if "@3x" in name else None
        if file.suffix==".png":
            with Image.open(file) as graphic:
                dimensions=list(graphic.size)
                rgba=graphic.mode=="RGBA"
                if rgba:
                    low,high=graphic.getchannel("A").getextrema()
                    assert low==0 and high>0, str(file)
        pivot=[dimensions[0]/2/scaling,dimensions[1]/2/scaling] if dimensions and ("pointer" in name or "socket" in name or "cap" in name or "shadow" in name) else None
        parent=file.parent.name
        role={"Controls":"Dial layer","Runtime":"Embedded production art","Fonts":"Bundled type or license","Branding":"Wordmark",
              "Buttons":"Button state material","Backgrounds":"Clean panel","Materials":"Original material layer",
              "Displays":"Spectrum glazing","Icons":"Workflow icon"}.get(parent,"Art")
        layerName=name.split("@")[0].removeprefix("gramovox-control-").replace("_","-")
        z=next((v for k,v in [("socket",19),("shadow",20),("cap",21),("pointer",22)] if k in name),0)
        entries.append({
            "filename":file.relative_to(ROOT).as_posix(),"role":role,"format":file.suffix[1:],"logicalSize":
                [n//scaling for n in dimensions] if dimensions else [20,20] if file.suffix==".svg" else None,
            "pixelSize":dimensions,"scaleFactor":scaling,"alphaRequired":rgba,"component":layerName,
            "sha256":hashlib.sha256(file.read_bytes()).hexdigest(),"sourceReference":"References/Approved/gramovox-ivory-voice-original.png",
            "material":"Original procedural Ivory Voice artwork" if parent!="Fonts" else "Open Font License typography",
            "pivot":pivot,"zIndex":z,"implementation":"Embedded by CMake" if parent=="Runtime" else "Editable production source/export",
            "license":"SIL OFL 1.1; see Assets/Fonts for corresponding license" if parent=="Fonts" or parent=="Branding" else "Original D.A PRODUCTION project artwork",
        })
    dump("asset-manifest.json",{"assets":entries})
    with (ROOT/"Specifications/asset-delivery.csv").open("w",encoding="utf-8",newline="") as out:
        writer=csv.writer(out)
        writer.writerow(["Filename","Role","Pixel width","Pixel height","Scale","Transparent","SHA-256"])
        for item in entries:
            writer.writerow([item["filename"],item["role"],*(item["pixelSize"] or ("","")),item["scaleFactor"],
                             item["alphaRequired"],item["sha256"]])


def presets():
    out=[{"name":"LOST VOICE 1926","parameters":{c["id"]:c["example"] for c in layout["controls"]}}]
    header=(ROOT/"Sources/FactoryPresets.h").read_text(encoding="utf-8")
    for name,numbers in re.findall(r'\{"([^"]+)",\s*\{([\d,\s-]+)\}\}',header):
        out.append({"name":name,"parameters":dict(zip([c["id"] for c in layout["controls"]],map(int,numbers.split(",")),strict=True))})
    assert len(out)==50
    (ROOT/"Presets/factory-presets.json").write_text(json.dumps(out,indent=2)+"\n",encoding="utf-8")


def icons():
    lines={
        "previous":'<path d="M12.5 4.5 7 10l5.5 5.5"/>',
        "next":'<path d="M7.5 4.5 13 10l-5.5 5.5"/>',
        "dropdown":'<path d="m4 7 6 6 6-6"/>',
        "save":'<path d="M4 3h10l3 3v11H3V3h1zm2 0v5h7V3m-7 14v-5h8v5"/>',
    }
    for name,element in lines.items():
        (ROOT/"Assets/Icons"/f"gramovox-icon-preset-{name}.svg").write_text(
            '<svg xmlns="http://www.w3.org/2000/svg" width="20" height="20" viewBox="0 0 20 20" fill="none" stroke="#fff0cb" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round">'+element+'</svg>\n',encoding="utf-8")


if __name__=="__main__":
    create_layout()
    parameters()
    tokens()
    telemetry()
    icons()
    presets()
    assets()
