#include "Hid.h"

#include <windows.h>
extern "C" {
#include <hidsdi.h>
}
#include <setupapi.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cstring>
#include <cwctype>

namespace {
std::string U8(const std::wstring& w) {
    std::string s((size_t)WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr), 0);
    if (!s.empty()) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], (int)s.size(), nullptr, nullptr);
    return s;
}
std::wstring U16(const std::string& s) {
    std::wstring w((size_t)MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0), 0);
    if (!w.empty()) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], (int)w.size());
    return w;
}
class HidWin : public IHid {
public:
    ~HidWin() override {
        if (h_ != INVALID_HANDLE_VALUE) {
            if (lee_) { CancelIo(h_); DWORD n; GetOverlappedResult(h_, &r_, &n, TRUE); }
            CloseHandle(h_);
        }
        if (r_.hEvent) CloseHandle(r_.hEvent);
        if (w_.hEvent) CloseHandle(w_.hEvent);
    }
    bool Abre(const std::string& ruta, std::string& err) {
        h_ = CreateFileW(U16(ruta).c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
        if (h_ == INVALID_HANDLE_VALUE) { err = "no se puede abrir"; return false; }
        r_.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        w_.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        PHIDP_PREPARSED_DATA p = nullptr;
        if (!HidD_GetPreparsedData(h_, &p)) { err = "no responde"; return false; }
        const bool bien = HidP_GetCaps(p, &c_) == HIDP_STATUS_SUCCESS;
        HidD_FreePreparsedData(p);
        if (!bien || !c_.InputReportByteLength) { err = "no responde"; return false; }
        in_.resize(c_.InputReportByteLength);
        return true;
    }
    bool Escribe(const uint8_t* d, size_t n) override {
        out_.assign(std::max<size_t>(n, c_.OutputReportByteLength), 0);
        std::memcpy(out_.data(), d, n);
        ResetEvent(w_.hEvent);
        DWORD q = 0;
        if (!WriteFile(h_, out_.data(), (DWORD)out_.size(), nullptr, &w_) && GetLastError() != ERROR_IO_PENDING) return false;
        if (WaitForSingleObject(w_.hEvent, 1000) != WAIT_OBJECT_0) { CancelIoEx(h_, &w_); GetOverlappedResult(h_, &w_, &q, TRUE); return false; }
        return GetOverlappedResult(h_, &w_, &q, FALSE) != 0;
    }
    bool Caracteristica(const uint8_t* d, size_t n) override {
        std::vector<uint8_t> b(std::max<size_t>(n, c_.FeatureReportByteLength), 0);
        std::memcpy(b.data(), d, n);
        return HidD_SetFeature(h_, b.data(), (ULONG)b.size()) != 0;
    }
    int Lee(uint8_t* d, size_t n, int ms) override {
        if (!lee_) {
            ResetEvent(r_.hEvent);
            if (!ReadFile(h_, in_.data(), (DWORD)in_.size(), nullptr, &r_) && GetLastError() != ERROR_IO_PENDING) return -1;
            lee_ = true;
        }
        if (WaitForSingleObject(r_.hEvent, (DWORD)ms) != WAIT_OBJECT_0) return 0;
        lee_ = false;
        DWORD q = 0;
        if (!GetOverlappedResult(h_, &r_, &q, FALSE)) return -1;
        q = std::min<DWORD>(q, (DWORD)n);
        std::memcpy(d, in_.data(), q);
        return (int)q;
    }

private:
    HANDLE h_ = INVALID_HANDLE_VALUE;
    OVERLAPPED r_ = {}, w_ = {};
    HIDP_CAPS c_ = {};
    std::vector<uint8_t> in_, out_;
    bool lee_ = false;
};
}  // namespace

std::vector<HidInfo> hid::Lista(int vid) {
    std::vector<HidInfo> v;
    GUID g;
    HidD_GetHidGuid(&g);
    const HDEVINFO s = SetupDiGetClassDevsW(&g, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (s == INVALID_HANDLE_VALUE) return v;
    SP_DEVICE_INTERFACE_DATA d = {};
    d.cbSize = sizeof(d);
    for (DWORD i = 0; SetupDiEnumDeviceInterfaces(s, nullptr, &g, i, &d); ++i) {
        DWORD n = 0;
        SetupDiGetDeviceInterfaceDetailW(s, &d, nullptr, 0, &n, nullptr);
        if (n < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W)) continue;
        std::vector<uint8_t> b(n);
        auto* q = (SP_DEVICE_INTERFACE_DETAIL_DATA_W*)b.data();
        q->cbSize = sizeof(*q);
        if (!SetupDiGetDeviceInterfaceDetailW(s, &d, q, n, nullptr, nullptr)) continue;
        std::wstring r = q->DevicePath;
        std::transform(r.begin(), r.end(), r.begin(), std::towlower);
        // la ruta lleva el fabricante y el modelo: …hid#vid_0fd9&pid_0080…
        const size_t a = r.find(L"vid_"), p = r.find(L"pid_");
        if (a == std::wstring::npos || p == std::wstring::npos || (int)std::wcstol(r.substr(a + 4, 4).c_str(), nullptr, 16) != vid) continue;
        HidInfo x;
        x.ruta = U8(q->DevicePath);
        x.pid = (int)std::wcstol(r.substr(p + 4, 4).c_str(), nullptr, 16);
        v.push_back(x);
    }
    SetupDiDestroyDeviceInfoList(s);
    return v;
}
std::unique_ptr<IHid> hid::Abre(const std::string& ruta, std::string& err) {
    auto h = std::make_unique<HidWin>();
    if (!h->Abre(ruta, err)) return nullptr;
    return h;
}
bool hid::ElgatoAbierto() {
    const HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (s == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W p = {};
    p.dwSize = sizeof(p);
    bool hay = false;
    for (BOOL b = Process32FirstW(s, &p); b && !hay; b = Process32NextW(s, &p)) hay = _wcsicmp(p.szExeFile, L"StreamDeck.exe") == 0;
    CloseHandle(s);
    return hay;
}
