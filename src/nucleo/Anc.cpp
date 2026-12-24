#include "Anc.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

void AncFromGump(const uint8_t* p, size_t n, std::vector<AncPacket>& out) {
    for (size_t i = 0; i + 7 <= n;) {
        if (p[i] != 0xFF) { ++i; continue; }  // relleno
        const size_t c = p[i + 5], fin = i + c + 7;
        if (fin > n) { ++i; continue; }
        unsigned suma = 0;
        for (size_t k = i + 3; k < fin - 1; ++k) suma += p[k];
        const uint8_t h = p[i + 1];
        if ((suma & 0xFF) != p[fin - 1] || !(h & 0x80)) { ++i; continue; }  // no era el principio de un paquete, o llegó mal
        if (!(h & 0x40)) {                                                  // los analógicos no interesan
            AncPacket a;
            a.did = p[i + 3];
            a.sdid = p[i + 4];
            a.y = (h & 0x20) != 0;
            a.hanc = (h & 0x10) != 0;
            a.line = (uint16_t)(((h & 0x0F) << 7) + (p[i + 2] & 0x7F));
            a.d.assign(p + i + 6, p + i + 6 + c);
            out.push_back(std::move(a));
        }
        i = fin;
    }
}

namespace {
std::string Num(double v, int dec) {  // con coma, como el resto de la interfaz
    char b[48];
    snprintf(b, sizeof(b), "%.*f", dec, v);
    std::string s = b;
    if (s.find('.') != std::string::npos) {
        while (s.back() == '0') s.pop_back();
        if (s.back() == '.') s.pop_back();
    }
    std::replace(s.begin(), s.end(), '.', ',');
    if (s[0] == '-') s.replace(0, 1, s == "-0" ? "" : "−");
    return s;
}
std::string Txt(const std::vector<uint8_t>& b, size_t o, size_t n) {
    std::string s;
    for (size_t i = o; i < o + n && i < b.size() && b[i] && b[i] != 0xFF; ++i) if (b[i] >= 32) s += (char)b[i];
    while (!s.empty() && s.back() == ' ') s.pop_back();
    while (!s.empty() && s.front() == ' ') s.erase(0, 1);
    return s;
}
}  // namespace

double AncReader::T() const { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0_).count(); }

void AncReader::Reset() {
    std::lock_guard<std::mutex> l(m_);
    s_ = SignalData();
    recVisto_ = -1;
    recVeces_ = 0;
    mensajes_.clear();
    sigue_.clear();
    red_[0] = red_[1] = Red();
    tcLtc_ = false;
}
SignalData AncReader::Data() const { std::lock_guard<std::mutex> l(m_); return s_; }
std::vector<AncKind> AncReader::Kinds() const {
    std::lock_guard<std::mutex> l(m_);
    std::vector<AncKind> r;
    for (const auto& x : tipos_) r.push_back(x.second);
    return r;
}

// Dos veces seguidas igual, para que un dato suelto que llegue mal no arranque una grabación
void AncReader::PonRec(int r, const char* marca) {
    if (r != recVisto_) { recVisto_ = r; recVeces_ = 1; return; }
    if (++recVeces_ < 2) return;
    s_.rec = r;
    s_.brand = marca;
}

int AncReader::RecAhora() const { std::lock_guard<std::mutex> l(m_); return recVisto_; }

