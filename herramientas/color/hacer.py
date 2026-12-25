#!/usr/bin/env python3
"""Genera recursos/color.pak: los shaders (Direct3D y Metal) y las tablas de cada IDT y ODT, sacados de OpenColorIO, y
los valores de referencia calculados con OpenColorIO en la CPU para la autoprueba.

  pip install opencolorio numpy
  python3 herramientas/color/hacer.py

Formato (little endian): "PXC1", nº de bloques; cada bloque: nombre, tamaño y datos. Ver src/ColorPaquete.cpp."""
import os, struct
import numpy as np
import PyOpenColorIO as o

C2 = o.Config.CreateFromBuiltinConfig("studio-config-v4.0.0_aces-v2.0_ocio-v2.5")
C1 = o.Config.CreateFromBuiltinConfig("studio-config-v2.2.0_aces-v1.3_ocio-v2.4")
IDT = {  # nombre en la interfaz -> espacio de OpenColorIO
    "ARRI LogC4": "ARRI LogC4", "ARRI LogC3 (EI 800)": "ARRI LogC3 (EI800)",
    "Sony S-Log3 · S-Gamut3.Cine": "S-Log3 S-Gamut3.Cine", "Sony S-Log3 · S-Gamut3": "S-Log3 S-Gamut3",
    "Sony VENICE S-Log3 · S-Gamut3.Cine": "S-Log3 Venice S-Gamut3.Cine", "Sony VENICE S-Log3 · S-Gamut3": "S-Log3 Venice S-Gamut3",
    "RED Log3G10 · RWG": "Log3G10 REDWideGamutRGB", "Canon Log 2 · Cinema Gamut": "CanonLog2 CinemaGamut D55",
    "Canon Log 3 · Cinema Gamut": "CanonLog3 CinemaGamut D55", "Panasonic V-Log · V-Gamut": "V-Log V-Gamut",
    "Blackmagic Film Gen 5": "BMDFilm WideGamut Gen5", "DaVinci Intermediate": "DaVinci Intermediate WideGamut",
    "DJI D-Log · D-Gamut": "D-Log D-Gamut", "Apple Log": "Apple Log"}
R709, P3, P3PQ, PQ = "Rec.1886 Rec.709 - Display", "P3-D65 - Display", "ST2084-P3-D65 - Display", "Rec.2100-PQ - Display"
ODT = {
    "2.0 · SDR 100 nits · Rec 709": (C2, R709, "ACES 2.0 - SDR 100 nits (Rec.709)"),
    "2.0 · SDR 100 nits · P3-D65": (C2, P3, "ACES 2.0 - SDR 100 nits (P3 D65)"),
    "2.0 · HDR 500 nits · P3-D65": (C2, P3PQ, "ACES 2.0 - HDR 500 nits (P3 D65)"),
    "2.0 · HDR 1000 nits · P3-D65": (C2, P3PQ, "ACES 2.0 - HDR 1000 nits (P3 D65)"),
    "2.0 · HDR 2000 nits · P3-D65": (C2, P3PQ, "ACES 2.0 - HDR 2000 nits (P3 D65)"),
    "2.0 · HDR 4000 nits · P3-D65": (C2, P3PQ, "ACES 2.0 - HDR 4000 nits (P3 D65)"),
    "2.0 · HDR 1000 nits · Rec 2020": (C2, PQ, "ACES 2.0 - HDR 1000 nits (Rec.2020)"),
    "2.0 · HDR 4000 nits · Rec 2020": (C2, PQ, "ACES 2.0 - HDR 4000 nits (Rec.2020)"),
    "2.0 · Cine HDR 108 nits · P3-D65": (C2, P3PQ, "ACES 2.0 - HDR 108 nits (P3 D65)"),
    "1.3 · SDR vídeo · Rec 709": (C1, R709, "ACES 1.0 - SDR Video"),
    "1.3 · SDR vídeo · P3 limitado": (C1, "Rec.1886 Rec.2020 - Display", "ACES 1.1 - SDR Video (P3 lim)"),
    "1.3 · SDR cine · P3-D65": (C1, P3, "ACES 1.0 - SDR Cinema"),
    "1.3 · SDR cine · P3-DCI": (C1, "P3-DCI - Display", "ACES 1.0 - SDR Cinema (D60 sim on DCI)"),
    "1.3 · HDR 1000 nits · P3": (C1, P3PQ, "ACES 1.1 - HDR Video (1000 nits & P3 lim)"),
    "1.3 · HDR 2000 nits · P3": (C1, P3PQ, "ACES 1.1 - HDR Video (2000 nits & P3 lim)"),
    "1.3 · HDR 4000 nits · P3": (C1, P3PQ, "ACES 1.1 - HDR Video (4000 nits & P3 lim)"),
    "1.3 · HDR 1000 nits · Rec 2020": (C1, PQ, "ACES 1.1 - HDR Video (1000 nits & Rec.2020 lim)"),
    "1.3 · Cine HDR 108 nits · P3": (C1, P3PQ, "ACES 1.1 - HDR Cinema (108 nits & P3 lim)")}
bloques = []


def bloque(n, d):
    bloques.append((n.encode(), d.encode() if isinstance(d, str) else bytes(d)))


def cpu(p, a):
    a = np.ascontiguousarray(a, dtype=np.float32).copy()
    p.getOptimizedCPUProcessor(o.OPTIMIZATION_LOSSLESS).applyRGB(a)
    return a


