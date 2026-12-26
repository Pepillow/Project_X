#include "Layouts.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <set>

#include "nucleo/FalseColor.h"
#include "nucleo/Scopes.h"

namespace {
constexpr int kSlot0 = 600;  // ranuras del compositor para leyendas y retículas

std::string Firma(const FcScale& s, const InputConfig& in) {
    const FcLimits l = FcInputLimits(in);
    char b[256];
    snprintf(b, sizeof(b), "%d|%d|%d|%.6f %.6f %.6f %.6f|%.6f|%d|%d|%.5f|%d|%.5f|", in.curve, in.ei, in.fullLevels ? 1 : 0, l.clipV, l.clipCh[0], l.clipCh[1], l.clipCh[2], l.floorV,
             s.stops ? 1 : 0, s.clipOn ? 1 : 0, s.clipMargin, s.floorOn ? 1 : 0, s.floorMargin);
    std::string r = b;
    for (const FcBand& x : s.bands) {
        snprintf(b, sizeof(b), "%.6g %.6g %.3f %.3f %.3f %d %.3f;", x.lo, x.hi, x.rgb[0], x.rgb[1], x.rgb[2], (x.blend ? 1 : 0) + (x.gray ? 2 : 0) + (x.fromClip ? 4 : 0), x.blendW);
        r += b;
    }
    return r;
}
std::string Clave(int input, const std::string& e, const InputConfig& in) { return std::to_string(input) + "|" + e + (FcCurveIsLog(in.curve) ? "" : "|look"); }
}  // namespace

InputConfig EnRec709(const InputConfig& in) {
    InputConfig v = in;
    v.curve = v.camera = 0;
    v.mode = v.fullLevels = false;
    v.measures.clear();
    return v;
}
InputConfig Recortada(const LayerConfig& l, const Zona& z, int menu) {
    InputConfig r;
    if (z.Hay() && l.kind != 1 && (l.kind == 2 || menu == 1 || (menu == 0 && l.sinMenu))) { r.crop[0] = z.x; r.crop[1] = z.y; r.crop[2] = z.w; r.crop[3] = z.h; }
    return r;
}
std::string EscalaFc(const AppConfig& c, const LayerConfig& l, const InputConfig& in) {
    if (FcCurveIsLog(in.curve)) return FcFindScale(c, l.fc) ? l.fc : c.fcDefaultStops;
    const FcScale* s = FcFindScale(c, l.fcIre);
    return s && !s->stops ? l.fcIre : c.fcDefaultIre;
}
std::vector<LayerConfig> SoloCapa(const std::vector<LayerConfig>& layers, int id) {
    const int i = id ? LayerIndexById(layers, id) : -1;
    if (i < 0 || layers[i].parent) return layers;
    LayoutConfig t;
    t.layers = {layers[i]};
    LayerConfig& s = t.layers[0];
    s.cell[0] = s.cell[1] = 0;
    s.cell[2] = s.cell[3] = 1;
    s.hidden = false;
    for (const LayerConfig& k : layers)
        if (k.parent == id) t.layers.push_back(k);
    SyncSubLayers(t);
    return t.layers;
}
std::vector<LayoutConfig> LayoutsDeFabrica() {
    auto capa = [](int id, int in, float x, float y, float w, float h, int scope = -1) {
        LayerConfig l;
        l.id = id;
        l.input = in;
        l.cell[0] = x; l.cell[1] = y; l.cell[2] = w; l.cell[3] = h;
        if (scope >= 0) { l.kind = 2; l.scope.type = scope; }
        return l;
    };
    const float t = 1 / 3.f;
    std::vector<LayoutConfig> v(5);
    v[0].name = "A | B";
    v[0].layers = {capa(2, 1, .5f, 0, .5f, 1), capa(1, 0, 0, 0, .5f, 1)};
    v[0].autoLayout = true;
    v[1].name = "A";
    v[1].layers = {capa(1, 0, 0, 0, 1, 1)};
    v[2].name = "B";
    v[2].layers = {capa(1, 1, 0, 0, 1, 1)};
    v[3].name = "A + scopes";
    v[3].layers = {capa(4, 1, 2 * t, 2 * t, t, t), capa(3, 0, 2 * t, 0, t, 2 * t, kScopeVector), capa(2, 0, 0, 2 * t, 2 * t, t, kScopeWaveform), capa(1, 0, 0, 0, 2 * t, 2 * t)};
    v[4].name = "A y B + scopes";
    v[4].layers = {capa(4, 1, .5f, .5f, .5f, .5f, kScopeWaveform), capa(3, 0, 0, .5f, .5f, .5f, kScopeWaveform), capa(2, 1, .5f, 0, .5f, .5f), capa(1, 0, 0, 0, .5f, .5f)};
    for (auto& l : v) l.saved = l.layers;
    return v;
}

