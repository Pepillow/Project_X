// ProRes en un .mov con AVFoundation (macOS), con su pista de timecode.
#import <AVFoundation/AVFoundation.h>
#import <CoreVideo/CoreVideo.h>

#include <cmath>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>
#include <unistd.h>

#include "Escritor.h"

namespace {
class Escritor final : public IEscritor {
public:
    ~Escritor() override { if (w_) [w_ cancelWriting]; }
    bool Abre(const std::string& ruta, int w, int h, double fps, bool rgb, int perfil, const std::string& tc, std::string& err) override {
        @autoreleasepool {
            NSError* e = nil;
            NSURL* u = [NSURL fileURLWithPath:@(ruta.c_str())];
            [[NSFileManager defaultManager] removeItemAtURL:u error:nil];
            w_ = [AVAssetWriter assetWriterWithURL:u fileType:AVFileTypeQuickTimeMovie error:&e];
            if (!w_) { err = "no se puede crear " + ruta; return false; }
            w_.movieFragmentInterval = CMTimeMakeWithSeconds(2, 600);  // si se corta la luz, vale hasta los últimos dos segundos
            const double r = std::round(fps);
            entero_ = (int)std::lround(fps);
            const bool fr = std::fabs(fps - r) > .004;
            dur_ = fr ? CMTimeMake(1001, (int)std::ceil(fps) * 1000) : CMTimeMake(1, (int)r);
            AVVideoCodecType c = AVVideoCodecTypeAppleProRes422;
            if (rgb) c = AVVideoCodecTypeAppleProRes4444;
            else if (@available(macOS 10.15, *)) c = perfil == 0 ? AVVideoCodecTypeAppleProRes422Proxy : perfil == 1 ? AVVideoCodecTypeAppleProRes422LT : perfil == 3 ? AVVideoCodecTypeAppleProRes422HQ : AVVideoCodecTypeAppleProRes422;
            v_ = [AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo outputSettings:@{AVVideoCodecKey : c, AVVideoWidthKey : @(w), AVVideoHeightKey : @(h)}];
            v_.expectsMediaDataInRealTime = YES;
            v_.mediaTimeScale = dur_.timescale;
            tipo_ = rgb ? kCVPixelFormatType_444YpCbCr10 : kCVPixelFormatType_422YpCbCr10;
            ad_ = [AVAssetWriterInputPixelBufferAdaptor assetWriterInputPixelBufferAdaptorWithAssetWriterInput:v_
                sourcePixelBufferAttributes:@{(id)kCVPixelBufferPixelFormatTypeKey : @(tipo_), (id)kCVPixelBufferWidthKey : @(w), (id)kCVPixelBufferHeightKey : @(h)}];
            [w_ addInput:v_];
            int hh, mm, ss, ff;
            char s;
            if (sscanf(tc.c_str(), "%d:%d:%d%c%d", &hh, &mm, &ss, &s, &ff) == 5) {
                const bool df = s == ';';
                CMTimeCodeFormatDescriptionRef d = nullptr;
                CMTimeCodeFormatDescriptionCreate(kCFAllocatorDefault, kCMTimeCodeFormatType_TimeCode32, dur_, (uint32_t)entero_, kCMTimeCodeFlag_24HourMax | (df ? kCMTimeCodeFlag_DropFrame : 0), nullptr, &d);
                t_ = [AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeTimecode outputSettings:nil sourceFormatHint:d];
                [v_ addTrackAssociationWithTrackOfInput:t_ type:AVTrackAssociationTypeTimecode];
                [w_ addInput:t_];
                tcD_ = d;
                long n = ((hh * 60L + mm) * 60 + ss) * entero_ + ff;
                if (df) { const long m = hh * 60L + mm; n -= (entero_ / 15) * (m - m / 10); }
                tcN_ = (int32_t)n;
            }
            if (![w_ startWriting]) { err = "no se puede empezar el .mov"; return false; }
            [w_ startSessionAtSourceTime:kCMTimeZero];
            an_ = w;
            al_ = h;
            return true;
        }
    }
    bool Cuadro(const uint8_t* d, int fila, int fmt, int64_t n, std::string& err) override {
        @autoreleasepool {
            for (int k = 0; !v_.readyForMoreMediaData && k < 2000; ++k) usleep(1000);
            CVPixelBufferRef b = nullptr;
            if (!ad_.pixelBufferPool || CVPixelBufferPoolCreatePixelBuffer(kCFAllocatorDefault, ad_.pixelBufferPool, &b) != kCVReturnSuccess) { err = "no hay memoria"; return false; }
            CVPixelBufferLockBaseAddress(b, 0);
            uint8_t* p = (uint8_t*)CVPixelBufferGetBaseAddress(b);
            const size_t rb = CVPixelBufferGetBytesPerRow(b);
            std::vector<uint16_t> y(an_ + 6), cb(an_ + 6), cr(an_ + 6);
            for (int i = 0; i < al_; ++i) {
                const uint8_t* s = d + (size_t)fila * i;
                if (fmt == 1) { memcpy(p + rb * i, s, std::min(rb, (size_t)fila)); continue; }
                uint32_t* o = (uint32_t*)(p + rb * i);
                if (fmt == 0) {  // a v210
                    PlanosUyvy(s, an_, y.data(), cb.data(), cr.data());
                    for (int x = 0, c = 0; x < an_; x += 6, c += 3, o += 4) {
                        o[0] = cb[c] | y[x] << 10 | cr[c] << 20; o[1] = y[x + 1] | cb[c + 1] << 10 | y[x + 2] << 20;
                        o[2] = cr[c + 1] | y[x + 3] << 10 | cb[c + 2] << 20; o[3] = y[x + 4] | cr[c + 2] << 10 | y[x + 5] << 20;
                    }
                } else {  // v410: Cb, Y y Cr de 10 bits, con dos bits libres abajo
                    PlanosRgb(s, an_, fmt == 3, y.data(), cb.data(), cr.data());
                    for (int x = 0; x < an_; ++x) o[x] = (uint32_t)cb[x] << 2 | (uint32_t)y[x] << 12 | (uint32_t)cr[x] << 22;
                }
            }
            CVPixelBufferUnlockBaseAddress(b, 0);
            CVBufferSetAttachment(b, kCVImageBufferYCbCrMatrixKey, kCVImageBufferYCbCrMatrix_ITU_R_709_2, kCVAttachmentMode_ShouldPropagate);
            const bool ok = [ad_ appendPixelBuffer:b withPresentationTime:CMTimeMultiply(dur_, (int32_t)n)];
            CVPixelBufferRelease(b);
            ult_ = n;
            if (!ok) err = w_.error.localizedDescription.UTF8String ?: "no se puede escribir en el disco";
            return ok;
        }
    }
    bool Cierra(std::string& err) override {
        @autoreleasepool {
            if (!w_) return true;
            if (t_) {  // una muestra que vale para todo el clip
                int32_t be = CFSwapInt32HostToBig(tcN_);
                CMBlockBufferRef bb = nullptr;
                CMBlockBufferCreateWithMemoryBlock(kCFAllocatorDefault, nullptr, 4, kCFAllocatorDefault, nullptr, 0, 4, kCMBlockBufferAssureMemoryNowFlag, &bb);
                CMBlockBufferReplaceDataBytes(&be, bb, 0, 4);
                CMSampleTimingInfo ti = {CMTimeMultiply(dur_, (int32_t)(ult_ + 1)), kCMTimeZero, kCMTimeInvalid};
                const size_t tam = 4;
                CMSampleBufferRef sb = nullptr;
                CMSampleBufferCreate(kCFAllocatorDefault, bb, true, nullptr, nullptr, tcD_, 1, 1, &ti, 1, &tam, &sb);
                for (int k = 0; !t_.readyForMoreMediaData && k < 1000; ++k) usleep(1000);
                [t_ appendSampleBuffer:sb];
                [t_ markAsFinished];
                CFRelease(sb);
                CFRelease(bb);
                CFRelease(tcD_);
            }
            [v_ markAsFinished];
            dispatch_semaphore_t se = dispatch_semaphore_create(0);
            [w_ finishWritingWithCompletionHandler:^{ dispatch_semaphore_signal(se); }];
            dispatch_semaphore_wait(se, DISPATCH_TIME_FOREVER);
            const bool ok = w_.status == AVAssetWriterStatusCompleted;
            if (!ok) err = w_.error.localizedDescription.UTF8String ?: "no se ha podido cerrar el .mov";
            w_ = nil;
            return ok;
        }
    }

private:
    AVAssetWriter* w_ = nil;
    AVAssetWriterInput *v_ = nil, *t_ = nil;
    AVAssetWriterInputPixelBufferAdaptor* ad_ = nil;
    CMTimeCodeFormatDescriptionRef tcD_ = nullptr;
    CMTime dur_ = kCMTimeZero;
    OSType tipo_ = 0;
    int an_ = 0, al_ = 0, entero_ = 25;
    int32_t tcN_ = 0;
    int64_t ult_ = 0;
};
}  // namespace
std::unique_ptr<IEscritor> CreaEscritor() { return std::make_unique<Escritor>(); }
