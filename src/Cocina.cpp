// Exportar en segundo plano: lo que necesita la GPU (LUT, CLF, imágenes) o leer un vídeo, y los originales de cámara para los AMF.
#include <algorithm>
#include <chrono>
#include <cmath>

#include "Carpeta.h"
#include "Exportar.h"
#include "Guardado.h"
#include "Importar.h"
#include "Motor.h"
#include "Platform.h"
#include "nucleo/FileInput.h"

namespace {
constexpr int kEntrada = 17, kGrid = 960, kSale = 961;  // ranuras de la GPU solo para esto
std::string May(std::string s) { for (char& c : s) if (c >= 'a' && c <= 'z') c -= 32; return s; }
bool Video(const std::string& e) {
    for (const char* x : {".MXF", ".MOV", ".MP4", ".M4V", ".ARI", ".ARX", ".R3D", ".BRAW", ".DNG", ".CRM", ".RMF", ".MKV", ".MTS", ".NEV"}) if (e == x) return true;
    return false;
}
}  // namespace

struct Motor::Encargo {
    std::vector<Archivo> v;
    Proyecto pr;                      // una copia: se puede seguir trabajando mientras se exporta
    std::vector<const Clip*> clips;
    std::string carpeta, err;
    Cocina k;
    std::atomic<size_t> hechos{0};
    std::atomic<bool> fin{false}, para{false};
    std::vector<std::pair<std::string, std::string>> copiados;  // junto a los originales: clip y ruta
    int ajenos = 0;                   // ya había otro AMF que no es nuestro
    std::thread hilo;
};

Motor::Motor() = default;
Motor::~Motor() { Cierra(); }

// Deja listas las transformaciones de esos pasos sin coger la GPU: preparar una ODT tarda, y las salidas tienen que seguir
bool Motor::Dispon(const std::vector<PasoColor>& ps, std::string& err) {
    for (const auto& p : ps) if (p.tipo == PasoColor::Transforma && !color_->Lista(p.id) && !color_->Prepara(p.id, err)) return false;
    return true;
}
bool Motor::CocinaLut(const std::vector<PasoColor>& ps, int n, Lut3D& l, std::string& err) {
    if (!Dispon(ps, err)) return false;
    std::vector<float> g((size_t)n * n * n * 3), r;
    for (int b = 0; b < n; ++b) for (int v = 0; v < n; ++v) for (int x = 0; x < n; ++x) {
        float* p = &g[((size_t)(b * n + v) * n + x) * 3];
        p[0] = x / (n - 1.f); p[1] = v / (n - 1.f); p[2] = b / (n - 1.f);
    }
    l = Lut3D();
    l.size = n;
    if (ps.empty()) { l.rgb = g; return true; }
    int w = 0, h = 0;
    std::lock_guard<std::mutex> lk(gpu);
    if (!color_->Sube(g.data(), n * n, n, kGrid) || !color_->Procesa(color_->Textura(kGrid), n * n, n, ps, kSale, err) || !color_->Lee(kSale, r, w, h) || r.size() != g.size()) { if (err.empty()) err = "la GPU no ha podido calcular el LUT"; return false; }
    color_->Libera(kGrid);
    color_->Libera(kSale);
    l.rgb = std::move(r);
    return true;
}
bool Motor::Fotograma(const Clip& c, double t, int ancho, const std::vector<PasoColor>& ps, ImagenF& im, std::string& err, const Zona& z) {
    const auto d = OpenMediaFile(c.archivo, err);
    DecodedFrame f;
    if (!d) return false;
    if (!d->IsStill()) d->Seek(c.in + t);
    if (!d->Next(f) && (d->Seek(c.in), !d->Next(f))) { err = "no se puede leer el vídeo"; return false; }
    if (!Dispon(ps, err)) return false;
    const int w = std::min((int)std::lround(ancho / z.w) & ~1, f.w & ~1), h = std::max(2, (int)std::lround((double)f.h * w / f.w));
    std::vector<float> r;
    int rw = 0, rh = 0;
    {
        std::lock_guard<std::mutex> lk(gpu);
        if (!comp_->UploadInput(kEntrada, f.data.data(), f.w & ~1, f.h, f.rowBytes, false, f.fmt, c.full)) { err = "la imagen no cabe en la GPU"; return false; }
        void* x = comp_->AcquireInputTexture(kEntrada);
        const bool ok = color_->Procesa(x, w, h, ps, kSale, err);
        comp_->ReleaseTexture(x);
        if (!ok || !color_->Lee(kSale, r, rw, rh)) return false;
        color_->Libera(kSale);
    }
    im = {rw, rh, std::move(r)};
    Recorta(im, z);
    return true;
}

