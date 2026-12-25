// Piezas de la interfaz con el aspecto del boceto: etiqueta gris pequeña sobre cada control, pocos botones y tooltips.
#pragma once
#include <cmath>
#include <string>
#include <vector>

#include "imgui.h"

namespace ui {
extern float S;                       // escala (1 = 100 %)
extern ImFont *normal, *negrita;
inline float P(float v) { return std::floor(v * S + 0.5f); }
inline ImU32 C(unsigned rgb, float a = 1) { return IM_COL32(rgb >> 16 & 255, rgb >> 8 & 255, rgb & 255, (int)(a * 255)); }
inline ImVec4 V(unsigned rgb, float a = 1) { return ImVec4((rgb >> 16 & 255) / 255.f, (rgb >> 8 & 255) / 255.f, (rgb & 255) / 255.f, a); }

// Colores del boceto
constexpr unsigned kRojo = 0xe0564f;
constexpr unsigned kFondo = 0x161718, kPanel = 0x1c1e20, kBarra = 0x202224, kCaja = 0x26292c, kCampo = 0x2a2d30, kCampo2 = 0x34383c, kLinea = 0x2e3134, kTexto = 0xe3e3e3,
                   kGris = 0xa7adb3, kGris2 = 0x8d949a, kAzul = 0x3a5a80, kAzulClaro = 0x9cc4ff, kSel = 0x2c3e52, kVerde = 0x6fd38f, kAmbar = 0xf2d27a, kAcento = 0x5b9be6;

void Estilo();
struct Fuente {  // tamaño en puntos del boceto
    Fuente(float pt, bool neg = false) { ImGui::PushFont(neg ? negrita : normal, pt * S); }
    ~Fuente() { ImGui::PopFont(); }
};
struct Color {
    explicit Color(unsigned rgb) { ImGui::PushStyleColor(ImGuiCol_Text, C(rgb)); }
    ~Color() { ImGui::PopStyleColor(); }
};
struct Bot {  // opciones de un botón
    unsigned fondo = kCampo, texto = kTexto, borde = 0;
    float w = 0, h = 28, r = 4, pt = 13, margen = 12;
    bool negrita = false, transparente = false, izquierda = false;
    const char* tip = nullptr;
};
bool Boton(const char* texto, const Bot& b = {});
bool Equis(const char* id, const char* tip, float w = 24, float h = 27, unsigned color = kGris);
std::string Llano(const std::string& t);  // en minúsculas y sin tildes, para buscar
void Tip(const char* t);              // tooltip del último control
void Txt(const std::string& t, unsigned color = kTexto, float pt = 13, bool neg = false);
void TxtFila(const std::string& t, unsigned color = kTexto, float pt = 13, bool neg = false, float h = 28);  // centrado en una fila de ese alto
void TxtCorto(const std::string& t, float w, unsigned color = kTexto, float pt = 13, bool neg = false, float h = 0);  // con … si no cabe
void Parrafo(const std::string& t, unsigned color = kGris, float pt = 12);
void Rotulo(const char* t, const char* tip = nullptr);  // gris pequeña, encima del control
void Hueco(float w, float h);
void Derecha(float ancho);            // sigue en la misma línea, pegado a la derecha
// Desplegable; devuelve el índice elegido o -1. 'actual' es lo que se enseña.
int Desplegable(const char* id, const std::string& actual, const std::vector<std::string>& op, float w, float h = 30, unsigned fondo = kCampo, const char* tip = nullptr, float pt = 13);
bool Texto(const char* id, std::string& v, float w, float h = 28, const char* pista = nullptr, unsigned fondo = kCampo, ImGuiInputTextFlags f = 0);
bool Casilla(const char* id, const char* texto, bool& v, const char* tip = nullptr);
// Etiqueta a la izquierda, valor a la derecha y barra debajo. Doble clic: 'cero'.
bool Barra(const char* nombre, double& v, double min, double max, double cero, const std::string& valor, const char* tip);
// En una fila: nombre, barra, valor y ↺ para restablecer
bool BarraFila(const char* nombre, double& v, double min, double max, double cero, const std::string& valor, const char* tip, float anNombre = 88, float anValor = 56);
bool Restablece(const char* id, const char* tip, bool cambiado, float w = 22, float h = 24);  // la flecha ↺, apagada si no hay nada que restablecer
void Estrella(ImVec2 c, float r, ImU32 col);
bool BarraSola(const char* id, double& v, double min, double max, float w);  // devuelve true si cambia
int Segmentos(const char* id, const std::vector<std::string>& op, int sel, const std::vector<const char*>& tips = {}, float h = 28, bool activo = true, float w = 0);
int Pestanas(const char* id, const std::vector<std::string>& op, int sel);
void Aviso(const std::string& t, unsigned texto, unsigned fondo);
void Triangulo(ImVec2 c, bool abierto, ImU32 col);
void Banderita(ImVec2 p, ImU32 col);
struct Tarjeta {  // caja con fondo y márgenes, del alto de lo que lleva dentro
    Tarjeta(const char* id, unsigned fondo, float margen, float radio = 6, float w = 0, unsigned borde = 0);
    ~Tarjeta();
};
bool AbreDialogo(const char* id, float w);   // ventana modal centrada
bool Cabecera(const char* titulo, const std::string& sub, const char* boton, bool azul);  // la de AbreVentana; true si se pulsa el botón
std::string MinSeg(double s);
bool AbreVentana(const char* id, float w, float h);  // igual, con su cabecera y sin márgenes (Proyectos, Ajustes)
enum Dibujo { DReproducir, DPausa, DCuadroAtras, DCuadroAlante, DMarcaAtras, DMarcaAlante };
bool BotonDibujo(const char* id, Dibujo k, const char* tip, float w = 30, float h = 28, unsigned fondo = kCampo);
void Cadena(ImVec2 c, ImU32 col);            // dos eslabones: enlazado
void CierraDialogo();
}  // namespace ui
