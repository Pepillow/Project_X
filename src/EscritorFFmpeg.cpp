// ProRes en un .mov con FFmpeg (Windows). El codificador es prores_aw: con una imagen con grano gasta cinco veces menos que prores_ks
// (un núcleo por cámara en HD a 25) y se parece más al original.
#include "Escritor.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>
#include <thread>

#define __STDC_CONSTANT_MACROS
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/opt.h>
}
#include "nucleo/FFmpegLib.h"

namespace {
struct Ff {
#define FF_FN(name) decltype(&::name) name = nullptr;
    FF_FN(avformat_alloc_output_context2) FF_FN(avformat_new_stream) FF_FN(avio_open) FF_FN(avio_closep) FF_FN(avformat_write_header) FF_FN(av_interleaved_write_frame)
    FF_FN(av_write_trailer) FF_FN(avformat_free_context) FF_FN(avcodec_find_encoder_by_name) FF_FN(avcodec_alloc_context3) FF_FN(avcodec_free_context) FF_FN(avcodec_open2)
    FF_FN(avcodec_send_frame) FF_FN(avcodec_receive_packet) FF_FN(avcodec_parameters_from_context) FF_FN(av_packet_alloc) FF_FN(av_packet_free) FF_FN(av_packet_unref)
    FF_FN(av_packet_rescale_ts) FF_FN(av_frame_alloc) FF_FN(av_frame_free) FF_FN(av_frame_get_buffer) FF_FN(av_frame_make_writable) FF_FN(av_dict_set) FF_FN(av_dict_free) FF_FN(av_opt_set)
#undef FF_FN
    bool ok = false;
};
const Ff& Lib() {
    static Ff f;
    static std::once_flag una;
    std::call_once(una, [] {
        void* u = ffmpeg::LoadLib("avutil");
        ffmpeg::LoadLib("swresample");
        void* c = ffmpeg::LoadLib("avcodec");
        void* fm = ffmpeg::LoadLib("avformat");
        bool ok = u && c && fm;
#define FF_GET(lib, name) f.name = (decltype(f.name))ffmpeg::Sym(lib, #name); ok = ok && f.name;
        FF_GET(fm, avformat_alloc_output_context2) FF_GET(fm, avformat_new_stream) FF_GET(fm, avio_open) FF_GET(fm, avio_closep) FF_GET(fm, avformat_write_header) FF_GET(fm, av_interleaved_write_frame)
        FF_GET(fm, av_write_trailer) FF_GET(fm, avformat_free_context) FF_GET(c, avcodec_find_encoder_by_name) FF_GET(c, avcodec_alloc_context3) FF_GET(c, avcodec_free_context) FF_GET(c, avcodec_open2)
        FF_GET(c, avcodec_send_frame) FF_GET(c, avcodec_receive_packet) FF_GET(c, avcodec_parameters_from_context) FF_GET(c, av_packet_alloc) FF_GET(c, av_packet_free) FF_GET(c, av_packet_unref)
        FF_GET(c, av_packet_rescale_ts) FF_GET(u, av_frame_alloc) FF_GET(u, av_frame_free) FF_GET(u, av_frame_get_buffer) FF_GET(u, av_frame_make_writable) FF_GET(u, av_dict_set) FF_GET(u, av_dict_free) FF_GET(u, av_opt_set)
#undef FF_GET
        f.ok = ok;
    });
    return f;
}

class Escritor final : public IEscritor {
public:
    ~Escritor() override { Suelta(); }
    bool Abre(const std::string& ruta, int w, int h, double fps, bool rgb, int perfil, const std::string& tc, std::string& err) override {
        const Ff& f = Lib();
        w_ = w;
        h_ = h;
        rgb_ = rgb;
        const double r = std::round(fps);
        fps_ = std::fabs(fps - r) > .004 ? AVRational{(int)std::ceil(fps) * 1000, 1001} : AVRational{(int)r, 1};
        const AVCodec* cod = f.avcodec_find_encoder_by_name("prores_aw");
        const bool aw = cod != nullptr;
        if (!aw) cod = f.avcodec_find_encoder_by_name("prores_ks");
        if (!cod) { err = "este FFmpeg no codifica ProRes"; return false; }
        for (int va = 0; va < 2; ++va) {  // primero, de forma que un corte de luz no estropee lo ya grabado; si este FFmpeg no lo tiene, normal
            Suelta();
            if (f.avformat_alloc_output_context2(&fmt_, nullptr, "mov", ruta.c_str()) < 0 || !fmt_) { err = "no se puede preparar el .mov"; return false; }
            st_ = f.avformat_new_stream(fmt_, nullptr);
            cc_ = f.avcodec_alloc_context3(cod);
            cc_->width = w;
            cc_->height = h;
            cc_->pix_fmt = rgb ? AV_PIX_FMT_YUV444P10 : AV_PIX_FMT_YUV422P10;
            cc_->time_base = AVRational{fps_.den, fps_.num};
            cc_->framerate = fps_;
            cc_->color_range = AVCOL_RANGE_MPEG;
            cc_->colorspace = AVCOL_SPC_BT709;
            cc_->thread_count = (int)std::clamp(std::thread::hardware_concurrency() / 2, 2u, 12u);
            cc_->thread_type = FF_THREAD_FRAME | FF_THREAD_SLICE;
            if (fmt_->oformat->flags & AVFMT_GLOBALHEADER) cc_->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
            if (aw) cc_->profile = rgb ? 4 : perfil;
            else f.av_opt_set(cc_->priv_data, "profile", rgb ? "4444" : perfil == 0 ? "proxy" : perfil == 1 ? "lt" : perfil == 3 ? "hq" : "standard", 0);
            f.av_opt_set(cc_->priv_data, "vendor", "apl0", 0);
            if (f.avcodec_open2(cc_, cod, nullptr) < 0) { err = "no se puede abrir el codificador ProRes"; return false; }
            f.avcodec_parameters_from_context(st_->codecpar, cc_);
            st_->time_base = cc_->time_base;
            st_->avg_frame_rate = st_->r_frame_rate = fps_;
            if (!tc.empty()) f.av_dict_set(&st_->metadata, "timecode", tc.c_str(), 0);
            if (f.avio_open(&fmt_->pb, ruta.c_str(), AVIO_FLAG_WRITE) < 0) { err = "no se puede crear " + ruta; return false; }
            AVDictionary* op = nullptr;
            if (!va) { f.av_dict_set(&op, "movflags", "+hybrid_fragmented", 0); f.av_dict_set(&op, "frag_duration", "1000000", 0); fmt_->flags |= AVFMT_FLAG_FLUSH_PACKETS; }
            const int e = f.avformat_write_header(fmt_, &op);
            f.av_dict_free(&op);
            if (e >= 0) break;
            if (va) { err = "no se puede empezar el .mov"; return false; }
        }
        cabecera_ = true;
        pkt_ = f.av_packet_alloc();
        fr_ = f.av_frame_alloc();
        fr_->format = cc_->pix_fmt;
        fr_->width = w;
        fr_->height = h;
        fr_->color_range = AVCOL_RANGE_MPEG;
        if (f.av_frame_get_buffer(fr_, 0) < 0) { err = "no hay memoria"; return false; }
        return true;
    }
    bool Cuadro(const uint8_t* d, int fila, int fmt, int64_t n, std::string& err) override {
        const Ff& f = Lib();
        if (f.av_frame_make_writable(fr_) < 0) { err = "no hay memoria"; return false; }
        for (int y = 0; y < h_; ++y) {
            const uint8_t* s = d + (size_t)fila * y;
            uint16_t* p[3];
            for (int k = 0; k < 3; ++k) p[k] = (uint16_t*)(fr_->data[k] + (ptrdiff_t)fr_->linesize[k] * y);
            if (fmt == 1) PlanosV210(s, w_, p[0], p[1], p[2]);
            else if (fmt == 0) PlanosUyvy(s, w_, p[0], p[1], p[2]);
            else PlanosRgb(s, w_, fmt == 3, p[0], p[1], p[2]);
        }
        fr_->pts = n;
        if (f.avcodec_send_frame(cc_, fr_) < 0) { err = "el codificador ProRes ha fallado"; return false; }
        return Saca(err);
    }
    bool Cierra(std::string& err) override {
        if (!cabecera_) { Suelta(); return true; }
        const Ff& f = Lib();
        f.avcodec_send_frame(cc_, nullptr);
        bool ok = Saca(err);
        ok = f.av_write_trailer(fmt_) >= 0 && ok;
        cabecera_ = false;
        ok = f.avio_closep(&fmt_->pb) >= 0 && ok;
        Suelta();
        if (!ok && err.empty()) err = "no se ha podido cerrar el .mov: puede que el disco esté lleno";
        return ok;
    }

private:
    bool Saca(std::string& err) {
        const Ff& f = Lib();
        while (f.avcodec_receive_packet(cc_, pkt_) == 0) {
            f.av_packet_rescale_ts(pkt_, cc_->time_base, st_->time_base);
            pkt_->stream_index = st_->index;
            if (f.av_interleaved_write_frame(fmt_, pkt_) < 0) { err = "no se puede escribir en el disco: puede que esté lleno"; return false; }
        }
        return true;
    }
    void Suelta() {
        const Ff& f = Lib();
        if (!f.ok) return;
        if (fmt_ && fmt_->pb) f.avio_closep(&fmt_->pb);
        if (cc_) f.avcodec_free_context(&cc_);
        if (pkt_) f.av_packet_free(&pkt_);
        if (fr_) f.av_frame_free(&fr_);
        if (fmt_) f.avformat_free_context(fmt_);
        fmt_ = nullptr;
        st_ = nullptr;
        cabecera_ = false;
    }
    AVFormatContext* fmt_ = nullptr;
    AVStream* st_ = nullptr;
    AVCodecContext* cc_ = nullptr;
    AVPacket* pkt_ = nullptr;
    AVFrame* fr_ = nullptr;
    AVRational fps_{25, 1};
    int w_ = 0, h_ = 0;
    bool rgb_ = false, cabecera_ = false;
};
}  // namespace

std::unique_ptr<IEscritor> CreaEscritor() { return Lib().ok ? std::make_unique<Escritor>() : nullptr; }