void AncReader::Frame(const std::vector<AncPacket>& v, double fps) {
    std::lock_guard<std::mutex> l(m_);
    std::map<uint64_t, int> repes;
    for (const auto& p : v) {
        (p.hanc ? s_.hanc : s_.vanc) = true;
        // para enseñarlos: por tipo y sitio
        const uint64_t tipo = (uint64_t)p.did << 24 | (uint64_t)p.sdid << 16 | (uint64_t)(p.hanc ? 2 : 0) << 8 | (p.y ? 1 : 0);
        uint64_t clave = tipo << 16 | p.line;
        clave = clave << 8 | (uint64_t)std::min(255, repes[clave]++);  // en la misma línea puede haber varios iguales
        AncKind& k = tipos_[tipo];
        auto& previo = previo_[clave];
        if (previo != p.d) { if (!previo.empty()) ++k.changes; previo = p.d; }
        ++k.count;
        k.last = p;
        if (reg_) {
            auto& a = visto_[clave];
            if (a != p.d || p.d.empty()) {
                a = p.d;
                char b[64];
                snprintf(b, sizeof(b), "%.3f %c %c %u %02X %02X ", T(), p.hanc ? 'H' : 'V', p.y ? 'Y' : 'C', p.line, p.did, p.sdid);
                texto_ += b;
                static const char* hex = "0123456789ABCDEF";
                for (uint8_t x : p.d) { texto_ += hex[x >> 4]; texto_ += hex[x & 15]; }
                texto_ += '\n';
            }
        }
        if (p.did == 0x52 && p.sdid == 0x4D && p.d.size() >= 11) PonRec(p.d[10] >> 1 & 1, "ARRI");
        else if (p.did == 0x44 && p.sdid == 0x04) Arri(p);
        else if (p.did == 0x60 && p.sdid == 0x60 && p.d.size() >= 16) Timecode(p, fps);
    }
}

// ------------------------------------------------------------------ ARRI
// Cada paquete lleva el número de mensaje, el de orden (dos bytes, desde 1) y 230 bytes. El mensaje: clave de 16 bytes, longitud BER y valor
void AncReader::Arri(const AncPacket& p) {
    if (p.d.size() < 4) return;
    const uint8_t id = p.d[0];
    int orden = p.d[1] << 8 | p.d[2];
    if (p.d[2] == 0) orden = p.d[1];  // por si va al revés
    auto& b = mensajes_[id];
    int& s = sigue_[id];
    if (orden == 1) { b.clear(); s = 1; }
    if (orden != s || s == 0) { s = 0; return; }  // falta uno: se espera al siguiente
    ++s;
    b.insert(b.end(), p.d.begin() + 3, p.d.end());
    static const uint8_t clave[13] = {0x06, 0x0E, 0x2B, 0x34, 0x02, 0x05, 0x01, 0x0D, 0x0E, 0x17, 0, 0, 0};
    if (b.size() < 20) return;
    if (memcmp(b.data(), clave, sizeof(clave)) || b[13] != 0x11) { s = 0; return; }  // el LUT u otra cosa
    size_t largo = b[16], ini = 17;
    if (largo & 0x80) {
        const size_t n = largo & 0x7F;
        largo = 0;
        for (size_t i = 0; i < n && ini < b.size(); ++i) largo = largo << 8 | b[ini++];
    }
    if (largo < 0x700 || largo > 65536) { s = 0; return; }
    if (b.size() < ini + largo) return;
    ArriBloque(std::vector<uint8_t>(b.begin() + ini, b.begin() + ini + largo));
    s = 0;
}