bool Motor::ExportaMarcas(const std::vector<std::string>& clips, const OpcionesMarcas& o) {
    OpcionesExportar x;
    x.carpeta = carpeta::En("Exportar/Marcas");
    return Exporta(clips, x, &o);
}
bool Motor::Exporta(const std::vector<std::string>& clips, const OpcionesExportar& o, const OpcionesMarcas* marcas) {
    if (encargo_) return false;
    encargo_ = std::make_unique<Encargo>();
    Encargo& e = *encargo_;
    e.pr = pr;
    e.pr.llegados.clear();
    for (auto& c : e.pr.clips) c.zona = ZonaClip(c);
    for (const auto& id : clips) if (const Clip* c = e.pr.Busca(id)) e.clips.push_back(c);
    e.carpeta = o.carpeta;
    CocinaDe(e.k);
    std::map<std::string, int> minis;
    for (const auto& c : pr.clips) { auto i = destMini_.find(c.id); if (i != destMini_.end()) minis[c.id] = i->second; }
    auto sdr = [](const Look& l) {
        for (const auto& q : l.salidas) if (SalidaCorta(NodoDeSalida(l, q)).find("HDR") == std::string::npos) return q;
        return l.salidas[0];
    };
    e.k.foto = [this, sdr, k = &e.k](const Clip& c, double t, bool log, const Zona& z, ImagenF& im, std::string& err) {
        if (c.archivo.empty()) { err = "no tiene vídeo"; return false; }
        return Fotograma(c, t, 1 << 15, log ? std::vector<PasoColor>() : PasosDe(c.look, sdr(c.look), 0, k->id), im, err, z);
    };
    e.k.cuadro = [this, sdr, k = &e.k, minis, conMenu = pr.menuFotos == 1](const Clip& c, double t, int ancho, bool mini, Imagen8& im, std::string& err) {
        const Zona z = conMenu ? Zona() : c.zona;
        ImagenF q;
        if (!c.archivo.empty() && Fotograma(c, t, ancho, PasosDe(c.look, sdr(c.look), 0, k->id), q, err, z)) { im = A8(q); return true; }
        const auto i = minis.find(c.id);
        if (!mini || i == minis.end()) { if (err.empty()) err = "no tiene vídeo"; return false; }
        std::vector<float> r;
        std::lock_guard<std::mutex> lk(gpu);
        if (!color_->Lee(i->second, r, q.w, q.h)) return false;
        q.rgb = std::move(r);
        Recorta(q, z);
        im = A8(q);
        return true;
    };
    const std::string logo = pr.logo;
    e.k.logo = [this, logo](Imagen8& im) {
        Clip c;
        ImagenF q;
        std::string err;
        c.archivo = logo;
        if (logo.empty() || !Fotograma(c, 0, 600, {}, q, err)) return false;
        im = A8(q);
        return true;
    };
    std::vector<std::string> notas;
    e.v = marcas ? PreparaMarcas(e.pr, e.clips, *marcas, &e.k) : PreparaExportar(e.pr, e.clips, o, notas, &e.k);
    e.hilo = std::thread([&e, amigos = pr.amfCopiados] {
        carpeta::CreaTodas(e.carpeta);
        for (const auto& a : e.v) {
            if (e.para) break;
            if (!a.clip.empty() && carpeta::Existe(a.nombre) && !amigos.count(a.nombre)) { ++e.ajenos; ++e.hechos; continue; }  // no es nuestro: no se pisa
            std::string err;
            if (EscribeUno(a, e.carpeta, err)) { if (!a.clip.empty()) e.copiados.push_back({a.clip, a.nombre}); }
            else if (e.err.empty()) e.err = err;
            ++e.hechos;
        }
        e.fin = true;
    });
    return true;
}
void Motor::CocinaDe(Cocina& k) {
    std::map<std::string, int> ids;
    std::map<std::string, std::string> rutas = rutaLut_;
    for (const auto& c : pr.clips) for (const auto& n : c.look.nodos) if (n.t == Nodo::Lut && !n.nombre.empty()) ids[n.nombre] = LutId(n.nombre);
    k.id = [ids](const std::string& n) { auto i = ids.find(n); return i == ids.end() ? -1 : i->second; };
    k.cargado = [rutas](const std::string& n, Lut3D& l) { std::string e; auto i = rutas.find(n); return i != rutas.end() && LoadCube(i->second, l, e); };
    k.lut = [this](const std::vector<PasoColor>& ps, int n, Lut3D& l, std::string& err) { return CocinaLut(ps, n, l, err); };
    k.davinciSalida = pr.ocfHdr;
    k.originales = originales;
}
void Motor::SigueExportando() {
    if (rastreo_ && rastreo_->fin) { ocf_.swap(rastreo_->v); rastreo_.reset(); hayOcf = true; EmparejaOriginales(); }
    if (!encargo_) return;
    Encargo& e = *encargo_;
    if (!e.fin) { if (e.v.size() > 1) aviso = "Exportando: " + std::to_string(e.hechos) + " de " + std::to_string(e.v.size()); return; }
    e.hilo.join();
    size_t amf = 0;
    for (const auto& c : e.copiados) { pr.amfCopiados[c.second] = c.first; amf += c.second.size() > 4 && c.second.compare(c.second.size() - 4, 4, ".amf") == 0; }
    size_t n = 0;
    for (const auto& a : e.v) n += a.clip.empty();
    std::string t = n ? std::to_string(n) + (n == 1 ? " archivo en " : " archivos en ") + carpeta::Bonita(e.carpeta) : "";
    if (amf) t += (t.empty() ? "" : ". ") + std::to_string(amf) + (amf == 1 ? " AMF copiado junto a su original" : " AMF copiados junto a sus originales") + ". En DaVinci: Automatically Link AMF › All Clips";
    if (e.ajenos) t += (t.empty() ? "" : ". ") + std::to_string(e.ajenos) + (e.ajenos == 1 ? " original ya tenía un AMF o un CLF" : " originales ya tenían un AMF o un CLF") + " que no es de este programa, y no se ha tocado";
    aviso = t;
    error.clear();
    if (!e.err.empty()) error = "No se ha podido exportar todo: " + e.err;
    else if (n && !prueba) plat::OpenFolder(e.carpeta);
    encargo_.reset();
    guardaYa = true;
}
void Motor::ParaExportar() {
    if (!encargo_) return;
    encargo_->para = true;
    encargo_->hilo.join();
    encargo_.reset();
}

