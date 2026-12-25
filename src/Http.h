// HTTP y WebSocket sobre Tcp: lo que hablan las cámaras y los routers. Sin cifrar, porque ninguno lo hace.
#pragma once
#include <functional>
#include <map>
#include <string>

#include "Red.h"

class Http {
public:
    Http() = default;
    Http& operator=(const Http& o) { maquina_ = o.maquina_; puerto_ = o.puerto_; usuario_ = o.usuario_; clave_ = o.clave_; reto_ = o.reto_; galleta_ = o.galleta_; Cierra(); return *this; }  // el mismo sitio y la misma sesión, por otra conexión
    struct Respuesta { int codigo = 0; std::map<std::string, std::string> cab; std::string cuerpo; };  // cabeceras, en minúsculas
    // sitio: «192.168.1.20», «192.168.1.20:8080» o «camara.local»
    void Sitio(const std::string& sitio, int puerto = 80);
    void Clave(const std::string& usuario, const std::string& clave) { usuario_ = usuario; clave_ = clave; }  // con HTTP Digest
    // Devuelve true si ha contestado algo, sea el código que sea. 'sigue': para dejarlo a medias si hay que cerrar
    bool Pide(const std::string& metodo, const std::string& ruta, const std::string& cuerpo, const std::string& tipo, int ms, Respuesta& r, std::string& err, const std::function<bool()>& sigue = nullptr);
    void Cierra() { t_.Cierra(); }
    const std::string& Maquina() const { return maquina_; }
    int Puerto() const { return puerto_; }

private:
    bool Una(const std::string& metodo, const std::string& ruta, const std::string& cuerpo, const std::string& tipo, const std::string& mas, int ms, Respuesta& r, std::string& err, const std::function<bool()>& sigue);
    Tcp t_;
    std::string maquina_, usuario_, clave_, reto_, resto_, galleta_;
    int puerto_ = 80, cuenta_ = 0;
};
std::string Md5(const std::string& s);          // en hexadecimal

class WebSocket {
public:
    bool Conecta(const std::string& maquina, int puerto, const std::string& ruta, int ms, std::string& err);
    bool Manda(const std::string& d, bool texto);
    int Recibe(std::string& d, int ms);          // 1: un mensaje entero; 0: nada en ese tiempo; −1: se ha cortado
    void Cierra();
    bool Abierto() const { return t_.Abierta(); }
    bool Atiende(Tcp& oye, int ms, const std::string& cuerpo = "");  // el otro extremo, para las cámaras simuladas. Lo que contesta a una petición normal

private:
    bool Trama(int op, const std::string& d);
    Tcp t_;
    std::string b_, medio_;
    bool servidor_ = false;
};
