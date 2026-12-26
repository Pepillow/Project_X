// Lee el texto que la cámara escribe en su imagen: si graba, el nombre del clip y los datos que se quieran. Todo en este ordenador, con el
// lector de PaddleOCR (Apache 2.0) sobre ONNX Runtime (MIT), que van en la carpeta «lector» y se cargan al usarlos la primera vez.
// Primero se busca cada cosa en toda la imagen, y después solo se lee su recuadro. Aparte, en su hilo: la imagen y la grabación no esperan.
#pragma once
#include <condition_variable>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

struct Caja { float x = 0, y = 0, w = 0, h = 0; bool mano = false; };  // de 0 a 1; mano: la ha puesto el DIT
using Cajas = std::map<std::string, Caja>;                              // "rec", "clip" y los campos de siempre: "ei", "nd"…
struct ImagenBgr { int w = 0, h = 0; std::vector<uint8_t> d; };

// ---- lo que se entiende de un texto
std::string NombreLeido(const std::string& t, bool red = false);  // «A_0012 C006» -> "A_0012C006"; vacío si no tiene forma de nombre de clip
int RecLeido(const std::string& t);                               // 1 REC, 0 STBY, −1 otra cosa
std::string DatoLeido(const std::string& campo, const std::string& t);  // el valor de un campo si su etiqueta está en el texto, escrito como los que llegan por SDI
const std::vector<std::string>& CamposLeidos();                   // los que se saben buscar

class Lector {
public:
    struct Linea { std::string t; float x, y, w, h, fe; };
    struct Pedido {
        char cam = 0;
        bool busca = false;                  // en toda la imagen; si no, en cada recuadro
        bool red = false;                    // RED separa el reel y el clip
        double t = 0;                        // de cuándo es la imagen
        std::vector<std::string> que;        // lo que hay que buscar
        std::vector<std::pair<std::string, ImagenBgr>> im;  // un trozo por recuadro, o la imagen entera
    };
    struct Respuesta { char cam = 0; bool busca = false; double t = 0, ms = 0; std::map<std::string, std::string> v; Cajas c; };  // v: el valor ya entendido, vacío si no
    Lector() = default;
    ~Lector();
    static bool Hay();                       // están los archivos
    bool Libre();                            // no tiene nada pendiente
    void Pide(Pedido p);
    bool Toma(Respuesta& r);
    std::string Error();
    // para las pruebas, en el mismo hilo
    bool Lee(const ImagenBgr& im, std::string& t, float& fe, std::string& err);
    bool Todo(const ImagenBgr& im, std::vector<Linea>& v, std::string& err);
    static void Encuentra(const std::vector<Linea>& v, const std::vector<std::string>& que, bool red, Respuesta& r);

private:
    struct Motor_;
    bool Carga(std::string& err);
    void Hilo();
    Motor_* m_ = nullptr;
    std::mutex mu_, usa_;
    std::condition_variable cv_;
    std::deque<Pedido> cola_;
    std::deque<Respuesta> hecho_;
    bool fin_ = false, ocupado_ = false;
    std::string error_;
    std::thread hilo_;
};
