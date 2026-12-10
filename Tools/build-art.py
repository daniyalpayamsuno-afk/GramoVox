"""Rebuild Ivory Voice art from original geometry, procedural materials and OFL type."""
from pathlib import Path
import json
import math
import shutil

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[1]
S = 5
W, H = 768, 480
RNG = np.random.default_rng(2609126)
ASSETS = ROOT / "Assets"
RT = ASSETS / "Runtime"
BG = ASSETS / "Backgrounds"

LAYOUT = {
    "canvas": [768, 480], "editor": {"minimum": [640, 400], "default": [960, 600], "maximum": [1600, 1000]},
    "display": [12, 118, 744, 75], "plot": [18, 123, 732, 65],
    "preset": [496, 40, 196, 35], "previous": [498, 41, 32, 33],
    "presetName": [530, 41, 116, 33], "next": [646, 41, 32, 33],
    "dropdown": [665, 41, 25, 33], "bypass": [699, 33, 56, 44],
    "controls": [
        {"id": "era", "center": [384, 325], "radius": 82, "label": [345, 199, 78, 35], "value": [325, 422, 118, 39], "min": 0, "max": 100, "default": 50, "example": 72, "unit": "%"},
        {"id": "tone", "center": [61, 331], "radius": 33, "label": [19, 257, 84, 26], "value": [30, 381, 62, 21], "min": -100, "max": 100, "default": -20, "example": -35, "unit": "%"},
        {"id": "grain", "center": [148, 331], "radius": 33, "label": [106, 257, 84, 26], "value": [118, 381, 60, 21], "min": 0, "max": 100, "default": 25, "example": 48, "unit": "%"},
        {"id": "drive", "center": [236, 331], "radius": 33, "label": [194, 257, 84, 26], "value": [205, 381, 63, 21], "min": 0, "max": 24, "default": 6, "example": 9, "unit": "dB"},
        {"id": "horn", "center": [584, 270], "radius": 29, "label": [544, 218, 80, 20], "value": [556, 303, 57, 18], "min": 0, "max": 100, "default": 40, "example": 65, "unit": "%"},
        {"id": "surface", "center": [692, 270], "radius": 29, "label": [647, 218, 90, 20], "value": [664, 303, 57, 18], "min": 0, "max": 100, "default": 10, "example": 22, "unit": "%"},
        {"id": "drift", "center": [584, 403], "radius": 29, "label": [544, 350, 80, 20], "value": [556, 436, 57, 19], "min": 0, "max": 100, "default": 8, "example": 15, "unit": "%"},
        {"id": "mix", "center": [692, 403], "radius": 29, "label": [652, 350, 80, 20], "value": [664, 436, 57, 19], "min": 0, "max": 100, "default": 100, "example": 100, "unit": "%"},
    ],
}

IVORY = "#fff0cb"
INK = "#481710"
OXBLOOD = "#781b12"


def px(items):
    return tuple(round(i * S) for i in items)


def xywh(rect):
    x, y, w, h = rect
    return px((x, y, x + w, y + h))


def blank(size=(W, H)):
    return Image.new("RGBA", px(size))


def rounded(draw, rect, radius, fill=None, outline=None, width=1):
    draw.rounded_rectangle(xywh(rect), round(radius*S), fill, outline, max(1, round(width*S)))


def cubic(a, b, c, d, steps=48):
    return [tuple((1-t)**3 * a[i] + 3*(1-t)**2*t*b[i] + 3*(1-t)*t*t*c[i] + t**3*d[i] for i in (0, 1))
            for t in np.linspace(0, 1, steps)]


def curve(*segments):
    return [point for segment in segments for point in cubic(*segment)]


def poly(draw, points, color):
    draw.polygon([px(point) for point in points], fill=color)


def line(draw, points, color, width=1):
    draw.line([px(point) for point in points], fill=color, width=max(1, round(width*S)), joint="curve")


