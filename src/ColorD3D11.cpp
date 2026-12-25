// Cadena de color con Direct3D 11 (ver ColorGpu.h).
#include <d3d11.h>
#include <d3dcompiler.h>

#include <algorithm>
#include <cstring>
#include <map>
#include <set>
#include <mutex>

#include "ColorGpu.h"
#include "nucleo/Lut.h"

namespace {
template <class T> void Suelta(T*& p) { if (p) { p->Release(); p = nullptr; } }

const char* kComun = R"(
cbuffer CB : register(b0) { float4 gS; float4 gO; float4 gP; float4 gDmin; float4 gDmax; };  // gS.w sat, gO.w recorta, gP.w lado del LUT
Texture2D<float4> gSrc : register(t0);
SamplerState gLin : register(s0);
void VS(uint id : SV_VertexID, out float4 pos : SV_Position, out float2 uv : TEXCOORD0) {
    uv = float2((id << 1) & 2, id & 2);
    pos = float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
}
float4 PSCdl(float4 pos : SV_Position, float2 uv : TEXCOORD0) : SV_Target {
    float3 x = gSrc.Load(int3(pos.xy, 0)).rgb * gS.rgb + gO.rgb;
    if (gO.w > 0.5) x = saturate(x);
    x = x > 0 ? pow(max(x, 1e-30), gP.rgb) : x;
    float y = dot(x, float3(0.2126, 0.7152, 0.0722));
    x = y + gS.w * (x - y);
    if (gO.w > 0.5) x = saturate(x);
    return float4(x, 1);
}
// Copia; si el destino es más pequeño, media de 4x4 muestras por píxel
float4 PSCopia(float4 pos : SV_Position, float2 uv : TEXCOORD0) : SV_Target {
    if (gP.w < 0.5) return float4(gSrc.Load(int3(pos.xy, 0)).rgb, 1);
    float2 d = float2(ddx(uv.x), ddy(uv.y));
    float3 c = 0;
    [unroll] for (int j = 0; j < 4; ++j) [unroll] for (int i = 0; i < 4; ++i)
        c += gSrc.SampleLevel(gLin, uv + d * (float2(i, j) * 0.25 - 0.375), 0).rgb;
    return float4(c / 16, 1);
}
Texture3D<float4> gLut : register(t1);
float3 L(int3 p) { return gLut.Load(int4(p, 0)).rgb; }
float4 PSLut(float4 pos : SV_Position, float2 uv : TEXCOORD0) : SV_Target {  // tetraédrica
    int n = (int)gP.w;
    float3 x = saturate((gSrc.Load(int3(pos.xy, 0)).rgb - gDmin.rgb) / (gDmax.rgb - gDmin.rgb)) * (n - 1);
    int3 a = min(int3(x), n - 2), b = a + 1;
    float3 f = x - a, A = L(a), Z = L(b), v;
    if (f.x > f.y) {
        if (f.y > f.z)      v = (1 - f.x) * A + (f.x - f.y) * L(int3(b.x, a.y, a.z)) + (f.y - f.z) * L(int3(b.x, b.y, a.z)) + f.z * Z;
        else if (f.x > f.z) v = (1 - f.x) * A + (f.x - f.z) * L(int3(b.x, a.y, a.z)) + (f.z - f.y) * L(int3(b.x, a.y, b.z)) + f.y * Z;
        else                v = (1 - f.z) * A + (f.z - f.x) * L(int3(a.x, a.y, b.z)) + (f.x - f.y) * L(int3(b.x, a.y, b.z)) + f.y * Z;
    } else {
        if (f.z > f.y)      v = (1 - f.z) * A + (f.z - f.y) * L(int3(a.x, a.y, b.z)) + (f.y - f.x) * L(int3(a.x, b.y, b.z)) + f.x * Z;
        else if (f.z > f.x) v = (1 - f.y) * A + (f.y - f.z) * L(int3(a.x, b.y, a.z)) + (f.z - f.x) * L(int3(a.x, b.y, b.z)) + f.x * Z;
        else                v = (1 - f.y) * A + (f.y - f.x) * L(int3(a.x, b.y, a.z)) + (f.x - f.z) * L(int3(b.x, b.y, a.z)) + f.z * Z;
    }
    return float4(lerp(gDmin.rgb + x / (n - 1) * (gDmax.rgb - gDmin.rgb), v, gS.x), 1);
}
// Curvas (Curvas.cpp hace lo mismo en la CPU): fila 0 y 1 de la tabla
Texture2D<float4> gTab : register(t1);
float4 T(int fila, float x) {
    float q = saturate(x) * 1023;
    int i = (int)q;
    return lerp(gTab.Load(int3(i, fila, 0)), gTab.Load(int3(min(i + 1, 1023), fila, 0)), q - i);
}
float4 PSRgb(float4 pos : SV_Position, float2 uv : TEXCOORD0) : SV_Target {
    float3 x = gSrc.Load(int3(pos.xy, 0)).rgb, d = x - saturate(x);
    return float4(float3(T(0, x.r).r, T(0, x.g).g, T(0, x.b).b) + d, 1);
}
float4 PSHue(float4 pos : SV_Position, float2 uv : TEXCOORD0) : SV_Target {
    const float3 w = float3(0.2126, 0.7152, 0.0722);
    float3 x = gSrc.Load(int3(pos.xy, 0)).rgb;
    float Y = dot(x, w), a = x.r - (x.g + x.b) * 0.5, b = (x.g - x.b) * 0.8660254, c = sqrt(a * a + b * b);
    float h = c > 1e-7 ? atan2(b, a) / 6.2831853 : 0;
    h -= floor(h);
    if (h >= 1) h = 0;
    float q = h * 1024;
    int i = min((int)q, 1023);
    float4 o = lerp(gTab.Load(int3(i, 0, 0)), gTab.Load(int3((i + 1) & 1023, 0, 0)), q - i);
    float g = o.b * T(1, Y).r * T(1, c / gP.w).g;
    float a1 = (a * o.r - b * o.g) * g, b1 = (a * o.g + b * o.r) * g;
    float3 r = float3(a1 * 2 / 3, -a1 / 3 + b1 * 0.57735027, -a1 / 3 - b1 * 0.57735027);
    return float4(r + Y + o.a * min(1, c / (gP.w * 0.2)) - dot(r, w), 1);
}
)";
#ifdef __MINGW32__
// Solo para las pruebas de desarrollo en un Windows emulado: su compilador de shaders no conoce atan2
const char* kAtan = "float pxAtan(float x) { bool i = x > 1; x = i ? 1 / x : x; float z = x * x; float r = x * (0.99999611 + z * (-0.33317376 + z * (0.19807869 + z * (-0.13233510 + "
    "z * (0.07962632 + z * (-0.03360627 + z * 0.00681241)))))); return i ? 1.57079633 - r : r; }\nfloat atan2(float y, float x) { float r = pxAtan(abs(y) / max(abs(x), 1e-30)); "
    "r = x < 0 ? 3.14159265 - r : r; return y < 0 ? -r : r; }\n";