// ------------------------------------------------------------------ los originales de cámara
void Motor::BuscaOriginales() {
    originales.clear();
    hayOcf = false;
    if (rastreo_) rastreo_->para = true;  // si se elige otra carpeta a mitad, manda la nueva
    rastreo_.reset();
    if (pr.ocf.empty()) return;
    rastreo_ = std::make_shared<Rastreo>();
    std::thread([b = rastreo_, raiz = pr.ocf, sub = May(pr.ocfSub)] {
        // en orden: carpeta y si ya se está dentro de la subcarpeta buscada
        std::vector<std::pair<std::string, bool>> q = {{raiz, sub.empty() || May(raiz.substr(raiz.find_last_of("/\\") + 1)) == sub}};
        for (size_t i = 0; i < q.size() && q.size() < 200000 && !b->para; ++i) {
            const auto d = q[i];
            for (const auto& c : carpeta::Lista(d.first)) {
                if (c.carpeta) {
                    if (c.enlace || c.nombre[0] == '$' || c.nombre == "System Volume Information") continue;  // un enlace puede dar vueltas sin fin; las otras son de Windows
                    q.push_back({d.first + "/" + c.nombre, d.second || May(c.nombre) == sub});
                    continue;
                }
                const size_t p = c.nombre.find_last_of('.');
                if (d.second && p != std::string::npos && Video(May(c.nombre.substr(p)))) b->v.push_back({d.first, c.nombre.substr(0, p), c.nombre.substr(p)});
            }
        }
        b->fin = true;
    }).detach();
}
bool Motor::BuscandoOriginales() const { return rastreo_ != nullptr; }
void Motor::EmparejaOriginales() {
    originales.clear();
    std::map<std::string, const Original*> exacto;
    for (const auto& o : ocf_) exacto.insert({May(o.nombre), &o});
    auto sinParte = [](const std::string& n) {  // RED parte un clip en trozos: …_001, …_002
        const size_t k = n.size();
        return k > 4 && n[k - 4] == '_' && n.find_first_not_of("0123456789", k - 3) == std::string::npos ? n.substr(0, k - 4) : n;
    };
    for (const auto& c : pr.clips) {
        const std::string id = May(c.Nombre());
        auto i = exacto.find(id);
        if (i != exacto.end()) { originales[c.id] = *i->second; continue; }
        const Original* uno = nullptr;  // el nombre puesto a mano está incompleto: vale si solo hay un original que empiece así
        bool varios = false;
        for (const auto& o : ocf_) {
            const std::string n = May(o.nombre);
            if (n.compare(0, id.size(), id) != 0 && !MismoClip(id, n)) continue;
            if (!uno) uno = &o;
            else if (sinParte(May(uno->nombre)) != sinParte(n)) varios = true;
            else if (n < May(uno->nombre)) uno = &o;
        }
        if (uno && !varios) originales[c.id] = *uno;
    }
}
std::vector<std::string> Motor::AmfDe(const std::vector<std::string>& clips) const {
    std::vector<std::string> r;
    for (const auto& a : pr.amfCopiados) if (std::find(clips.begin(), clips.end(), a.second) != clips.end()) r.push_back(a.first);
    return r;
}
void Motor::QuitaAmf(const std::vector<std::string>& clips) {
    int n = 0, mal = 0;
    for (const auto& r : AmfDe(clips)) {
        if (carpeta::Existe(r) && !carpeta::Borra(r)) { ++mal; continue; }
        const size_t b = r.find_last_of("/\\");
        if (!carpeta::Existe(r) && !carpeta::EsCarpeta(r.substr(0, b))) { ++mal; continue; }  // el disco no está conectado: se sigue recordando
        n += r.compare(r.size() - 4, 4, ".amf") == 0;
        pr.amfCopiados.erase(r);
    }
    aviso = std::to_string(n) + (n == 1 ? " AMF quitado" : " AMF quitados") + " de los originales" + (mal ? ". " + std::to_string(mal) + " no se han podido quitar: ¿está conectado el disco?" : "");
    guardaYa = true;
}
