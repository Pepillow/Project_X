// Cadena de color con Metal (ver ColorGpu.h). Requiere ARC (-fobjc-arc). Mismos pasos que ColorD3D11.cpp.
#import <Metal/Metal.h>

#include <cstring>
#include <map>
#include <set>
#include <mutex>

#include "ColorGpu.h"
#include "nucleo/Lut.h"

namespace {
const char* kComun = R"(
#include <metal_stdlib>
using namespace metal;
struct CB { float4 S; float4 O; float4 P; float4 Dmin; float4 Dmax; };
struct V { float4 pos [[position]]; float2 uv; };
vertex V VS(uint id [[vertex_id]]) {
    V o;
    o.uv = float2((id << 1) & 2, id & 2);
    o.pos = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1);
    return o;
}
fragment float4 PSCdl(V in [[stage_in]], texture2d<float> src [[texture(0)]], constant CB& g [[buffer(0)]]) {
    float3 x = src.read(uint2(in.pos.xy)).rgb * g.S.rgb + g.O.rgb;
    if (g.O.w > 0.5) x = saturate(x);
    x = select(x, pow(max(x, 1e-30), g.P.rgb), x > 0);
    float y = dot(x, float3(0.2126, 0.7152, 0.0722));
    x = y + g.S.w * (x - y);
    if (g.O.w > 0.5) x = saturate(x);
    return float4(x, 1);
}
fragment float4 PSCopia(V in [[stage_in]], texture2d<float> src [[texture(0)]], constant CB& g [[buffer(0)]], sampler lin [[sampler(0)]]) {
    if (g.P.w < 0.5) return float4(src.read(uint2(in.pos.xy)).rgb, 1);
    float2 d = float2(dfdx(in.uv.x), dfdy(in.uv.y));
    float3 c = 0;
    for (int j = 0; j < 4; ++j) for (int i = 0; i < 4; ++i)
        c += src.sample(lin, in.uv + d * (float2(i, j) * 0.25 - 0.375), level(0)).rgb;
    return float4(c / 16, 1);
}
fragment float4 PSLut(V in [[stage_in]], texture2d<float> src [[texture(0)]], texture3d<float> lut [[texture(1)]], constant CB& g [[buffer(0)]]) {
    int n = (int)g.P.w;
    float3 x = saturate((src.read(uint2(in.pos.xy)).rgb - g.Dmin.rgb) / (g.Dmax.rgb - g.Dmin.rgb)) * (n - 1);
    int3 a = min(int3(x), n - 2), b = a + 1;
#define L(X, Y, Z) lut.read(uint3(X, Y, Z)).rgb
    float3 f = x - float3(a), A = L(a.x, a.y, a.z), Z = L(b.x, b.y, b.z), v;
    if (f.x > f.y) {
        if (f.y > f.z)      v = (1 - f.x) * A + (f.x - f.y) * L(b.x, a.y, a.z) + (f.y - f.z) * L(b.x, b.y, a.z) + f.z * Z;
        else if (f.x > f.z) v = (1 - f.x) * A + (f.x - f.z) * L(b.x, a.y, a.z) + (f.z - f.y) * L(b.x, a.y, b.z) + f.y * Z;
        else                v = (1 - f.z) * A + (f.z - f.x) * L(a.x, a.y, b.z) + (f.x - f.y) * L(b.x, a.y, b.z) + f.y * Z;
    } else {
        if (f.z > f.y)      v = (1 - f.z) * A + (f.z - f.y) * L(a.x, a.y, b.z) + (f.y - f.x) * L(a.x, b.y, b.z) + f.x * Z;
        else if (f.z > f.x) v = (1 - f.y) * A + (f.y - f.z) * L(a.x, b.y, a.z) + (f.z - f.x) * L(a.x, b.y, b.z) + f.x * Z;
        else                v = (1 - f.y) * A + (f.y - f.x) * L(a.x, b.y, a.z) + (f.x - f.z) * L(b.x, b.y, a.z) + f.z * Z;
    }
    return float4(mix(g.Dmin.rgb + x / (n - 1) * (g.Dmax.rgb - g.Dmin.rgb), v, g.S.x), 1);
}
// Curvas (Curvas.cpp hace lo mismo en la CPU): fila 0 y 1 de la tabla
static float4 T(texture2d<float> tab, uint fila, float x) {
    float q = saturate(x) * 1023;
    int i = (int)q;
    return mix(tab.read(uint2(i, fila)), tab.read(uint2(min(i + 1, 1023), fila)), q - i);
}
fragment float4 PSRgb(V in [[stage_in]], texture2d<float> src [[texture(0)]], texture2d<float> tab [[texture(1)]]) {
    float3 x = src.read(uint2(in.pos.xy)).rgb, d = x - saturate(x);
    return float4(float3(T(tab, 0, x.r).r, T(tab, 0, x.g).g, T(tab, 0, x.b).b) + d, 1);
}
fragment float4 PSHue(V in [[stage_in]], texture2d<float> src [[texture(0)]], texture2d<float> tab [[texture(1)]], constant CB& gc [[buffer(0)]]) {
    const float3 w = float3(0.2126, 0.7152, 0.0722);
    float3 x = src.read(uint2(in.pos.xy)).rgb;
    float Y = dot(x, w), a = x.r - (x.g + x.b) * 0.5, b = (x.g - x.b) * 0.8660254, c = sqrt(a * a + b * b);
    float h = c > 1e-7 ? atan2(b, a) / 6.2831853 : 0;
    h -= floor(h);
    if (h >= 1) h = 0;
    float q = h * 1024;
    int i = min((int)q, 1023);
    float4 o = mix(tab.read(uint2(i, 0)), tab.read(uint2((i + 1) & 1023, 0)), q - i);
    float g = o.b * T(tab, 1, Y).r * T(tab, 1, c / gc.P.w).g;
    float a1 = (a * o.r - b * o.g) * g, b1 = (a * o.g + b * o.r) * g;
    float3 r = float3(a1 * 2 / 3, -a1 / 3 + b1 * 0.57735027, -a1 / 3 - b1 * 0.57735027);
    return float4(r + Y + o.a * min(1.0f, c / (gc.P.w * 0.2)) - dot(r, w), 1);
}
)";

