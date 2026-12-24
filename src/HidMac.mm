// Escrito sin probar: falta compilarlo y probarlo en un Mac
#include "Hid.h"

#import <AppKit/AppKit.h>
#import <IOKit/hid/IOHIDManager.h>

#include <algorithm>
#include <cstring>
#include <deque>

namespace {
const CFStringRef kModo = CFSTR("ProjectXHid");
class HidMac : public IHid {
public:
    ~HidMac() override {
        if (!d_) return;
        if (abierto_) {
            IOHIDDeviceRegisterInputReportCallback(d_, in_, sizeof(in_), nullptr, nullptr);
            IOHIDDeviceUnscheduleFromRunLoop(d_, CFRunLoopGetCurrent(), kModo);
            IOHIDDeviceClose(d_, kIOHIDOptionsTypeNone);
        }
        CFRelease(d_);
    }
    bool Abre(uint64_t id, std::string& err) {
        const io_service_t s = IOServiceGetMatchingService(MACH_PORT_NULL, IORegistryEntryIDMatching(id));
        if (!s) { err = "ya no está"; return false; }
        d_ = IOHIDDeviceCreate(kCFAllocatorDefault, s);
        IOObjectRelease(s);
        if (!d_ || IOHIDDeviceOpen(d_, kIOHIDOptionsTypeNone) != kIOReturnSuccess) { err = "no se puede abrir"; return false; }
        abierto_ = true;
        IOHIDDeviceRegisterInputReportCallback(d_, in_, sizeof(in_), Llega, this);
        IOHIDDeviceRegisterRemovalCallback(d_, Fuera, this);
        IOHIDDeviceScheduleWithRunLoop(d_, CFRunLoopGetCurrent(), kModo);  // el hilo que lo abre es el que lo lee
        return true;
    }
    bool Escribe(const uint8_t* d, size_t n) override { return !fuera_ && IOHIDDeviceSetReport(d_, kIOHIDReportTypeOutput, d[0], d, (CFIndex)n) == kIOReturnSuccess; }
    bool Caracteristica(const uint8_t* d, size_t n) override { return !fuera_ && IOHIDDeviceSetReport(d_, kIOHIDReportTypeFeature, d[0], d, (CFIndex)n) == kIOReturnSuccess; }
    int Lee(uint8_t* d, size_t n, int ms) override {
        if (cola_.empty() && !fuera_) CFRunLoopRunInMode(kModo, ms / 1000.0, true);
        if (cola_.empty()) return fuera_ ? -1 : 0;
        const std::vector<uint8_t> v = cola_.front();
        cola_.pop_front();
        const size_t q = std::min(n, v.size());
        std::memcpy(d, v.data(), q);
        return (int)q;
    }

private:
    static void Llega(void* yo, IOReturn r, void*, IOHIDReportType, uint32_t, uint8_t* p, CFIndex n) { if (r == kIOReturnSuccess) ((HidMac*)yo)->cola_.emplace_back(p, p + n); }
    static void Fuera(void* yo, IOReturn, void*) { ((HidMac*)yo)->fuera_ = true; CFRunLoopStop(CFRunLoopGetCurrent()); }
    IOHIDDeviceRef d_ = nullptr;
    bool abierto_ = false, fuera_ = false;
    uint8_t in_[1024];
    std::deque<std::vector<uint8_t>> cola_;
};
}  // namespace

std::vector<HidInfo> hid::Lista(int vid) {
    std::vector<HidInfo> v;
    IOHIDManagerRef m = IOHIDManagerCreate(kCFAllocatorDefault, kIOHIDOptionsTypeNone);
    if (!m) return v;
    @autoreleasepool {
        IOHIDManagerSetDeviceMatching(m, (__bridge CFDictionaryRef)@{@kIOHIDVendorIDKey: @(vid)});
        NSSet* s = CFBridgingRelease(IOHIDManagerCopyDevices(m));
        for (id x in s) {
            IOHIDDeviceRef d = (__bridge IOHIDDeviceRef)x;
            uint64_t id = 0;
            int pid = 0;
            if (IORegistryEntryGetRegistryEntryID(IOHIDDeviceGetService(d), &id) != KERN_SUCCESS) continue;
            CFTypeRef p = IOHIDDeviceGetProperty(d, CFSTR(kIOHIDProductIDKey));
            if (p && CFGetTypeID(p) == CFNumberGetTypeID()) CFNumberGetValue((CFNumberRef)p, kCFNumberIntType, &pid);
            HidInfo i;
            i.ruta = std::to_string(id);
            i.pid = pid;
            v.push_back(i);
        }
    }
    CFRelease(m);
    return v;
}
std::unique_ptr<IHid> hid::Abre(const std::string& ruta, std::string& err) {
    auto h = std::make_unique<HidMac>();
    if (!h->Abre(std::stoull(ruta), err)) return nullptr;
    return h;
}
bool hid::ElgatoAbierto() {
    @autoreleasepool { return [NSRunningApplication runningApplicationsWithBundleIdentifier:@"com.elgato.StreamDeck"].count > 0; }
}
