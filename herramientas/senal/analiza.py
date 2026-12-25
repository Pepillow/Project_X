"""Busca en un archivo de «Datos de la señal SDI» qué bit dice si la cámara graba, y qué cambia con cada anotación.

    python analiza.py "2026-12-24 17.05.53 Camara C.txt"
"""
import re
import sys
from collections import defaultdict

ANTES, DESPUES = 1.0, 2.5  # segundos alrededor de una marca en los que se acepta el cambio


def lee(ruta):
    """marcas [(t, texto)] y, por cada tipo de paquete, su historia [(t, bytes)]"""
    marcas, hist, fin = [], defaultdict(list), 0.0
    for l in open(ruta, encoding="utf-8", errors="replace"):
        m = re.match(r"([\d.]+) # (.*)", l)
        if m:
            marcas.append((float(m[1]), m[2].strip()))
            fin = max(fin, float(m[1]))
            continue
        p = l.split()
        if len(p) < 7 or l.startswith("#"):
            continue
        t = float(p[0])
        fin = max(fin, t)
        hist[tuple(p[1:6]) + (len(p[6]) // 2,)].append((t, bytes.fromhex(p[6])))
    return marcas, hist, fin


def bits(h):
    """cambios de cada bit: {(byte, bit): [(t, valor)]}"""
    r, previo = defaultdict(list), None
    for t, d in h:
        for i, b in enumerate(d):
            x = b ^ previo[i] if previo else 0xFF
            for k in range(8):
                if x >> k & 1:
                    r[i, k].append((t, b >> k & 1))
        previo = d
    return r


def rec(marcas, hist):
    m = [(t, x == "REC") for t, x in marcas if x in ("REC", "PARO")]
    if len(m) < 2:
        return []
    sale = []
    for clave, h in hist.items():
        for sitio, c in bits(h).items():
            cambios = c[1:]
            for valor in (1, 0):  # normalmente 1 es grabando, pero podría ir al revés
                bien = sum(any(-ANTES <= t - tm <= DESPUES and v == (valor if graba else 1 - valor) for t, v in cambios) for tm, graba in m)
                sobran = sum(not any(-ANTES <= t - tm <= DESPUES for tm, _ in m) for t, _ in cambios)
                if bien >= max(2, len(m) - 1) and sobran <= 1:
                    sale.append((bien, -sobran, clave, sitio, valor))
    return sorted(sale, reverse=True)


def textos(hist):
    vistos = set()
    for clave, h in hist.items():
        for t, d in h:
            for x in re.findall(rb"[A-Za-z0-9_.\- ]{6,}", d):
                x = x.decode().strip()
                if len(x) > 5 and x not in vistos:
                    vistos.add(x)
                    yield t, clave, x


def main():
    marcas, hist, fin = lee(sys.argv[1])
    print(f"{fin:.0f} s, {len(hist)} tipos de paquete, {len(marcas)} marcas\n")
    print("== Bits que siguen al REC")
    r = rec(marcas, hist)
    for bien, sobran, (sitio, y, linea, did, sdid, n), (b, k), v in r[:20]:
        print(f"{did} {sdid} en {'HANC' if sitio == 'H' else 'VANC'} {y}, línea {linea}, {n} bytes: byte {b + 1}, bit {k}, {v} = grabando. Acierta {bien} marcas y cambia {-sobran} veces sin marca")
    if not r:
        print("ninguno")
    print("\n== Lo que cambia con cada anotación")
    for tm, x in marcas:
        if x in ("REC", "PARO"):
            continue
        print(f"{tm:.1f} s · {x}")
        for clave, h in hist.items():
            c = bits(h)
            cerca = sorted({b for (b, k), l in c.items() for t, _ in l[1:] if -ANTES * 4 <= t - tm <= DESPUES and len(l) < 12})
            if cerca:
                antes = [d for t, d in h if t < tm - ANTES * 4]
                despues = [d for t, d in h if t <= tm + DESPUES]
                if antes and despues:
                    print("   ", " ".join(clave[:5]), "·", ", ".join(f"byte {b + 1}: {antes[-1][b]:02X} -> {despues[-1][b]:02X}" for b in cerca[:12]))
    print("\n== Textos")
    for t, clave, x in textos(hist):
        print(f"{t:.1f} s · {' '.join(clave[:5])} · {x}")


if __name__ == "__main__":
    main()