struct Const { float s[4], o[4], p[4], dmin[4], dmax[4]; };
struct Pso { id<MTLRenderPipelineState> f32, f16; };
struct Trans { Pso ps; std::vector<id<MTLTexture>> tex; std::vector<bool> lineal; };
struct LutT { id<MTLTexture> t; int n = 0; float a[3], b[3]; };

class ColorMtl final : public ColorGpu {
public:
    bool Init(const ColorPaquete& p, void* dev, void* cola, std::string& err) override {
        paq_ = &p;
        dev_ = (__bridge id<MTLDevice>)dev;
        cola_ = (__bridge id<MTLCommandQueue>)cola;
        lib_ = Biblioteca(kComun, err);
        if (!lib_ || !Par(lib_, @"PSCdl", cdl_, err) || !Par(lib_, @"PSCopia", copia_, err) || !Par(lib_, @"PSLut", lutp_, err) ||
            !Par(lib_, @"PSRgb", rgb_, err) || !Par(lib_, @"PSHue", hue_, err)) return false;
        MTLSamplerDescriptor* s = [MTLSamplerDescriptor new];
        s.minFilter = s.magFilter = MTLSamplerMinMagFilterLinear;
        s.sAddressMode = s.tAddressMode = MTLSamplerAddressModeClampToEdge;
        lin_ = [dev_ newSamplerStateWithDescriptor:s];
        s.minFilter = s.magFilter = MTLSamplerMinMagFilterNearest;
        pto_ = [dev_ newSamplerStateWithDescriptor:s];
        return true;
    }
    bool Prepara(const std::string& id, std::string& err) override { return Pide(id, err) != nullptr; }
    bool Lista(const std::string& id) override { std::lock_guard<std::mutex> l(mTrans_); return trans_.count(id) || malas_.count(id); }
    void Recicla() override {
        for (auto i = viejas_.begin(); i != viejas_.end();)
            if (--i->second <= 0) i = viejas_.erase(i);
            else ++i;
        for (auto i = tablas_.begin(); i != tablas_.end();)  // al mover una curva sale una tabla nueva en cada cuadro
            if (++i->second.second > 120) i = tablas_.erase(i);
            else ++i;
    }
    int CreaLut(const Lut3D& l, std::string& err) override {
        const int n = l.size;
        if (n < 2 || (int)l.rgb.size() < n * n * n * 3) { err = "LUT no válido"; return -1; }
        std::vector<float> v((size_t)n * n * n * 4, 1.0f);
        for (size_t i = 0; i < (size_t)n * n * n; ++i) memcpy(&v[i * 4], &l.rgb[i * 3], 12);
        MTLTextureDescriptor* d = [MTLTextureDescriptor new];
        d.textureType = MTLTextureType3D;
        d.pixelFormat = MTLPixelFormatRGBA32Float;
        d.width = d.height = d.depth = n;
        d.usage = MTLTextureUsageShaderRead;
        LutT x;
        x.t = [dev_ newTextureWithDescriptor:d];
        if (!x.t) { err = "el LUT no cabe en la GPU"; return -1; }
        [x.t replaceRegion:MTLRegionMake3D(0, 0, 0, n, n, n) mipmapLevel:0 slice:0 withBytes:v.data() bytesPerRow:n * 16 bytesPerImage:n * n * 16];
        x.n = n;
        for (int i = 0; i < 3; ++i) { x.a[i] = l.domainMin[i]; x.b[i] = l.domainMax[i]; }
        luts_[++sig_] = x;
        return sig_;
    }
    void BorraLut(int id) override { luts_.erase(id); }