void AncReader::ArriBloque(const std::vector<uint8_t>& b) {
    // El documento no dice en qué orden van los bytes: el ancho de la imagen lo aclara
    auto lee = [&](size_t o, bool menor) { uint32_t v = 0; for (int i = 0; i < 4; ++i) v |= (uint32_t)b[o + i] << (menor ? 8 * i : 24 - 8 * i); return v; };
    auto ancho = [&](bool menor) { const uint32_t w = lee(0x14, menor); return w >= 720 && w <= 8192; };
    if (!ancho(true) && !ancho(false)) return;
    const bool menor = ancho(true);
    auto U = [&](size_t o) { return lee(o, menor); };
    auto I = [&](size_t o) { return (int32_t)lee(o, menor); };
    auto F = [&](size_t o) { const uint32_t u = U(o); float f; memcpy(&f, &u, 4); return (double)f; };
    auto H = [&](size_t o) { return menor ? b[o] | b[o + 1] << 8 : b[o] << 8 | b[o + 1]; };
    std::map<std::string, std::string> d;
    auto pon = [&](const char* k, const std::string& v) { if (!v.empty()) d[k] = v; };
    const uint32_t ei = U(0x74), wb = U(0x5C), sen = U(0x1A0), pf = U(0x1A4), obt = U(0x190), serie = U(0x170);
    if (ei >= 50 && ei <= 25600) pon("ei", std::to_string(ei));
    if (wb >= 1000 && wb <= 20000) pon("wb", std::to_string(wb) + " K");
    const double tinte = std::abs((double)I(0x60)) <= 100 ? I(0x60) : F(0x60);
    if (std::fabs(tinte) <= 100) pon("tint", Num(tinte, 1));
    if (sen >= 100 && sen <= 1000000) pon("fps", Num(sen / 1000.0, 3));
    static const char* fp[] = {"23,98", "24", "25", "29,97", "30"};
    if (pf < 5) pon("pfps", fp[pf]);
    if (obt >= 10 && obt <= 3600) pon("obt", Num(obt / 10.0, 1) + "°");
    if (serie && serie < 100000000) pon("serie", std::to_string(serie));
    const int nd = H(0x388), den = H(0x38A);
    if (nd >= 0 && nd < 64 && den < 10000) pon("nd", nd == 0 && den == 0 ? "0" : Num(den / 1000.0, 1));
    pon("lens", Txt(b, 0x398, 32));
    if (I(0x37C) > 0 && I(0x37C) < 5000000) pon("focal", Num(I(0x37C) / 1000.0, 1) + " mm");
    int32_t ap = I(0x384);
    if (std::abs((double)ap) > 40000) ap = (int16_t)H(0x384);
    if (ap >= 0 && ap <= 20000) pon("stop", "T" + Num(std::pow(2.0, (ap / 1000.0 - 1) / 2), 1));
    const int32_t foco = I(0x378);
    const uint32_t uni = U(0x374);
    if (foco == -1) pon("foco", "∞");
    else if (foco > 0 && foco < 100000000) pon("foco", uni == 0 ? Num(foco / 12000.0, 2) + " ft" : Num(foco / 1000.0, 2) + " m");
    const uint32_t sl = U(0x380);
    if (sl && sl != 0xFFFFFFFF) pon("slen", std::to_string(sl));
    const double px = F(0xC4);
    if (px > .5 && px < 3) pon("desq", Num(px, 2) + "x");
    pon("fw", Txt(b, 0x2E0, 24));
    pon("lutcam", Txt(b, 0xCC, 32));
    pon("mod", Txt(b, 0x2F8, 20));
    const std::string cam = Txt(b, 0x178, 4);
    if (cam.size() == 1 && cam[0] >= 'A' && cam[0] <= 'Z') pon("camletra", cam);
    pon("reel", Txt(b, 0x6B0, 11).empty() ? Txt(b, 0x4F8, 8) : Txt(b, 0x6B0, 11));
    std::string clip = Txt(b, 0x6BB, 34);
    if (clip.size() < 8) clip = Txt(b, 0x698, 24);
    s_.clip = clip.size() >= 8 ? clip : "";
    s_.d = d;
    if (s_.brand.empty()) s_.brand = "ARRI";
}