int PintorCapas::Libre() const {
    std::set<int> u;
    for (const auto* m : {&ley_, &ret_}) for (const auto& x : *m) u.insert(x.second.id);
    int s = kSlot0;
    while (u.count(s)) ++s;
    return s;
}
int PintorCapas::Fc(const AppConfig& c, int input, const InputConfig& in, const std::string& escala) {
    const FcScale* s = FcFindScale(c, escala);
    if (!s) return -1;
    const std::string f = Firma(*s, in);
    Cosa& x = fc_[Clave(input, escala, in)];
    x.ocio = 0;
    if (x.id >= 0 && x.firma == f) return x.id;
    if (x.id >= 0) c_.DestroyFalseColor(x.id);
    const FcBuilt b = FcBuild(*s, in, FcFindScale(c, "ire"));
    std::string err;
    x.id = c_.CreateFalseColor(b, err);
    x.firma = f;
    x.nota = x.id >= 0 ? b.note : err;
    return x.id;
}
std::string PintorCapas::NotaFc(int input, const std::string& e, const InputConfig& in) const {
    auto i = fc_.find(Clave(input, e, in));
    return i == fc_.end() ? "" : i->second.nota;
}
int PintorCapas::Leyenda(const AppConfig& c, int input, const InputConfig& in, const std::string& escala, int w, int h) {
    const FcScale* s = FcFindScale(c, escala);
    if (!s) return -1;
    const std::string f = Firma(*s, in);
    Cosa& x = ley_[Clave(input, escala, in) + "|" + std::to_string(w) + "x" + std::to_string(h)];
    x.ocio = 0;
    if (x.id < 0) x.id = Libre();
    if (x.firma != f) {
        const auto img = FcLegendImage(*s, in, w, h);
        c_.UploadInput(x.id, img.data(), w, h, ((w + 63) / 64) * 256, false, 2, true);
        x.firma = f;
    }
    return x.id;
}
int PintorCapas::Reticula(const ScopeConfig& s, const InputConfig* cu, int w, int h) {
    if (!s.grid || w < 8 || h < 8) return -1;
    char b[160];
    snprintf(b, sizeof(b), "%d|%d|%d|%d|%d|%d|%dx%d|%d|%d|%d", s.type, s.mode, s.scale, s.zoom, s.skin ? 1 : 0, s.boxes75 ? 1 : 0, w, h, cu ? cu->curve : -1, cu ? cu->ei : 0,
             cu && cu->fullLevels ? 1 : 0);
    Cosa& x = ret_[b];
    x.ocio = 0;
    if (x.id < 0) {
        x.id = Libre();
        const auto img = ScopeOverlayImage(s, cu, w, h);
        c_.UploadInput(x.id, img.data(), w, h, ((w + 63) / 64) * 256, false, 2, true);
    }
    return x.id;
}
LayerDraw PintorCapas::Scope(const ScopeConfig& sc, int slot, int sw, int sh, const float* crop, int rot, const float* d0, const InputConfig* cu, bool hd) {
    LayerDraw d = {};
    d.slot = slot;
    d.lut = d.fc = -1;
    memcpy(d.crop, crop, sizeof(d.crop));
    const float dest[4] = {d0[0], d0[1], (float)((int)d0[2] & ~1), (float)((int)d0[3] & ~1)};
    memcpy(d.dest, dest, sizeof(d.dest));
    d.kscale[0] = d.kscale[1] = 1;
    ScopeDraw& s = d.scope;
    s.type = sc.type;
    s.mode = sc.mode;
    s.chans = ScopeChannels(sc);
    s.rot = rot;
    const bool gira = rot == 90 || rot == 270;
    s.localW = (int)(gira ? dest[3] : dest[2]);
    s.localH = (int)(gira ? dest[2] : dest[3]);
    ScopePlotRect(sc, s.localW, s.localH, s.plot);
    const int cw = std::max(1, (int)std::lround(crop[2] * sw)), ch = std::max(1, (int)std::lround(crop[3] * sh));
    if (hd) {
        s.gridW = std::min(cw, 3840);
        s.gridH = std::min(ch, 2160);
        s.accW = std::clamp((int)std::lround(s.plot[2]), 64, 4096);
        s.accH = std::clamp((int)std::lround(s.plot[3]), 64, 4096);
    } else {
        s.gridW = std::min(cw, sc.type == kScopeWaveform ? 1024 : 960);
        s.gridH = std::min(ch, 540);
        ScopeAccumSize(sc.type, s.gridW, s.accW, s.accH);
    }
    s.zoom = (float)sc.zoom;
    s.gain = ScopeGain(sc, s.accW, s.accH, s.gridW * s.gridH);
    s.bright = ScopeBrightness(sc);
    s.gridAlpha = sc.gridAlpha;
    s.bg = sc.bg;
    s.overlay = Reticula(sc, cu, s.localW, s.localH);
    s.peaks = sc.peaks && sc.type == kScopeWaveform;
    s.scale = sc.scale;
    s.fontScale = ScopeFontScale(s.localW, s.localH);
    s.zone = sc.type == kScopeVector ? sc.zone : 0;
    s.cieCheck = sc.type == kScopeCie ? sc.cieCheck : 0;
    ScopeRgbToXyz(sc.mode, s.xyz);
    return d;
}