    bool Procesa(void* src, int w, int h, const std::vector<PasoColor>& pasos, int destino, std::string& err) override {
        id<MTLTexture> in = (__bridge id<MTLTexture>)src;
        if (!in || w < 1 || h < 1) return false;
        const int sw = (int)in.width, sh = (int)in.height;
        std::vector<PasoColor> ps = pasos;
        if (ps.empty() || sw != w || sh != h) ps.push_back(PasoColor());
        id<MTLTexture> out = Asegura(dest_[destino], w, h, MTLPixelFormatRGBA16Float);
        if (!out) { err = "sin memoria en la GPU"; return false; }
        @autoreleasepool {
            id<MTLCommandBuffer> cb = [cola_ commandBuffer];
            for (size_t i = 0; i < ps.size(); ++i) {
                const PasoColor& p = ps[i];
                const bool fin = i + 1 == ps.size();
                id<MTLTexture> t = fin ? out : Asegura(tmp_[i & 1], sw, sh, MTLPixelFormatRGBA32Float);
                if (!t) { err = "sin memoria en la GPU"; return false; }
                Const c = {};
                const Pso* pso = &copia_;
                const Trans* tr = nullptr;
                id<MTLTexture> lt = nil;
                if (p.tipo == PasoColor::Transforma) {
                    tr = Pide(p.id, err);
                    if (!tr) return false;
                    pso = &tr->ps;
                } else if (p.tipo == PasoColor::CdlP) {
                    pso = &cdl_;
                    for (int k = 0; k < 3; ++k) { c.s[k] = (float)p.cdl.s[k]; c.o[k] = (float)p.cdl.o[k]; c.p[k] = (float)p.cdl.p[k]; }
                    c.s[3] = (float)p.cdl.sat;
                    c.o[3] = p.recorta ? 1.0f : 0.0f;
                } else if (p.tipo == PasoColor::Lut && luts_.count(p.lut)) {
                    const LutT& l = luts_[p.lut];
                    pso = &lutp_;
                    c.p[3] = (float)l.n;
                    c.s[0] = p.escala;
                    memcpy(c.dmin, l.a, 12);
                    memcpy(c.dmax, l.b, 12);
                    lt = l.t;
                } else if (p.tipo == PasoColor::Rgb || p.tipo == PasoColor::Hue) {
                    lt = Tabla(p);
                    if (!lt) { err = "sin memoria en la GPU"; return false; }
                    pso = p.tipo == PasoColor::Rgb ? &rgb_ : &hue_;
                    c.p[3] = p.escala;
                }
                if (pso == &copia_) c.p[3] = fin && (sw != w || sh != h) ? 1.0f : 0.0f;
                MTLRenderPassDescriptor* rp = [MTLRenderPassDescriptor new];
                rp.colorAttachments[0].texture = t;
                rp.colorAttachments[0].loadAction = MTLLoadActionDontCare;
                rp.colorAttachments[0].storeAction = MTLStoreActionStore;
                id<MTLRenderCommandEncoder> e = [cb renderCommandEncoderWithDescriptor:rp];
                [e setRenderPipelineState:t.pixelFormat == MTLPixelFormatRGBA16Float ? pso->f16 : pso->f32];
                [e setFragmentTexture:in atIndex:0];
                [e setFragmentSamplerState:lin_ atIndex:0];
                [e setFragmentBytes:&c length:sizeof(c) atIndex:0];
                if (lt) [e setFragmentTexture:lt atIndex:1];
                if (tr)
                    for (size_t k = 0; k < tr->tex.size(); ++k) {
                        [e setFragmentTexture:tr->tex[k] atIndex:k + 1];
                        [e setFragmentSamplerState:tr->lineal[k] ? lin_ : pto_ atIndex:k + 1];
                    }
                [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
                [e endEncoding];
                in = t;
            }
            [cb commit];
        }
        return true;
    }
    bool Sube(const float* rgb, int w, int h, int destino) override {
        std::vector<float> v((size_t)w * h * 4, 1.0f);
        for (size_t i = 0; i < (size_t)w * h; ++i) memcpy(&v[i * 4], rgb + i * 3, 12);
        id<MTLBuffer> b = [dev_ newBufferWithBytes:v.data() length:v.size() * 4 options:MTLResourceStorageModeShared];
        dest_[destino] = nil;
        id<MTLTexture> t = Asegura(dest_[destino], w, h, MTLPixelFormatRGBA32Float);
        if (!t || !b) return false;
        id<MTLCommandBuffer> cb = [cola_ commandBuffer];
        id<MTLBlitCommandEncoder> e = [cb blitCommandEncoder];
        [e copyFromBuffer:b sourceOffset:0 sourceBytesPerRow:w * 16 sourceBytesPerImage:w * h * 16 sourceSize:MTLSizeMake(w, h, 1)
                toTexture:t destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0, 0, 0)];
        [e endEncoding];
        [cb commit];
        return true;
    }
    bool Lee(int destino, std::vector<float>& rgb, int& w, int& h) override {
        auto i = dest_.find(destino);
        if (i == dest_.end() || !i->second) return false;
        id<MTLTexture> t = i->second;
        w = (int)t.width;
        h = (int)t.height;
        const bool f16 = t.pixelFormat == MTLPixelFormatRGBA16Float;
        const size_t row = (size_t)w * (f16 ? 8 : 16);
        id<MTLBuffer> b = [dev_ newBufferWithLength:row * h options:MTLResourceStorageModeShared];
        id<MTLCommandBuffer> cb = [cola_ commandBuffer];
        id<MTLBlitCommandEncoder> e = [cb blitCommandEncoder];
        [e copyFromTexture:t sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0) sourceSize:MTLSizeMake(w, h, 1)
                  toBuffer:b destinationOffset:0 destinationBytesPerRow:row destinationBytesPerImage:row * h];
        [e endEncoding];
        [cb commit];
        [cb waitUntilCompleted];
        rgb.resize((size_t)w * h * 3);
        for (size_t k = 0; k < (size_t)w * h; ++k)
            for (int c = 0; c < 3; ++c) rgb[k * 3 + c] = f16 ? Medio(((const uint16_t*)b.contents)[k * 4 + c]) : ((const float*)b.contents)[k * 4 + c];
        return true;
    }
    void Libera(int d) override { auto i = dest_.find(d); if (i != dest_.end()) { viejas_.push_back({i->second, 3}); dest_.erase(i); } }
    bool Hay(int d) const override { auto i = dest_.find(d); return i != dest_.end() && i->second; }
    void* Textura(int d) const override { return Nativa(d); }
    void* Nativa(int d) const override { auto i = dest_.find(d); return i == dest_.end() ? nullptr : (__bridge void*)i->second; }