def texture(size, strength):
    width, height = size
    coarse = Image.fromarray(RNG.integers(25, 231, (max(2, height//96), max(2, width//96)), dtype=np.uint8))
    medium = Image.fromarray(RNG.integers(40, 216, (max(2, height//7), max(2, width//7)), dtype=np.uint8))
    coarse = np.asarray(coarse.resize(size, Image.Resampling.BICUBIC), np.float32)
    medium = np.asarray(medium.resize(size, Image.Resampling.BICUBIC), np.float32)
    fine = RNG.standard_normal((height, width), dtype=np.float32)
    return strength * ((coarse-128)/14 + (medium-128)/9 + fine*5.2)


def paper():
    width, height = px((W, H))
    tint = texture((width, height), 1.12)
    yy, xx = np.ogrid[-1:1:height*1j, -1:1:width*1j]
    light = ((1 - xx**2) * 1.6 + (1 - yy**2) * 3 - yy * 2.8).astype(np.float32)
    variation = tint + light - 4.2*(xx*xx+yy*yy)
    color = np.stack([np.uint8(np.clip(base + deviation*variation, 0, 255))
                      for base, deviation in [(249, .66), (216, 1.10), (157, 1.20)]], axis=-1)
    return Image.fromarray(color).convert("RGBA")


def grain_ink(image):
    pixels = np.array(image)
    noise = texture(image.size, 1.05)
    for channel, gain in enumerate((.9, 1.02, .72)):
        pixels[..., channel] = np.uint8(np.clip(pixels[..., channel] + (noise + 4.0) * gain, 0, 255))
    return Image.fromarray(pixels)


def print_art():
    art = blank()
    d = ImageDraw.Draw(art)
    # Lithographic flare and flat trumpet bell, constructed from independent contours.
    poly(d, curve(((129,117),(239,68),(317,140),(418,20)),
                  ((418,20),(431,8),(439,2),(449,4)),
                  ((449,4),(422,45),(354,95),(279,118))) + [(129,117)], "#e79a24")
    poly(d, curve(((270,118),(328,86),(373,103),(417,61)),
                  ((417,61),(422,80),(436,106),(453,119))) + [(270,119)], "#a12f15")
    poly(d, curve(((295,118),(345,102),(406,96),(456,90)),
                  ((456,90),(513,84),(574,92),(608,118))) + [(295,119)], "#b9401e")
    d.ellipse(xywh((414,3,68,124)), fill="#8f2211")
    bell = blank()
    b = ImageDraw.Draw(bell)
    poly(b, [(410,62),(490,29),(502,61),(415,85)], "#ab3b16")
    poly(b, [(412,89),(489,63),(499,104),(423,112)], "#732010")
    for points in [
        curve(((417,56),(442,41),(458,42),(482,38))),
        curve(((417,74),(450,67),(463,65),(487,64))),
        curve(((421,91),(448,91),(468,95),(485,96))),
    ]:
        line(b, points, "#efb143", 1.2)
    mask = Image.new("L", art.size)
    ImageDraw.Draw(mask).ellipse(xywh((414,3,68,124)), fill=255)
    bell.putalpha(ImageChops.multiply(bell.getchannel("A"), mask))
    art.alpha_composite(bell)
    d = ImageDraw.Draw(art)
    d.arc(xywh((414,3,68,124)), -95, 98, "#ffd98e", round(2.4*S))
    line(d, curve(((195,119),(321,106),(381,78),(421,22))), "#ffe1a0", 2)
    line(d, curve(((278,118),(351,83),(391,111),(429,74))), "#ffe0a2", 1.4)
    line(d, curve(((350,118),(377,98),(417,105),(450,102))), "#ffd989", 1.5)
    poly(d, curve(((584,111),(644,100),(704,76),(768,80))) + [(768,132),(706,116),(584,111)], "#e6a438")
    line(d, curve(((461,91),(536,90),(576,101),(644,130))), "#ffdea2", 4)
    # Nested lithographic diaphragm arcs behind the macro.
    for x,y,w,h,r,color in [
        (270,194,246,413,126,"#fbb541"), (282,215,221,376,110,"#eb7c27"),
        (294,235,195,338,97,"#cc4920"), (308,255,168,315,84,"#a12617"),
    ]:
        band = blank()
        rounded(ImageDraw.Draw(band),(x,y,w,h),r,color)
        band.paste((0,0,0,0),px((0,428,W,H)))
        art.alpha_composite(band)
    d = ImageDraw.Draw(art)
    for start, thick, color in [(429,9,"#f08a32"),(442,12,"#c64c23"),(458,9,"#eab144")]:
        d.rectangle(xywh((0,start,516,thick)),fill=color)
    art = grain_ink(art)
    mask = Image.new("L", art.size)
    rounded(ImageDraw.Draw(mask),(2,2,764,476),17,255)
    art.putalpha(ImageChops.multiply(art.getchannel("A"), mask))
    return art


def font(size, brand=False, mark=False):
    name = "fraunces-italic.ttf" if brand else "source-sans-3-black-italic.ttf" if mark else "source-sans-3-bold.ttf"
    f = ImageFont.truetype(ASSETS / "Fonts" / name, max(1,round(size*S)))
    if brand:
        axes = {a["name"]: a["default"] for a in f.get_variation_axes()}
        vals = {b"Softness": 32, b"Wonky": 1, b"Optical Size": 42, b"Weight": 900}
        f.set_variation_by_axes([vals.get(name, default) for name,default in axes.items()])
    return f


def fit_text(im, msg, rect, color=INK, size=17, *, brand=False, mark=False, exact=False):
    f = font(size,brand,mark)
    left, top, right, bottom = f.getbbox(msg)
    mask = Image.new("L",(right-left,bottom-top))
    ImageDraw.Draw(mask).text((-left,-top),msg,255,font=f)
    _,_,max_w,max_h = px(rect)
    if exact:
        scale_w,scale_h = max_w,max_h
    else:
        factor = min(max_w/mask.width,max_h/mask.height,1.0)
        scale_w,scale_h = round(mask.width*factor),round(mask.height*factor)
    mask = mask.resize((scale_w,scale_h),Image.Resampling.LANCZOS)
    layer = Image.new("RGBA",mask.size,color)
    layer.putalpha(mask)
    im.alpha_composite(layer,(round(rect[0]*S+(max_w-scale_w)/2),round(rect[1]*S+(max_h-scale_h)/2)))


def logo():
    plate = blank((369,117))
    # Independent lettering with the accent stroke extending beyond the custom baseline.
    mark = blank((355,95))
    fit_text(mark,"GramoVox",(3,4,344,81),"#791711",119,brand=True,exact=True)
    mark = mark.rotate(7,Image.Resampling.BICUBIC,expand=True)
    mark = mark.crop(mark.getbbox()).resize(px((350,94)),Image.Resampling.LANCZOS)
    plate.alpha_composite(mark,(0,12*S))
    d = ImageDraw.Draw(plate)
    poly(d, curve(((51,111),(102,86),(234,91),(317,73)),
                  ((317,73),(262,93),(155,96),(51,111))), "#8b2514")
    separate_brand = blank((142,15))
    fit_text(separate_brand,"D.A PRODUCTION",(0,0,142,15),"#4c1811",16,mark=True,exact=True)
    product = grain_ink(plate)
    separate_brand = grain_ink(separate_brand)
    save(product,ASSETS/"Branding"/"gramovox-logo-product.png")
    save(separate_brand,ASSETS/"Branding"/"gramovox-logo-brand.png")
    product.alpha_composite(separate_brand,px((69,6)))
    return product


def ring_profile(x,y,r):
    a = np.arctan2(y,x)
    rr = np.hypot(x,y)
    light = np.clip((-x*.27-y*.75)/max(r,1),-1,1)
    teeth = np.cos(a * (126 if r > 50 else 72))
    return a,rr,light,teeth


def dial(radius):
    size = int((2*radius+16)*S)
    center = (size-1)/2
    y,x = np.ogrid[:size,:size]
    x,y = (x-center)/S,(y-center)/S
    phi,r,light,teeth = ring_profile(x,y,radius)
    aa = np.clip((radius+.23-r)*S+.5,0,1)
    rr = r/radius
    fine = RNG.standard_normal((size,size),dtype=np.float32)*.7
    brushing = 2*np.sin(r*34+1.6*np.sin(phi*4)) + np.sin(r*51) + .9*np.sin(r*6.7+np.sin(phi*4))
    satin = 8*np.cos(phi-1.6) + 16*np.cos(phi*2+1.65) + 5*np.cos(phi*3+.4)
    cap_variation = satin*rr**.24 + 9*light + brushing + fine
    cap = np.stack([np.clip(base + gain*cap_variation,0,255) for base,gain in ((242,.54),(208,1.02),(147,1.17))],axis=-1)
    bevel_factor = 14*light + 10*np.exp(-((rr-.915)/.014)**2)
    bevel = np.stack([np.clip(b+bevel_factor,0,255) for b in (234,193,118)],axis=-1)
    ridge = (18*light + 15*teeth + 2.5*fine)
    rim = np.stack([np.clip(b+ridge,0,255) for b in (170,113,54)],axis=-1)
    cap = np.where((rr>.897)[...,None],bevel,cap)
    cap = np.where((rr>.949)[...,None],rim,cap)
    edge = np.clip((radius-.32+(.53 if radius>50 else .29)*teeth-r)*S+.45,0,1)
    rgb = np.uint8(cap)
    body = Image.fromarray(np.dstack((rgb,np.uint8(255*np.minimum(aa,edge)))))
    shadow = np.clip(147*np.exp(-np.power(np.hypot(x+1.2,y-2.8)/(.95*radius),8)) +
                     82*np.exp(-np.power(np.hypot(x+1.25,y-3.1)/(.79*radius),14)),0,255)
    shadow_img = Image.new("RGBA",(size,size),"#321506")
    shadow_img.putalpha(Image.fromarray(np.uint8(shadow)))
    socket = blank((radius*2+16,radius*2+16))
    k = radius+8
    rounded(ImageDraw.Draw(socket),(k-radius-.3,k-radius-.3,2*radius+.6,2*radius+.6),radius+.3,"#742318","#61201a",.8)
    return body,shadow_img,socket


def pointer(radius):
    dim = 2*radius+16
    st = blank((dim,dim))
    d = ImageDraw.Draw(st)
    center = dim/2
    w = 4 if radius>50 else 2.6
    y = center-radius*.84
    h = radius*.39
    rounded(d,(center-w/2,y,w,h),w*.48,"#8c2217","#651911",.45)
    line(d,[(center-w*.2,y+w*.65),(center-w*.2,y+h-w*.6)],"#b04926",.6)
    return st


def bezel(size, glass=False, pale=False, active=False):
    w,h = size
    ww,hh = px(size)
    yy,xx = np.ogrid[-1:1:hh*1j,-1:1:ww*1j]
    rng_noise = RNG.standard_normal((hh,ww),dtype=np.float32)
    if glass:
        light = (12*np.exp(-((yy+.22)/.94)**2) + 3*(1-xx*xx) + rng_noise*1.25)
        rgb = [np.uint8(np.clip(base+light*gain,0,255)) for base,gain in ((39,1),(18,.62),(11,.43))]
    else:
        light = 6 - 8*yy + 6*(1-xx*xx) + rng_noise
        colors = (150,56,31) if active else (106,24,13) if not pale else (211,175,125)
        rgb = [np.uint8(np.clip(base+light,0,255)) for base in colors]
    material = Image.fromarray(np.stack(rgb,axis=-1)).convert("RGBA")
    mask = Image.new("L",(ww,hh))
    rad = 15 if glass else 9
    rounded(ImageDraw.Draw(mask),(.6,.6,w-1.2,h-1.2),rad,255)
    material.putalpha(mask)
    d = ImageDraw.Draw(material)
    rounded(d,(.7,.7,w-1.4,h-1.4),rad,outline="#8b2a1c",width=1.6)
    rounded(d,(2,2,w-4,h-4),rad-1,outline="#ffd796",width=.78)
    rounded(d,(3.2,3.2,w-6.4,h-6.4),rad-1,outline="#702918",width=.65)
    return material


def save(image, target, suffix=True):
    target.parent.mkdir(parents=True,exist_ok=True)
    if not suffix:
        image.save(target)
        return
    image.save(target.with_name(target.stem+"@5x.png"))
    image.resize(tuple(round(n*3/5) for n in image.size),Image.Resampling.LANCZOS).save(target.with_name(target.stem+"@3x.png"))


def place(image, part, center):
    x,y = px(center)
    image.alpha_composite(part,(round(x-part.width/2),round(y-part.height/2)))


def body_preview(parts, state):
    im = parts["clean"].copy()
    im.alpha_composite(parts["logo"],px((11,3)))
    im.alpha_composite(parts["glass"],px(LAYOUT["display"][:2]))
    im.alpha_composite(parts["preset"],px(LAYOUT["preset"][:2]))
    d = ImageDraw.Draw(im)
    rounded(d,LAYOUT["bypass"],8,outline="#7b3923",width=.85)
    bypassed = state=="bypassed"
    im.alpha_composite(parts["on" if bypassed else "off"],px((704,51)))
    fit_text(im,"BYPASS",(700,36,54,14),INK,11)
    fit_text(im,"ON" if bypassed else "OFF",(704,53,46,16),IVORY if bypassed else "#5c4230",12)
    fit_text(im,"LOST VOICE 1926",(525,45,126,25),IVORY,16)
    d = ImageDraw.Draw(im)
    line(d,[(517,51),(512,57),(517,63)],IVORY,1.6)
    line(d,[(655,51),(660,57),(655,63)],IVORY,1.6)
    poly(d,[(672,54),(681,54),(676.5,60)],IVORY)
    for rect,label,text_rect in [
        ((11,231,269,194),"RECORDING CHARACTER",(54,222,188,23)),
        ((517,210,239,117),"ACOUSTIC REPRODUCTION",(553,201,173,21)),
        ((517,340,239,122),"MECHANICAL & OUTPUT",(553,330,173,21)),
    ]:
        rounded(d,rect,12,outline="#8b2c21",width=1.15)
        rounded(d,text_rect,1,fill="#f7d8a1")
        fit_text(im,label,text_rect,INK,18)
    spectra = ROOT / "QA" / ("maximum-spectra.json" if state=="maximum" else "preview-spectra.json")
    if state in ("example","maximum") and spectra.exists():
        data=json.loads(spectra.read_text())
        glow=blank()
        trace=blank()
        for arr,col,thick in [(data["in"],"#fff0c8",1.25),(data["out"],"#ffac23",1.0)]:
            pts=[(18+732*i/(len(arr)-1),187-63*max(0,min(1,float(level)))) for i,level in enumerate(arr)]
            line(ImageDraw.Draw(glow),pts,col,3)
            line(ImageDraw.Draw(trace),pts,col,thick)
        im.alpha_composite(glow.filter(ImageFilter.GaussianBlur(2.2*S)))
        im.alpha_composite(trace)
    for c in LAYOUT["controls"]:
        x,y = c["center"]
        r = c["radius"]
        d = ImageDraw.Draw(im)
        if c["id"]!="era":
            for j in range(13):
                angle=math.radians(-135+j*22.5)
                inner=r+4
                outer=r+(10 if j==6 and c["id"]=="tone" else 8)
                line(d,[(x+math.sin(angle)*inner,y-math.cos(angle)*inner),(x+math.sin(angle)*outer,y-math.cos(angle)*outer)],INK,1.3)
        value=c[{"example":"example","minimum":"min","maximum":"max","bypassed":"max"}[state]]
        angle=-135+270*(value-c["min"])/(c["max"]-c["min"])
        part=parts[r]
        for key in ("socket","shadow","cap"):
            place(im,part[key],c["center"])
        place(im,part["pointer"].rotate(-angle,Image.Resampling.BICUBIC),c["center"])
        fit_text(im,c["id"].upper(),c["label"],INK,33 if r==82 else 16)
        x0,y0,w,h=c["value"]
        rounded(ImageDraw.Draw(im),c["value"],h*.46 if r==82 else 5,OXBLOOD, "#ffd996" if r==82 else None,2)
        msg=str(value).replace("-","−")+(" dB" if c["unit"]=="dB" else "%")
        fit_text(im,msg,(x0+2,y0+2,w-4,h-4),IVORY,33 if r==82 else 18)
    return im.convert("RGB")


def main():
    for p in (RT,BG,ASSETS/"Materials",ASSETS/"Branding",ASSETS/"Controls",ASSETS/"Buttons",ASSETS/"Displays"):
        p.mkdir(parents=True,exist_ok=True)
    substrate = paper()
    save(substrate.convert("RGB"),ASSETS/"Materials"/"gramovox-material-ivory-paper.png")
    ink = print_art()
    save(ink,ASSETS/"Materials"/"gramovox-printed-horn-and-bands.png")
    substrate.alpha_composite(ink)
    d = ImageDraw.Draw(substrate)
    for inset,color,weight in [(1.2,"#a36130",1.8),(4.5,"#f9b85d",.9),(5.5,"#6e2015",1.1),(8,"#ffdda0",.7)]:
        rounded(d,(inset,inset,W-2*inset,H-2*inset),14,outline=color,width=weight)
    parts={"clean":substrate,"logo":logo(),"glass":bezel(LAYOUT["display"][2:],glass=True),
           "preset":bezel(LAYOUT["preset"][2:]), "off":bezel((46,20),pale=True), "on":bezel((46,20),active=True)}
    for key,folder,name in [
        ("clean",BG,"gramovox-bg-panel-clean"),("logo",ASSETS/"Branding","gramovox-logo-lockup"),
        ("glass",ASSETS/"Displays","gramovox-display-glass"),("preset",ASSETS/"Buttons","gramovox-preset-bed"),
        ("off",ASSETS/"Buttons","gramovox-bypass-off"),("on",ASSETS/"Buttons","gramovox-bypass-on"),
    ]:
        p=folder/(name+".png")
        save(parts[key].convert("RGB") if key=="clean" else parts[key],p)
        shutil.copyfile(p.with_name(p.stem+"@5x.png"),RT/(key+".png"))
    for radius,key in [(82,"era"),(33,"standard"),(29,"compact")]:
        parts[radius]=dict(zip(("cap","shadow","socket"),dial(radius)))
        parts[radius]["pointer"]=pointer(radius)
        for item,art in parts[radius].items():
            path=ASSETS/"Controls"/f"gramovox-control-{key}-{item}.png"
            save(art,path)
            shutil.copyfile(path.with_name(path.stem+"@5x.png"),RT/(key+"_"+item+".png"))
    save(body_preview(parts,"example"),ROOT/"References"/"Approved"/"gramovox-reference-assembled.png")
    for state in ("minimum","maximum","bypassed"):
        body_preview(parts,state).resize((2304,1440),Image.Resampling.LANCZOS).save(
            ROOT/"References"/"Extremes"/f"gramovox-reference-{state}@3x.png")
    body_preview(parts,"example").resize((640,400),Image.Resampling.LANCZOS).save(ROOT/"QA"/"minimum-editor.png")
    viewport = blank((744,75))
    rounded(ImageDraw.Draw(viewport),(6,5,732,65),10,"#ffffffff")
    save(viewport,ASSETS/"Displays"/"gramovox-display-spectrum-mask.png")


if __name__=="__main__":
    main()