std::vector<LayerDraw> PintorCapas::Capas(const std::vector<LayerConfig>& layers, const AppConfig& cfg, const PideFuente& pide, int ow, int oh, bool hd, const Guias* guias, bool hdr, double guiaMin) {
    std::vector<LayerDraw> r;
    for (int li : DrawOrder(layers)) {
        const LayerConfig& l = layers[li];
        if (l.hidden) continue;
        const float dest[4] = {std::round(l.cell[0] * ow), std::round(l.cell[1] * oh), std::round(l.cell[2] * ow), std::round(l.cell[3] * oh)};
        FuenteCapa f;
        int sw = 0, sh = 0;
        LayerPlacement pl;
        if (l.kind == 2) {
            if (!pide(l.input, l.vista, false, f) || dest[2] < 8 || dest[3] < 8) continue;  // sin señal no se dibuja nada: nunca una imagen congelada
            c_.InputSize(f.slot, sw, sh);
            if (!sw || !PlaceLayer(l, Recortada(l, f.zona, f.menu), sw, sh, ow, oh, pl)) continue;
            const bool log = FcCurveIsLog(f.in.curve);
            ScopeConfig sc = l.scope;
            if (!log && sc.scale == 2) sc.scale = 0;  // en Stops solo se mide una señal en log; al volver a ella, vuelven
            r.push_back(Scope(sc, f.slot, sw, sh, pl.crop, l.rotation, dest, log ? &f.in : nullptr, hd && l.scopeHiRes));
            continue;
        }
        if (l.kind == 1) {  // siempre la escala que esté usando su capa
            const int de = LayerIndexById(layers, l.parent);
            const LayerConfig& d = de >= 0 ? layers[de] : l;
            if (d.fc.empty() || !pide(d.input, d.vista, !d.fcAfterLut, f)) continue;
            const bool gira = l.rotation == 90 || l.rotation == 270;
            const int lw = std::clamp((int)std::lround(gira ? l.cell[3] * oh : l.cell[2] * ow) & ~1, 16, 4096), lh = std::clamp((int)std::lround(gira ? l.cell[2] * ow : l.cell[3] * oh), 8, 2160);
            f.slot = Leyenda(cfg, d.input, f.in, EscalaFc(cfg, d, f.in), lw, lh);
            if (f.slot < 0) continue;
        } else if (!pide(l.input, l.vista, !l.fc.empty() && !l.fcAfterLut, f)) continue;
        c_.InputSize(f.slot, sw, sh);
        if (!sw || !PlaceLayer(l, Recortada(l, f.zona, f.menu), sw, sh, ow, oh, pl)) continue;
        auto imagen = [&](const LayerConfig& c, const FuenteCapa& q, const LayerPlacement& p) {
            LayerDraw d = {};
            d.slot = q.slot;
            d.lut = d.fc = -1;
            d.scope.type = -1;
            memcpy(d.dest, p.dest, sizeof(d.dest));
            memcpy(d.crop, p.crop, sizeof(d.crop));
            d.kscale[0] = p.kscale[0];
            d.kscale[1] = p.kscale[1];
            d.rotation = p.rotation;
            const ScaleSettings s = ResolveScale(cfg, c, p.zoom);
            d.scaler = s.scaler;
            d.antiRing = s.antiRing;
            d.sharpen = c.kind == 1 ? 0.0f : s.sharpen;
            if (c.kind == 0) {
                d.gamut = c.gamut;
                if (!c.fc.empty()) d.fc = Fc(cfg, c.input, q.in, EscalaFc(cfg, c, q.in));
            }
            return d;
        };
        r.push_back(imagen(l, f, pl));
        if (l.kind) continue;
        if (f.con >= 0 && f.con != l.input) {  // cortinilla: la otra imagen, en el mismo sitio y con el mismo recorte. Sin señal, no hay
            LayerConfig c = l;
            c.input = f.con;
            if (c.cropMode == 2) { c.cropMode = 1; c.crop[0] /= sw; c.crop[2] /= sw; c.crop[1] /= sh; c.crop[3] /= sh; }
            FuenteCapa q;
            int w = 0, h = 0;
            LayerPlacement p;
            if (pide(c.input, c.vista, !c.fc.empty() && !c.fcAfterLut, q) && (c_.InputSize(q.slot, w, h), w) && PlaceLayer(c, Recortada(c, q.zona, q.menu), w, h, ow, oh, p)) {
                LayerDraw d = imagen(c, q, p);
                if (f.corte == 2) d.mezcla = std::clamp(f.pos, 0.f, 1.f);
                else {
                    const int e = f.corte == 1 ? 1 : 0;
                    float z[4] = {pl.dest[0], pl.dest[1], pl.dest[2], pl.dest[3]};
                    const float t = std::round(z[2 + e] * std::clamp(f.pos, 0.f, 1.f));
                    z[e] += t;
                    z[2 + e] -= t;
                    LayerDraw n = {};  // si no mide lo mismo, que no asome la de debajo
                    n.slot = n.lut = n.fc = -1;
                    n.scope.type = -1;
                    memcpy(n.dest, z, sizeof(z));
                    n.relleno[3] = 1;
                    memcpy(d.corte, z, sizeof(z));
                    if (z[2 + e] >= 1) r.push_back(n);
                    else d.mezcla = 0;
                }
                if (d.mezcla > 0) r.push_back(d);
            }
        }
        if (l.guias && guias)
            for (const auto& d : DibujaGuias(*guias, pl, sw, sh, oh, hdr, guiaMin)) r.push_back(d);
    }
    return r;
}

void PintorCapas::Recoge() {
    auto pasa = [](std::map<std::string, Cosa>& m, int tope, auto suelta) {
        for (auto i = m.begin(); i != m.end();)
            if (++i->second.ocio > tope) { suelta(i->second.id); i = m.erase(i); }
            else ++i;
    };
    pasa(fc_, 600, [&](int id) { if (id >= 0) c_.DestroyFalseColor(id); });
    pasa(ley_, 600, [](int) {});
    pasa(ret_, 120, [](int) {});
}
