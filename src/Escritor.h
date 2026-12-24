// Escribe un vídeo ProRes en un .mov, con su timecode. En Windows, FFmpeg (EscritorFFmpeg.cpp); en Mac, AVFoundation (EscritorMac.mm).
#pragma once
#include <cstdint>
#include <memory>
#include <string>

class IEscritor {
public:
    virtual ~IEscritor() = default;
    // perfil: 0 Proxy, 1 LT, 2 422, 3 HQ. rgb: la señal llega en RGB 4:4:4 y se graba en ProRes 4444.
    // tc: el del primer cuadro ("" si no se sabe)
    virtual bool Abre(const std::string& ruta, int w, int h, double fps, bool rgb, int perfil, const std::string& tc, std::string& err) = 0;
    // Un cuadro como lo entrega la captura (fmt, en VideoIO.h). n: su número desde el principio; si falta alguno, se salta
    virtual bool Cuadro(const uint8_t* d, int fila, int fmt, int64_t n, std::string& err) = 0;
    virtual bool Cierra(std::string& err) = 0;
};
std::unique_ptr<IEscritor> CreaEscritor();

// De los fotogramas de la tarjeta a planos de 10 bits, con los códigos de la señal sin tocar
void PlanosV210(const uint8_t* s, int w, uint16_t* y, uint16_t* cb, uint16_t* cr);
void PlanosUyvy(const uint8_t* s, int w, uint16_t* y, uint16_t* cb, uint16_t* cr);
void PlanosRgb(const uint8_t* s, int w, bool dpx, uint16_t* y, uint16_t* cb, uint16_t* cr);  // 4:4:4, a YCbCr Rec 709
