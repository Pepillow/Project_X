// Cadena de color en la GPU: cada paso es una pasada a pantalla completa en 32 bits por canal, exacta en cada píxel (nada
// se cocina en un LUT salvo los LUT 3D que ponga el usuario). Las IDT y ODT son shaders generados con OpenColorIO
// (herramientas/color/hacer.py -> recursos/color.pak). Direct3D 11 en ColorD3D11.cpp y Metal en ColorMetal.mm.
#pragma once
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

struct Lut3D;

// CDL ya unido: slope, offset, power y saturación (ASC CDL, luma Rec 709).
struct Cdl {
    double s[3] = {1, 1, 1}, o[3] = {0, 0, 0}, p[3] = {1, 1, 1}, sat = 1;
    bool Neutro() const;
};

struct PasoColor {
    enum Tipo { Transforma, CdlP, Lut, Copia, Rgb, Hue } tipo = Copia;
    std::string id;          // Transforma: "idt/ARRI LogC4", "odt/2.0 · SDR 100 nits · Rec 709"... Curvas: sus puntos
    Cdl cdl;                 // CdlP
    bool recorta = false;    // CdlP: recorta a 0..1 antes del power (CDL en log); en ACEScct no se recorta
    int lut = -1;            // Lut: identificador de CreaLut
    std::shared_ptr<const std::vector<float>> tabla;  // Rgb y Hue: 2 filas de kTablaCurvas x 4 (Curvas.cpp)
    float escala = 1;        // Hue: saturación que vale 1 en la curva. Lut: cuánto se mezcla con la imagen de antes
};
constexpr int kTablaCurvas = 1024;

// recursos/color.pak
class ColorPaquete {
public:
    struct Tabla { std::string nombre, muestreo; int w = 0, h = 0, canales = 1; bool lineal = false; std::vector<float> v; };
    bool Carga(const std::string& ruta, std::string& err);
    bool Tiene(const std::string& n) const { return b_.count(n) != 0; }
    const std::string& Texto(const std::string& n) const;
    std::vector<float> Floats(const std::string& n) const;
    std::vector<std::string> Lineas(const std::string& n) const;
    std::vector<Tabla> Tablas(const std::string& id) const;

private:
    std::unordered_map<std::string, std::string> b_;
};

class ColorGpu {
public:
    virtual ~ColorGpu() = default;
    virtual bool Init(const ColorPaquete& p, void* dev, void* cola, std::string& err) = 0;
    // Prepara (compila) una IDT u ODT; Procesa lo hace solo la primera vez que se usa.
    // Se puede llamar desde otro hilo: compilar una ODT tarda, y mientras tanto la salida tiene que seguir.
    virtual bool Prepara(const std::string& id, std::string& err) = 0;
    virtual bool Lista(const std::string& id) = 0;   // ya preparada (o no se puede preparar)
    // Una vez por cuadro de la interfaz: suelta las imágenes que ya no se usan (la interfaz pudo quedarse con ellas).
    virtual void Recicla() = 0;
    virtual int CreaLut(const Lut3D& l, std::string& err) = 0;
    virtual void BorraLut(int id) = 0;
    // Aplica los pasos a 'src' (textura de la interfaz: ImTextureID de la plataforma) y deja el resultado en 'destino'
    // (RGBA16F, w x h). Si el destino es más pequeño que la imagen, la reduce promediando (miniaturas).
    virtual bool Procesa(void* src, int w, int h, const std::vector<PasoColor>& pasos, int destino, std::string& err) = 0;
    // Imagen RGB de 32 bits por canal desde la memoria, como destino (cartas y pruebas).
    virtual bool Sube(const float* rgb, int w, int h, int destino) = 0;
    virtual bool Lee(int destino, std::vector<float>& rgb, int& w, int& h) = 0;
    virtual void Libera(int destino) = 0;
    virtual bool Hay(int destino) const = 0;
    virtual void* Textura(int destino) const = 0;  // para la interfaz (ImTextureID)
    virtual void* Nativa(int destino) const = 0;   // ID3D11Texture2D* / id<MTLTexture>, para Compositor::SetExternalInput
};
std::unique_ptr<ColorGpu> CreaColorGpu();