private:
    static float Medio(uint16_t v) {
        const uint32_t s = (uint32_t)(v >> 15) << 31, e = (v >> 10) & 31, m = v & 1023;
        if (e == 0) { const float f = m / 16777216.0f; return s ? -f : f; }
        const uint32_t b = e == 31 ? s | 0x7F800000u | m << 13 : s | (e + 112) << 23 | m << 13;
        float f;
        memcpy(&f, &b, 4);
        return f;
    }
    id<MTLLibrary> Biblioteca(const std::string& s, std::string& err) {
        MTLCompileOptions* o = [MTLCompileOptions new];
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        o.fastMathEnabled = NO;  // mismos resultados que en Windows
#pragma clang diagnostic pop
        NSError* e = nil;
        id<MTLLibrary> l = [dev_ newLibraryWithSource:@(s.c_str()) options:o error:&e];
        if (!l) err = std::string("error en un shader de color: ") + (e ? e.localizedDescription.UTF8String : "?");
        return l;
    }
    bool Par(id<MTLLibrary> l, NSString* fn, Pso& p, std::string& err) {
        for (int k = 0; k < 2; ++k) {
            MTLRenderPipelineDescriptor* d = [MTLRenderPipelineDescriptor new];
            d.vertexFunction = [lib_ newFunctionWithName:@"VS"];
            d.fragmentFunction = [l newFunctionWithName:fn];
            d.colorAttachments[0].pixelFormat = k ? MTLPixelFormatRGBA16Float : MTLPixelFormatRGBA32Float;
            NSError* e = nil;
            id<MTLRenderPipelineState> s = [dev_ newRenderPipelineStateWithDescriptor:d error:&e];
            if (!s) { err = std::string("error en un shader de color: ") + (e ? e.localizedDescription.UTF8String : "?"); return false; }
            (k ? p.f16 : p.f32) = s;
        }
        return true;
    }
    id<MTLTexture> Asegura(id<MTLTexture> __strong& t, int w, int h, MTLPixelFormat f) {
        if (t && (int)t.width == w && (int)t.height == h && t.pixelFormat == f) return t;
        MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:f width:w height:h mipmapped:NO];
        d.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
        d.storageMode = MTLStorageModePrivate;
        if (t) viejas_.push_back({t, 3});  // la interfaz puede estar dibujándola
        t = [dev_ newTextureWithDescriptor:d];
        return t;
    }
    id<MTLTexture> Tabla(const PasoColor& p) {
        auto i = tablas_.find(p.id);
        if (i != tablas_.end()) { i->second.second = 0; return i->second.first; }
        if (!p.tabla || p.tabla->size() < (size_t)kTablaCurvas * 8) return nil;
        MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Float width:kTablaCurvas height:2 mipmapped:NO];
        d.usage = MTLTextureUsageShaderRead;
        id<MTLTexture> t = [dev_ newTextureWithDescriptor:d];
        if (!t) return nil;
        [t replaceRegion:MTLRegionMake2D(0, 0, kTablaCurvas, 2) mipmapLevel:0 withBytes:p.tabla->data() bytesPerRow:kTablaCurvas * 16];
        tablas_[p.id] = {t, 0};
        return t;
    }
    const Trans* Pide(const std::string& id, std::string& err) {
        {
            std::lock_guard<std::mutex> l(mTrans_);
            auto i = trans_.find(id);
            if (i != trans_.end()) return &i->second;
        }
        const std::string s = paq_->Texto(id + "/metal");
        if (s.empty()) { err = "no existe la transformación " + id; return nullptr; }
        Trans t;
        std::string args, uso;
        int n = 1;
        for (const auto& x : paq_->Tablas(id)) {
            const std::string k = std::to_string(n++);
            args += ", texture2d<float> t" + k + " [[texture(" + k + ")]], sampler s" + k + " [[sampler(" + k + ")]]";
            uso += "t" + k + ", s" + k + ", ";
            std::vector<float> v((size_t)x.w * x.h * 4, 1.0f);
            for (size_t q = 0; q < (size_t)x.w * x.h; ++q)
                for (int c = 0; c < 3; ++c) v[q * 4 + c] = x.v[q * x.canales + (x.canales == 1 ? 0 : c)];
            MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Float width:x.w height:x.h mipmapped:NO];
            d.usage = MTLTextureUsageShaderRead;
            id<MTLTexture> tx = [dev_ newTextureWithDescriptor:d];
            [tx replaceRegion:MTLRegionMake2D(0, 0, x.w, x.h) mipmapLevel:0 withBytes:v.data() bytesPerRow:x.w * 16];
            t.tex.push_back(tx);
            t.lineal.push_back(x.lineal);
        }
        const std::string todo = "#include <metal_stdlib>\nusing namespace metal;\n" + s +
            "\nstruct PxV { float4 pos [[position]]; float2 uv; };\nfragment float4 PSMain(PxV in [[stage_in]], texture2d<float> pxSrc [[texture(0)]]" + args +
            ") { return float4(PxColor(" + uso + "float4(pxSrc.read(uint2(in.pos.xy)).rgb, 1)).rgb, 1); }\n";
        id<MTLLibrary> l = Biblioteca(todo, err);
        const bool ok = l && Par(l, @"PSMain", t.ps, err);
        std::lock_guard<std::mutex> ce(mTrans_);
        if (!ok) { malas_.insert(id); return nullptr; }
        auto i = trans_.find(id);
        if (i != trans_.end()) return &i->second;  // la preparó otro hilo a la vez
        return &(trans_[id] = t);
    }

    const ColorPaquete* paq_ = nullptr;
    id<MTLDevice> dev_;
    id<MTLCommandQueue> cola_;
    id<MTLLibrary> lib_;
    Pso cdl_, copia_, lutp_, rgb_, hue_;
    id<MTLSamplerState> lin_, pto_;
    std::mutex mTrans_;
    std::map<std::string, Trans> trans_;
    std::set<std::string> malas_;
    std::vector<std::pair<id<MTLTexture>, int>> viejas_;
    std::map<int, LutT> luts_;
    std::map<std::string, std::pair<id<MTLTexture>, int>> tablas_;  // de las curvas, y cuánto llevan sin usarse
    int sig_ = 0;
    std::map<int, id<MTLTexture>> dest_;
    id<MTLTexture> tmp_[2];
};
}  // namespace

std::unique_ptr<ColorGpu> CreaColorGpu() { return std::make_unique<ColorMtl>(); }
