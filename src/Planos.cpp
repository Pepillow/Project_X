// De los fotogramas de la tarjeta a planos de 10 bits, para grabarlos. Los códigos de la señal no se tocan.
#include <algorithm>
#include <cmath>

#include "Escritor.h"

void PlanosV210(const uint8_t* s, int w, uint16_t* y, uint16_t* cb, uint16_t* cr) {
    int x = 0;
    for (; x + 6 <= w; x += 6, s += 16) {
        uint32_t v[4];
        for (int k = 0; k < 4; ++k) v[k] = (uint32_t)s[k * 4] | (uint32_t)s[k * 4 + 1] << 8 | (uint32_t)s[k * 4 + 2] << 16 | (uint32_t)s[k * 4 + 3] << 24;
        cb[0] = v[0] & 1023; y[0] = v[0] >> 10 & 1023; cr[0] = v[0] >> 20 & 1023;
        y[1] = v[1] & 1023; cb[1] = v[1] >> 10 & 1023; y[2] = v[1] >> 20 & 1023;
        cr[1] = v[2] & 1023; y[3] = v[2] >> 10 & 1023; cb[2] = v[2] >> 20 & 1023;
        y[4] = v[3] & 1023; cr[2] = v[3] >> 10 & 1023; y[5] = v[3] >> 20 & 1023;
        y += 6; cb += 3; cr += 3;
    }
    if (x < w) {  // lo que sobra de seis en seis
        uint16_t ty[6], tb[3], tr[3];
        PlanosV210(s, 6, ty, tb, tr);
        for (int k = 0; k < w - x; ++k) { y[k] = ty[k]; if (!(k & 1)) { cb[k / 2] = tb[k / 2]; cr[k / 2] = tr[k / 2]; } }
    }
}
void PlanosUyvy(const uint8_t* s, int w, uint16_t* y, uint16_t* cb, uint16_t* cr) {
    for (int x = 0; x + 1 < w; x += 2, s += 4) { cb[x / 2] = (uint16_t)(s[0] << 2); y[x] = (uint16_t)(s[1] << 2); cr[x / 2] = (uint16_t)(s[2] << 2); y[x + 1] = (uint16_t)(s[3] << 2); }
}
void PlanosRgb(const uint8_t* s, int w, bool dpx, uint16_t* y, uint16_t* cb, uint16_t* cr) {
    auto pon = [](float v) { return (uint16_t)std::clamp((int)std::lround(v), 4, 1019); };
    for (int x = 0; x < w; ++x, s += 4) {
        uint32_t v = (uint32_t)s[0] << 24 | (uint32_t)s[1] << 16 | (uint32_t)s[2] << 8 | s[3];
        if (dpx) v >>= 2;
        const float r = (float)((int)(v >> 20 & 1023) - 64), g = (float)((int)(v >> 10 & 1023) - 64), b = (float)((int)(v & 1023) - 64), l = .2126f * r + .7152f * g + .0722f * b;
        y[x] = pon(64 + l);
        cb[x] = pon(512 + (b - l) / 1.8556f * (896.f / 876));
        cr[x] = pon(512 + (r - l) / 1.5748f * (896.f / 876));
    }
}
