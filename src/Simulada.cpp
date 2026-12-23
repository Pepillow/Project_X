#include "Simulada.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <map>
#include <mutex>
#include <thread>

#include "nucleo/Compositor.h"
#include "nucleo/FileInput.h"

namespace {
std::atomic<bool> hayCable{true};
std::mutex mUlt;
std::map<std::string, SalidaSimulada> ult;

struct Modo { int w, h; double fps; };
Modo DeClave(const std::string& k) { return {k.compare(0, 4, "2160") == 0 ? 3840 : 1920, k.compare(0, 4, "2160") == 0 ? 2160 : 1080, std::max(1.0, atof(k.c_str() + 5))}; }

class Entrada final : public ICapture {
public:
    Entrada() {
        std::vector<uint16_t> y(1920), c(960, 512);
        img_.resize((size_t)5120 * 1080);
        for (int x = 0; x < 1920; ++x) y[x] = (uint16_t)(64 + x * 876 / 1919);
        for (int i = 0; i < 1080; ++i) PackV210Line(y.data(), c.data(), c.data(), 1920, &img_[(size_t)i * 5120]);
    }
    bool Start(std::string&) override { t0_ = std::chrono::steady_clock::now(); return true; }
    void Stop() override {}
    CaptureStatus GetStatus() override {
        CaptureStatus s;
        s.signal = hayCable;
        s.modeName = s.modeKey = "1080p25";
        s.fps = 25;
        s.timecode = "10:00:00:00";
        s.callbacks = N();
        s.frames = s.callbacks;
        return s;
    }
    uint64_t WithLatestFrame(uint64_t visto, const FrameFn& f) override {
        const uint64_t n = N();
        if (!hayCable || n <= visto) return visto;
        f(img_.data(), 1920, 1080, 5120, false, 1);
        return n;
    }
    bool TenBit() const override { return true; }
    void Retain() override { ++r_; }
    void Drop() override { if (--r_ == 0) delete this; }

private:
    uint64_t N() const { return 1 + (uint64_t)(std::chrono::duration<double>(std::chrono::steady_clock::now() - t0_).count() * 25); }
    std::atomic<int> r_{1};
    std::vector<uint8_t> img_;
    std::chrono::steady_clock::time_point t0_;
};

class Sale final : public IPlayout {
public:
    explicit Sale(std::string id) : id_(std::move(id)) {}
    ~Sale() override { Stop(); }
    bool Start(const std::string& k, int, bool, RenderFn render, std::string&) override {
        const Modo m = DeClave(k);
        w_ = m.w; h_ = m.h; nombre_ = k;
        sigue_ = true;
        hilo_ = std::thread([this, render, m] {
            SalidaSimulada s;
            s.w = m.w; s.h = m.h; s.fila = Compositor::V210RowBytes(m.w);
            s.datos.resize((size_t)s.fila * m.h);
            while (sigue_) {
                const auto t = std::chrono::steady_clock::now();
                render(s.datos.data(), s.fila);
                ++s.cuadros;
                { std::lock_guard<std::mutex> l(mUlt); ult[id_] = s; }
                std::this_thread::sleep_until(t + std::chrono::duration<double>(1 / m.fps));
            }
        });
        return true;
    }
    void Stop() override { sigue_ = false; if (hilo_.joinable()) hilo_.join(); }
    int Width() const override { return w_; }
    int Height() const override { return h_; }
    std::string ModeName() const override { return nombre_; }
    uint64_t Late() const override { return 0; }
    uint64_t Dropped() const override { return 0; }
    double LastRenderMs() const override { return 0; }
    void Retain() override { ++r_; }
    void Drop() override { if (--r_ == 0) delete this; }

private:
    std::string id_, nombre_;
    int w_ = 0, h_ = 0;
    std::atomic<int> r_{1};
    std::atomic<bool> sigue_{false};
    std::thread hilo_;
};

class Toma final : public IConnector {
public:
    Toma(std::string id, std::string n) : id_(std::move(id)), n_(std::move(n)) {}
    std::string Id() const override { return id_; }
    DeviceInfo Query() override {
        DeviceInfo d;
        d.vendor = "Simulada";
        d.name = n_;
        d.hasInput = d.hasOutput = d.active = true;
        d.duplex = "half duplex";
        return d;
    }
    ICapture* CreateCapture(int, const std::string&, bool) override { return new Entrada(); }
    IPlayout* CreatePlayout() override { return new Sale(id_); }
    bool OutputMode(const std::string& k, VideoMode& m) override {
        const Modo x = DeClave(k);
        m.key = m.name = k;
        m.w = x.w; m.h = x.h; m.fps = x.fps;
        return true;
    }

private:
    std::string id_, n_;
};
}  // namespace

std::unique_ptr<IConnector> TomaSimulada(const std::string& id, const std::string& n) { return std::make_unique<Toma>(id, n); }
void SenalSimulada(bool hay) { hayCable = hay; }
SalidaSimulada UltimoCuadro(const std::string& id) { std::lock_guard<std::mutex> l(mUlt); return ult[id]; }