def shaders(nombre, proc):
    tex0 = None
    for ext, lang in (("hlsl", o.GPU_LANGUAGE_HLSL_DX11), ("metal", o.GPU_LANGUAGE_MSL_2_0)):
        d = o.GpuShaderDesc.CreateShaderDesc(language=lang, functionName="PxColor", resourcePrefix="px_")
        d.setAllowTexture1D(False)
        proc.getOptimizedGPUProcessor(o.OPTIMIZATION_LOSSLESS).extractGpuShaderInfo(d)
        assert not list(d.get3DTextures()), nombre
        t = b""
        tx = list(d.getTextures())
        t += struct.pack("<I", len(tx))
        for x in tx:
            v = np.asarray(x.getValues(), dtype=np.float32).ravel()
            ch = 1 if x.channel == o.GpuShaderDesc.TEXTURE_RED_CHANNEL else 3
            assert v.size == x.width * x.height * ch, (nombre, v.size, x.width, x.height, ch)
            assert x.dimensions == o.GpuShaderDesc.TEXTURE_2D, (nombre, x.dimensions, x.interpolation)
            n, s = x.textureName.encode(), x.samplerName.encode()
            t += struct.pack("<I", len(n)) + n + struct.pack("<I", len(s)) + s + struct.pack("<IIII", x.width, x.height, ch, 0 if x.interpolation == o.INTERP_NEAREST else 1) + v.tobytes()
        assert tex0 is None or tex0 == t, nombre
        tex0 = t
        bloque(f"{nombre}/{ext}", d.getShaderText())
    bloque(f"{nombre}/tablas", tex0)


def cdl(a, s, of, p, sat):  # ASC CDL v1.2 sin recortar (ACEScct); luma Rec 709
    a = a.astype(np.float64) * s + np.array(of)
    a = np.where(a > 0, np.power(np.maximum(a, 0), p), a)
    y = a @ np.array([.2126, .7152, .0722])
    return y[:, None] + sat * (a - y[:, None])


rng = np.random.default_rng(7)
N = 1024
# Colores que una cámara puede dar: un nivel cualquiera y hasta ±0,1 de diferencia entre canales, y una parte más saturada
log = (rng.random((N, 1)) * .85 + .05 + (rng.random((N, 3)) - .5) * np.where(np.arange(N) % 4 == 0, .3, .1)[:, None]).clip(0, 1).astype(np.float32)
log[:128] = np.linspace(0, 1, 128, dtype=np.float32)[:, None]            # eje de grises entero
cct = cpu(C2.getProcessor("ARRI LogC4", "ACEScct"), log)
bloque("ref/log", log.tobytes())
bloque("ref/cct", cct.tobytes())
idts, odts = [], []
for n, cs in IDT.items():
    p = C2.getProcessor(cs, "ACEScct")
    shaders("idt/" + n, p)
    bloque("ref/idt/" + n, cpu(p, log).tobytes())
    idts.append(n)
    if cs in C1.getColorSpaceNames():  # las dos configuraciones tienen que dar la misma IDT
        d = np.abs(cpu(C1.getProcessor(cs, "ACEScct"), log) - cpu(p, log)).max()
        assert d < 2e-4, (n, d)
for n, (c, disp, view) in ODT.items():
    p = c.getProcessor(o.DisplayViewTransform(src="ACEScct", display=disp, view=view))
    shaders("odt/" + n, p)
    bloque("ref/odt/" + n, cpu(p, cct).tobytes())
    odts.append(n)
# Compresión de gama de referencia de ACES 1.3, de ACEScct a ACEScct; se prueba con colores más saturados que los demás
gama = C1.getProcessor(o.LookTransform(src="ACEScct", dst="ACEScct", looks="ACES 1.3 Reference Gamut Compression"))
shaders("lmt/gama", gama)
sat = cct.copy()
for f in (1.2, 1.5, 1.9, 2.4):  # hasta donde el color sigue siendo creíble: muy por debajo de cero no hay cámara que lo dé
    x = cpu(C2.getProcessor("ARRI LogC4", "ACEScct"), (log.mean(1, keepdims=True) + (log - log.mean(1, keepdims=True)) * f).clip(0, 1))
    sat = np.where((x.min(1) > -.3)[:, None], x, sat).astype(np.float32)
bloque("ref/gama/antes", sat.tobytes())
bloque("ref/lmt/gama", cpu(gama, sat).tobytes())
bloque("idts", "\n".join(idts))
bloque("odts", "\n".join(odts))
G = [([1.08, 1.0, .94], [.01, 0., -.012], [1.05, 1.0, .97], .9), ([1.3, 1.1, .8], [-.08, -.04, .03], [1.1, 1.05, .95], 1.2)]
for i, g in enumerate(G):
    x = cdl(cct, *g)
    bloque(f"ref/cdl{i}", np.array(g[0] + g[1] + g[2] + [g[3]], dtype=np.float32).tobytes())
    bloque(f"ref/cadena{i}/2.0", cpu(C2.getProcessor(o.DisplayViewTransform(src="ACEScct", display=R709, view=ODT["2.0 · SDR 100 nits · Rec 709"][2])), x).tobytes())
    bloque(f"ref/cadena{i}/1.3", cpu(C1.getProcessor(o.DisplayViewTransform(src="ACEScct", display=R709, view=ODT["1.3 · SDR vídeo · Rec 709"][2])), x).tobytes())
bloque("ocio", o.__version__)
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "recursos", "color.pak")
with open(out, "wb") as f:
    f.write(b"PXC1" + struct.pack("<I", len(bloques)))
    for n, d in bloques:
        f.write(struct.pack("<II", len(n), len(d)) + n + d)
print(len(bloques), "bloques,", os.path.getsize(out), "bytes")