#else
const char* kAtan = "";
#endif

struct Const { float s[4], o[4], p[4], dmin[4], dmax[4]; };

struct Tex {
    int w = 0, h = 0;
    ID3D11Texture2D* t = nullptr;
    ID3D11RenderTargetView* rtv = nullptr;
    ID3D11ShaderResourceView* srv = nullptr;
    void Fuera() { Suelta(t); Suelta(rtv); Suelta(srv); w = h = 0; }
};

struct Trans {
    ID3D11PixelShader* ps = nullptr;
    std::vector<ID3D11ShaderResourceView*> srv;
    std::vector<ID3D11SamplerState*> smp;
};
struct LutT { ID3D11ShaderResourceView* srv = nullptr; int n = 0; float a[3], b[3]; };

class ColorD3D final : public ColorGpu {
public:
    ~ColorD3D() override {
        for (auto& t : trans_) { Suelta(t.second.ps); for (auto*& s : t.second.srv) Suelta(s); }
        for (auto& l : luts_) Suelta(l.second.srv);
        for (auto& t : tablas_) Suelta(t.second.first);
        for (auto& d : dest_) d.second.Fuera();
        for (auto& v : viejas_) Suelta(v.first);
        tmp_[0].Fuera(); tmp_[1].Fuera();
        Suelta(vs_); Suelta(psCdl_); Suelta(psCopia_); Suelta(psLut_); Suelta(psRgb_); Suelta(psHue_); Suelta(cb_); Suelta(lin_); Suelta(pto_); Suelta(rs_);
    }
    bool Init(const ColorPaquete& p, void* dev, void* cola, std::string& err) override {
        paq_ = &p;
        dev_ = (ID3D11Device*)dev;
        ctx_ = (ID3D11DeviceContext*)cola;
        const std::string comun = std::string(kAtan) + kComun;
        ID3DBlob* b = Compila(comun, "VS", "vs_5_0", err);
        if (!b) return false;
        dev_->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vs_);
        b->Release();
        if (!(psCdl_ = Ps(comun, "PSCdl", err)) || !(psCopia_ = Ps(comun, "PSCopia", err)) || !(psLut_ = Ps(comun, "PSLut", err)) ||
            !(psRgb_ = Ps(comun, "PSRgb", err)) || !(psHue_ = Ps(comun, "PSHue", err))) return false;
        D3D11_BUFFER_DESC bd = {};
        bd.ByteWidth = sizeof(Const);
        bd.Usage = D3D11_USAGE_DYNAMIC;
        bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        dev_->CreateBuffer(&bd, nullptr, &cb_);
        D3D11_SAMPLER_DESC sd = {};
        sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.MaxLOD = D3D11_FLOAT32_MAX;
        dev_->CreateSamplerState(&sd, &lin_);
        sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
        dev_->CreateSamplerState(&sd, &pto_);
        D3D11_RASTERIZER_DESC rd = {};
        rd.FillMode = D3D11_FILL_SOLID;
        rd.CullMode = D3D11_CULL_NONE;
        rd.DepthClipEnable = TRUE;
        dev_->CreateRasterizerState(&rd, &rs_);
        if (!vs_ || !cb_ || !lin_ || !pto_ || !rs_) { err = "no se pudo preparar la cadena de color en la GPU"; return false; }
        return true;
    }
    bool Prepara(const std::string& id, std::string& err) override { return Pide(id, err) != nullptr; }
    bool Lista(const std::string& id) override { std::lock_guard<std::mutex> l(mTrans_); return trans_.count(id) || malas_.count(id); }
    void Recicla() override {
        for (auto i = viejas_.begin(); i != viejas_.end();)
            if (--i->second <= 0) { Suelta(i->first); i = viejas_.erase(i); }
            else ++i;
        for (auto i = tablas_.begin(); i != tablas_.end();)  // al mover una curva sale una tabla nueva en cada cuadro
            if (++i->second.second > 120) { Suelta(i->second.first); i = tablas_.erase(i); }
            else ++i;
    }

    int CreaLut(const Lut3D& l, std::string& err) override {
        const int n = l.size;
        if (n < 2 || (int)l.rgb.size() < n * n * n * 3) { err = "LUT no válido"; return -1; }
        std::vector<float> v((size_t)n * n * n * 4, 1.0f);
        for (size_t i = 0; i < (size_t)n * n * n; ++i) memcpy(&v[i * 4], &l.rgb[i * 3], 12);
        D3D11_TEXTURE3D_DESC d = {};
        d.Width = d.Height = d.Depth = n;
        d.MipLevels = 1;
        d.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
        d.Usage = D3D11_USAGE_IMMUTABLE;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA s = {v.data(), (UINT)n * 16, (UINT)(n * n * 16)};
        ID3D11Texture3D* t = nullptr;
        LutT x;
        if (FAILED(dev_->CreateTexture3D(&d, &s, &t)) || FAILED(dev_->CreateShaderResourceView(t, nullptr, &x.srv))) {
            Suelta(t);
            err = "el LUT no cabe en la GPU";
            return -1;
        }
        t->Release();
        x.n = n;
        for (int i = 0; i < 3; ++i) { x.a[i] = l.domainMin[i]; x.b[i] = l.domainMax[i]; }
        luts_[++sig_] = x;
        return sig_;
    }
    void BorraLut(int id) override {
        auto i = luts_.find(id);
        if (i == luts_.end()) return;
        Suelta(i->second.srv);
        luts_.erase(i);
    }

    bool Procesa(void* src, int w, int h, const std::vector<PasoColor>& pasos, int destino, std::string& err) override {
        auto* in = (ID3D11ShaderResourceView*)src;
        if (!in || w < 1 || h < 1) return false;
        ID3D11Resource* r = nullptr;
        in->GetResource(&r);
        ID3D11Texture2D* rt = nullptr;
        if (r) r->QueryInterface(IID_PPV_ARGS(&rt));
        Suelta(r);
        if (!rt) return false;
        D3D11_TEXTURE2D_DESC sd;
        rt->GetDesc(&sd);
        rt->Release();
        const int sw = (int)sd.Width, sh = (int)sd.Height;
        std::vector<PasoColor> ps = pasos;
        if (ps.empty() || sw != w || sh != h) ps.push_back(PasoColor());  // copia (o reducción) final
        if (!Asegura(dest_[destino], w, h, DXGI_FORMAT_R16G16B16A16_FLOAT)) { err = "sin memoria en la GPU"; return false; }
        ID3D11Buffer* cbs[1] = {cb_};
        ctx_->IASetInputLayout(nullptr);
        ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx_->VSSetShader(vs_, nullptr, 0);
        ctx_->GSSetShader(nullptr, nullptr, 0);
        ctx_->HSSetShader(nullptr, nullptr, 0);
        ctx_->DSSetShader(nullptr, nullptr, 0);
        ctx_->OMSetBlendState(nullptr, nullptr, 0xffffffff);
        ctx_->OMSetDepthStencilState(nullptr, 0);
        ctx_->RSSetState(rs_);
        for (size_t i = 0; i < ps.size(); ++i) {
            const PasoColor& p = ps[i];
            const bool fin = i + 1 == ps.size();
            Tex& t = fin ? dest_[destino] : tmp_[i & 1];
            if (!fin && !Asegura(t, sw, sh, DXGI_FORMAT_R32G32B32A32_FLOAT)) { err = "sin memoria en la GPU"; return false; }
            Const c = {};
            std::vector<ID3D11ShaderResourceView*> sr = {in};
            std::vector<ID3D11SamplerState*> sm = {lin_};
            ID3D11PixelShader* sh1 = psCopia_;
            if (p.tipo == PasoColor::Transforma) {
                const Trans* x = Pide(p.id, err);
                if (!x) return false;
                sh1 = x->ps;
                sr.insert(sr.end(), x->srv.begin(), x->srv.end());
                sm.insert(sm.end(), x->smp.begin(), x->smp.end());
            } else if (p.tipo == PasoColor::CdlP) {
                sh1 = psCdl_;
                for (int k = 0; k < 3; ++k) { c.s[k] = (float)p.cdl.s[k]; c.o[k] = (float)p.cdl.o[k]; c.p[k] = (float)p.cdl.p[k]; }
                c.s[3] = (float)p.cdl.sat;
                c.o[3] = p.recorta ? 1.0f : 0.0f;
            } else if (p.tipo == PasoColor::Lut) {
                auto l = luts_.find(p.lut);
                if (l != luts_.end()) {
                    sh1 = psLut_;
                    c.p[3] = (float)l->second.n;
                    c.s[0] = p.escala;
                    memcpy(c.dmin, l->second.a, 12);
                    memcpy(c.dmax, l->second.b, 12);
                    sr.push_back(l->second.srv);
                }
            } else if (p.tipo == PasoColor::Rgb || p.tipo == PasoColor::Hue) {
                ID3D11ShaderResourceView* q = Tabla(p);
                if (!q) { err = "sin memoria en la GPU"; return false; }
                sh1 = p.tipo == PasoColor::Rgb ? psRgb_ : psHue_;
                c.p[3] = p.escala;
                sr.push_back(q);
            }
            if (sh1 == psCopia_) c.p[3] = fin && (sw != w || sh != h) ? 1.0f : 0.0f;
            D3D11_MAPPED_SUBRESOURCE m;
            if (SUCCEEDED(ctx_->Map(cb_, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) { memcpy(m.pData, &c, sizeof(c)); ctx_->Unmap(cb_, 0); }
            ID3D11ShaderResourceView* nada[8] = {};
            ctx_->PSSetShaderResources(0, 8, nada);
            ctx_->OMSetRenderTargets(1, &t.rtv, nullptr);
            D3D11_VIEWPORT vp = {0, 0, (float)t.w, (float)t.h, 0, 1};
            ctx_->RSSetViewports(1, &vp);
            ctx_->PSSetShader(sh1, nullptr, 0);
            ctx_->PSSetConstantBuffers(0, 1, cbs);
            ctx_->PSSetSamplers(0, (UINT)sm.size(), sm.data());
            ctx_->PSSetShaderResources(0, (UINT)sr.size(), sr.data());
            ctx_->Draw(3, 0);
            ctx_->PSSetShaderResources(0, 8, nada);
            in = t.srv;
        }
        ctx_->OMSetRenderTargets(0, nullptr, nullptr);
        return true;
    }

    bool Sube(const float* rgb, int w, int h, int destino) override {
        Tex& t = dest_[destino];
        t.Fuera();
        if (!Asegura(t, w, h, DXGI_FORMAT_R32G32B32A32_FLOAT)) return false;
        std::vector<float> v((size_t)w * h * 4, 1.0f);
        for (size_t i = 0; i < (size_t)w * h; ++i) memcpy(&v[i * 4], rgb + i * 3, 12);
        ctx_->UpdateSubresource(t.t, 0, nullptr, v.data(), (UINT)w * 16, 0);
        return true;
    }
    bool Lee(int destino, std::vector<float>& rgb, int& w, int& h) override {
        auto i = dest_.find(destino);
        if (i == dest_.end() || !i->second.t) return false;
        D3D11_TEXTURE2D_DESC d;
        i->second.t->GetDesc(&d);
        const bool f16 = d.Format == DXGI_FORMAT_R16G16B16A16_FLOAT;
        d.Usage = D3D11_USAGE_STAGING;
        d.BindFlags = 0;
        d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        ID3D11Texture2D* s = nullptr;
        if (FAILED(dev_->CreateTexture2D(&d, nullptr, &s))) return false;
        ctx_->CopyResource(s, i->second.t);
        w = (int)d.Width;
        h = (int)d.Height;
        rgb.resize((size_t)w * h * 3);
        D3D11_MAPPED_SUBRESOURCE m;
        const bool ok = SUCCEEDED(ctx_->Map(s, 0, D3D11_MAP_READ, 0, &m));
        if (ok) {
            for (int y = 0; y < h; ++y) {
                const uint8_t* q = (const uint8_t*)m.pData + (size_t)y * m.RowPitch;
                for (int x = 0; x < w; ++x)
                    for (int k = 0; k < 3; ++k) rgb[((size_t)y * w + x) * 3 + k] = f16 ? Medio(((const uint16_t*)q)[x * 4 + k]) : ((const float*)q)[x * 4 + k];
            }
            ctx_->Unmap(s, 0);
        }
        s->Release();
        return ok;
    }
    void Libera(int d) override {
        auto i = dest_.find(d);
        if (i != dest_.end()) { Aparta(i->second); dest_.erase(i); }
    }
    bool Hay(int d) const override { auto i = dest_.find(d); return i != dest_.end() && i->second.srv; }
    void* Textura(int d) const override { auto i = dest_.find(d); return i == dest_.end() ? nullptr : i->second.srv; }
    void* Nativa(int d) const override { auto i = dest_.find(d); return i == dest_.end() ? nullptr : i->second.t; }

private:
    void Aparta(Tex& t) {  // la interfaz puede estar dibujándola: se suelta unos cuadros después
        if (t.srv) { viejas_.push_back({t.srv, 3}); t.srv = nullptr; }
        t.Fuera();
    }
    static float Medio(uint16_t v) {
        const uint32_t s = (uint32_t)(v >> 15) << 31, e = (v >> 10) & 31, m = v & 1023;
        if (e == 0) { const float f = m / 16777216.0f; return s ? -f : f; }
        const uint32_t b = e == 31 ? s | 0x7F800000u | m << 13 : s | (e + 112) << 23 | m << 13;
        float f;
        memcpy(&f, &b, 4);
        return f;
    }
    static ID3DBlob* Compila(const std::string& src, const char* fn, const char* perfil, std::string& err) {
        ID3DBlob *b = nullptr, *e = nullptr;
        if (FAILED(D3DCompile(src.data(), src.size(), "color", nullptr, nullptr, fn, perfil, D3DCOMPILE_OPTIMIZATION_LEVEL3 | D3DCOMPILE_IEEE_STRICTNESS, 0, &b, &e))) {
            err = std::string("error en el shader ") + fn + ": " + (e ? (const char*)e->GetBufferPointer() : "?");
            err = err.substr(0, std::min<size_t>(err.find('\n'), 300));
            Suelta(b);
        }
        Suelta(e);
        return b;
    }
    ID3D11PixelShader* Ps(const std::string& src, const char* fn, std::string& err) {
        ID3DBlob* b = Compila(src, fn, "ps_5_0", err);
        if (!b) return nullptr;
        ID3D11PixelShader* p = nullptr;
        dev_->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &p);
        b->Release();
        if (!p) err = "la GPU no acepta el shader de color";
        return p;
    }
    bool Asegura(Tex& t, int w, int h, DXGI_FORMAT f) {
        if (t.t && t.w == w && t.h == h) return true;
        Aparta(t);
        D3D11_TEXTURE2D_DESC d = {};
        d.Width = w; d.Height = h; d.MipLevels = d.ArraySize = 1;
        d.Format = f; d.SampleDesc.Count = 1;
        d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        if (FAILED(dev_->CreateTexture2D(&d, nullptr, &t.t))) return false;
        dev_->CreateRenderTargetView(t.t, nullptr, &t.rtv);
        dev_->CreateShaderResourceView(t.t, nullptr, &t.srv);
        t.w = w; t.h = h;
        return t.rtv && t.srv;
    }
    ID3D11ShaderResourceView* Tabla(const PasoColor& p) {
        auto i = tablas_.find(p.id);
        if (i != tablas_.end()) { i->second.second = 0; return i->second.first; }
        if (!p.tabla || p.tabla->size() < (size_t)kTablaCurvas * 8) return nullptr;
        D3D11_TEXTURE2D_DESC d = {};
        d.Width = kTablaCurvas; d.Height = 2; d.MipLevels = d.ArraySize = 1;
        d.Format = DXGI_FORMAT_R32G32B32A32_FLOAT; d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_IMMUTABLE;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA sd = {p.tabla->data(), (UINT)kTablaCurvas * 16, 0};
        ID3D11Texture2D* t = nullptr;
        ID3D11ShaderResourceView* v = nullptr;
        if (SUCCEEDED(dev_->CreateTexture2D(&d, &sd, &t))) { dev_->CreateShaderResourceView(t, nullptr, &v); t->Release(); }
        if (v) tablas_[p.id] = {v, 0};
        return v;
    }
    const Trans* Pide(const std::string& id, std::string& err) {
        {
            std::lock_guard<std::mutex> l(mTrans_);
            auto i = trans_.find(id);
            if (i != trans_.end()) return &i->second;
        }
        std::string s = paq_->Texto(id + "/hlsl");
        if (s.empty()) { err = "no existe la transformación " + id; return nullptr; }
        Trans t;
        int n = 1;
        for (const auto& x : paq_->Tablas(id)) {  // cada tabla y su muestreo, en su registro
            const std::string a = "Texture2D " + x.nombre + ";", b = "SamplerState " + x.muestreo + ";";
            const size_t pa = s.find(a);
            if (pa != std::string::npos) s.replace(pa, a.size(), "Texture2D " + x.nombre + " : register(t" + std::to_string(n) + ");");
            const size_t pb = s.find(b);
            if (pb != std::string::npos) s.replace(pb, b.size(), "SamplerState " + x.muestreo + " : register(s" + std::to_string(n) + ");");
            ++n;
            std::vector<float> v((size_t)x.w * x.h * 4, 1.0f);
            for (size_t k = 0; k < (size_t)x.w * x.h; ++k)
                for (int c = 0; c < 3; ++c) v[k * 4 + c] = x.v[k * x.canales + (x.canales == 1 ? 0 : c)];
            D3D11_TEXTURE2D_DESC d = {};
            d.Width = x.w; d.Height = x.h; d.MipLevels = d.ArraySize = 1;
            d.Format = DXGI_FORMAT_R32G32B32A32_FLOAT; d.SampleDesc.Count = 1;
            d.Usage = D3D11_USAGE_IMMUTABLE;
            d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            D3D11_SUBRESOURCE_DATA sd = {v.data(), (UINT)x.w * 16, 0};
            ID3D11Texture2D* tx = nullptr;
            ID3D11ShaderResourceView* sv = nullptr;
            if (SUCCEEDED(dev_->CreateTexture2D(&d, &sd, &tx))) { dev_->CreateShaderResourceView(tx, nullptr, &sv); tx->Release(); }
            t.srv.push_back(sv);
            t.smp.push_back(x.lineal ? lin_ : pto_);
        }
        s = kAtan + s;
        s = "Texture2D<float4> gSrc : register(t0);\n" + s +
            "\nfloat4 PSMain(float4 pos : SV_Position) : SV_Target { return float4(PxColor(float4(gSrc.Load(int3(pos.xy, 0)).rgb, 1)).rgb, 1); }\n";
        t.ps = Ps(s, "PSMain", err);
        std::lock_guard<std::mutex> l(mTrans_);
        if (!t.ps) { for (auto*& v : t.srv) Suelta(v); malas_.insert(id); return nullptr; }
        auto i = trans_.find(id);
        if (i != trans_.end()) { Suelta(t.ps); for (auto*& v : t.srv) Suelta(v); return &i->second; }  // la preparó otro hilo a la vez
        return &(trans_[id] = t);
    }

    const ColorPaquete* paq_ = nullptr;
    ID3D11Device* dev_ = nullptr;
    ID3D11DeviceContext* ctx_ = nullptr;
    ID3D11VertexShader* vs_ = nullptr;
    ID3D11PixelShader *psCdl_ = nullptr, *psCopia_ = nullptr, *psLut_ = nullptr, *psRgb_ = nullptr, *psHue_ = nullptr;
    ID3D11Buffer* cb_ = nullptr;
    ID3D11SamplerState *lin_ = nullptr, *pto_ = nullptr;
    ID3D11RasterizerState* rs_ = nullptr;
    std::mutex mTrans_;
    std::map<std::string, Trans> trans_;
    std::set<std::string> malas_;
    std::vector<std::pair<ID3D11ShaderResourceView*, int>> viejas_;
    std::map<int, LutT> luts_;
    std::map<std::string, std::pair<ID3D11ShaderResourceView*, int>> tablas_;  // de las curvas, y cuánto llevan sin usarse
    int sig_ = 0;
    std::map<int, Tex> dest_;
    Tex tmp_[2];
};
}  // namespace

std::unique_ptr<ColorGpu> CreaColorGpu() { return std::make_unique<ColorD3D>(); }