// ------------------------------------------------------------------ timecode (y RED, que lo mete todo ahí)
void AncReader::Timecode(const AncPacket& p, double fps) {
    uint8_t n[16];
    int dbb1 = 0;
    for (int i = 0; i < 16; ++i) { n[i] = p.d[i] >> 4; if (i < 8) dbb1 |= (p.d[i] >> 3 & 1) << i; }
    const bool ltc = dbb1 == 0;
    if (tcLtc_ && !ltc) return;  // si llegan los dos, el LTC
    tcLtc_ = tcLtc_ || ltc;
    const int ff = n[0] + 10 * (n[2] & 3), ss = n[4] + 10 * (n[6] & 7), mm = n[8] + 10 * (n[10] & 7), hh = n[12] + 10 * (n[14] & 3);
    if (n[0] < 10 && n[4] < 10 && n[8] < 10 && n[12] < 10 && ss < 60 && mm < 60 && hh < 24) {
        char b[16];
        snprintf(b, sizeof(b), "%02d:%02d:%02d%c%02d", hh, mm, ss, n[2] & 4 ? ';' : ':', ff);
        s_.timecode = b;
    }
    const uint8_t g[8] = {n[1], n[3], n[5], n[7], n[9], n[11], n[13], n[15]};
    PruebaRed(red_[0], g);
    (void)fps;
}
void AncReader::UserBits(uint32_t v, double fps) {
    std::lock_guard<std::mutex> l(m_);
    uint8_t a[8], b[8];
    for (int i = 0; i < 8; ++i) { a[i] = v >> (4 * i) & 15; b[7 - i] = a[i]; }  // no está claro en qué extremo va el primer grupo
    PruebaRed(red_[0], a);
    PruebaRed(red_[1], b);
    if (reg_) {
        auto& u = visto_[~0ull];
        const std::vector<uint8_t> x = {(uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v};
        if (u != x) { u = x; char t[64]; snprintf(t, sizeof(t), "%.3f U - 0 00 00 %08X\n", T(), v); texto_ += t; }
    }
    (void)fps;
}
// Los dos bloques se alternan cuadro a cuadro. Unos user bits cualesquiera no hacen eso ni dan una fecha válida: así no se confunden
void AncReader::PruebaRed(Red& r, const uint8_t g[8]) {
    const int mi = g[4] & 1;
    if (r.mi >= 0) r.alternos = mi != r.mi ? std::min(r.alternos + 1, 100) : std::max(0, r.alternos - 1);
    r.mi = mi;
    memcpy(r.bloque[mi], g, 8);
    r.hay[mi] = true;
    if (!r.hay[0] || !r.hay[1] || r.alternos < 6) return;
    const uint8_t *a = r.bloque[0], *b = r.bloque[1];
    const int letra = (a[4] >> 3 & 1) * 16 + a[7], dia = (a[4] >> 2 & 1) * 16 + a[6], mes = a[5];
    const int w1 = (b[5] >> 2 & 3) * 16 + b[7], w2 = (b[5] & 3) * 16 + b[6];
    for (int i : {1, 2, 3}) if (a[i] > 9 || b[i] > 9) return;
    if (letra > 25 || dia < 1 || dia > 31 || mes < 1 || mes > 12 || w1 > 35 || w2 > 35) return;
    auto c = [](int v) { return (char)(v < 10 ? '0' + v : 'A' + v - 10); };
    char t[32];
    snprintf(t, sizeof(t), "%c%d%d%d_C%d%d%d_%02d%02d%c%c", 'A' + letra, a[3], a[2], a[1], b[3], b[2], b[1], mes, dia, c(w1), c(w2));
    s_.clip = t;
    s_.d["reel"] = std::string(t, 4);
    s_.d["camletra"] = std::string(1, t[0]);
    PonRec(g[0] >> 3 & 1, "RED");
}

// ------------------------------------------------------------------ registro
void AncReader::EmpiezaRegistro(const std::string& cab) {
    std::lock_guard<std::mutex> l(m_);
    reg_ = true;
    visto_.clear();
    t0_ = std::chrono::steady_clock::now();
    texto_ = cab;
}
void AncReader::ParaRegistro() { std::lock_guard<std::mutex> l(m_); reg_ = false; }
bool AncReader::Registrando() const { std::lock_guard<std::mutex> l(m_); return reg_; }
void AncReader::Marca(const std::string& t) {
    std::lock_guard<std::mutex> l(m_);
    if (!reg_) return;
    char b[32];
    snprintf(b, sizeof(b), "%.3f # ", T());
    texto_ += b + t + "\n";
}
std::string AncReader::SacaRegistro() { std::lock_guard<std::mutex> l(m_); std::string t; t.swap(texto_); return t; }
