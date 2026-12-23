// Cámaras, playback, grabación simulada y cadena de color. Sin tarjeta: la señal de cada cámara es la carta de prueba o un
// archivo de vídeo que hace de SDI. Aquí entrará la tarjeta más adelante, con las mismas interfaces (VideoIO.h).
#pragma once
#include <chrono>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "ColorGpu.h"
#include "Modelo.h"
#include "nucleo/Compositor.h"
#include "nucleo/FileInput.h"
#include "nucleo/Lut.h"

struct Senal {  // una señal abierta: la carta o un archivo
    std::string ruta;               // "" = carta de prueba
    ICapture* cap = nullptr;
    IFilePlayer* rep = nullptr;
    uint64_t seq = 0;
    std::string error;
    bool Abre(const std::string& r);
    void Cierra();
    std::string Tc(int& fps) const;
};

struct Camara {
    char id = 'A';
    std::string modelo = "ALEXA 35", curva = "LogC4 · AWG4", ei = "800", formato = "Auto";
    int toma = 0;                   // conector elegido en Montaje (de mentira, sin tarjeta)
    Senal vivo, clip;
    Look look, enviado;             // el look del directo y el último enviado (modo privado)
    bool privado = false;
    int vista = 0;                  // 0 con look, 1 sin CDL, 2 limpio
    std::string play;               // clip en playback, "" = directo
    std::string caja = "cb", ip = "172.16.10.2", manda = "Programa", entra = "Legal", sale = "Legal", recibe = "SDR";
    bool dosCajas = false;
    // grabación en curso
    std::string tcIni;
    double posIni = 0;
};
struct Monitor { std::string layout = "A | B", rango = "SDR"; int toma = 2; };

const std::vector<std::pair<std::string, std::vector<std::string>>>& Modelos();
std::string IdtDe(const Camara& c);

class Motor {
public:
    bool Init(Compositor& comp, ColorGpu& color, std::string& err);
    void Cierra();
    void Cuadro();                                   // una vez por cuadro de la interfaz, antes de dibujar
    void DibujaMonitor(int i, int w, int h);         // en Compositor::ViewNativeTexture

    Proyecto pr;
    std::vector<Camara> cams;
    std::vector<Monitor> monitores = {Monitor()};
    std::map<std::string, Look> borrador, perdido;   // looks de playback sin guardar, y los que se dejaron sin guardar
    Look portapapeles;
    bool hayPortapapeles = false;

    Camara& Cam(char id) { return cams[id == 'B' ? 1 : 0]; }
    // El look que se está tocando: el del directo o el del clip en playback (con lo no guardado)
    Look LookDe(const Camara& c) const;
    void PonLook(Camara& c, const Look& l);          // directo: al momento; playback: queda sin guardar
    void PonLookClip(const std::string& clip, const Look& l);
    void Reproduce(const std::string& clip, const std::map<std::string, Look>* conBorrador = nullptr);
    void VuelveADirecto();
    bool EnPlayback() const { return !cams[0].play.empty() || !cams[1].play.empty(); }
    void Pausa(bool si);
    bool pausado = false;
    double Progreso() const;                         // 0..1 del clip en playback
    void Graba(bool si);
    bool grabando = false;
    std::string aviso;                               // para la interfaz
    std::string error;

    void* Textura(const Camara& c, const std::string& salida) const;  // imagen ya con el look, para la interfaz
    void Tamano(const Camara& c, int& w, int& h) const;
    void* TexturaVivo(const Camara& c, int& w, int& h) const;         // el directo, aunque la cámara esté en playback
    void* Miniatura(const Clip& c) const;
    const std::vector<std::string>& Luts() const { return listaLut_; }
    bool CargaCube(const std::string& ruta, std::string& nombre, std::string& err);
    int LutId(const std::string& nombre);
    bool hayImagen = false;
    void CargaFicha();                               // la ficha del rodaje se guarda entre sesiones
    void GuardaFicha();
    bool PonLogo(const std::string& ruta);           // "" lo quita
    void* Logo(int& w, int& h) const;

    static std::vector<uint8_t> Carta(int w, int h, int variante, int& rowBytes);  // r210, LogC4, niveles de vídeo

private:
    int SlotCrudo(const Camara& c) const { return (c.id == 'B' ? 1 : 0) + (c.play.empty() ? 0 : 2); }
    static int Destino(const Camara& c, int k) { return 10 + (c.id == 'B' ? 4 : 0) + k; }
    static int SlotLook(const Camara& c, int k) { return 4 + (c.id == 'B' ? 4 : 0) + k; }
    void Lee(Senal& s, int slot, int variante);
    int SalidaPara(const Look& l, const std::string& rango) const;
    void Mini(Clip& c);
    Compositor* comp_ = nullptr;
    ColorGpu* color_ = nullptr;
    std::vector<uint8_t> carta_[2];
    int cartaFila_ = 0, logoW_ = 0, logoH_ = 0;
    std::string fichaGuardada_;
    std::map<int, std::string> hecho_;               // destino -> qué se calculó (para no repetirlo)
    std::map<int, unsigned> version_;                // slot -> imágenes recibidas
    std::map<std::string, std::string> rutaLut_;
    std::map<std::string, int> idLut_;
    std::vector<std::string> listaLut_;
    std::map<std::string, std::string> hechoMini_;
    std::map<std::string, int> destMini_;
    int sigMini_ = 0;
    std::chrono::steady_clock::time_point t0_, tCarta_;
};
