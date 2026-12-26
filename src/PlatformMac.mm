// Project X en macOS: ventana (GLFW), interfaz con Metal, diálogos, rutas y vigilante.
// Requiere ARC (-fobjc-arc).
#import <AppKit/AppKit.h>
#import <Metal/Metal.h>
#import <QuartzCore/QuartzCore.h>

#define GLFW_INCLUDE_NONE
#define GLFW_EXPOSE_NATIVE_COCOA
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

#include <algorithm>
#include <cerrno>
#include <fcntl.h>
#include <csignal>
#include <spawn.h>
#include <vector>
#include <cstdio>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <mach-o/dyld.h>
#include <thread>
#include <chrono>

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_metal.h"

#include "Compositor.h"
#include "Platform.h"
#include "VideoIO.h"

namespace {

GLFWwindow* gWin = nullptr;
std::vector<std::string> gDropped;  // archivos soltados en la ventana principal
void DropCallback(GLFWwindow*, int n, const char** paths) {
    for (int i = 0; i < n; ++i) gDropped.push_back(paths[i]);
}
id<MTLDevice> gDev;
id<MTLCommandQueue> gQueue;
CAMetalLayer* gLayer;
id<CAMetalDrawable> gDrawable;
MTLRenderPassDescriptor* gPass;
bool gNoDialogs = false;
float gContentScale = 0;  // escala de la pantalla (2 en Retina): para detectar cambios
float gDpiChange = 0;

std::string ExePath() {
    char buf[4096];
    uint32_t n = sizeof(buf);
    if (_NSGetExecutablePath(buf, &n) != 0) return "";
    char real[PATH_MAX];
    return realpath(buf, real) ? std::string(real) : std::string(buf);
}

std::string ResourcePath(const char* name) {
    NSString* p = [[NSBundle mainBundle] pathForResource:@(name) ofType:nil];
    if (p) return p.UTF8String;
    // Fuera de un .app (pruebas): junto al ejecutable o en ../resources
    std::string exe = ExePath();
    std::string dir = exe.substr(0, exe.find_last_of('/') + 1);
    for (std::string c : {dir + name, dir + "../Resources/" + name, dir + "../resources/" + name})
        if (access(c.c_str(), R_OK) == 0) return c;
    return "";
}

float ScaleOf(GLFWwindow* w) {
    float x = 1, y = 1;
    glfwGetWindowContentScale(w, &x, &y);
    return x;
}

void SaveDrawable(const std::string& path, id<MTLCommandBuffer> cb, id<MTLTexture> tex) {
    const NSUInteger w = tex.width, h = tex.height, row = w * 4;
    id<MTLBuffer> buf = [gDev newBufferWithLength:row * h options:MTLResourceStorageModeShared];
    id<MTLBlitCommandEncoder> b = [cb blitCommandEncoder];
    [b copyFromTexture:tex sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0) sourceSize:MTLSizeMake(w, h, 1)
              toBuffer:buf destinationOffset:0 destinationBytesPerRow:row destinationBytesPerImage:row * h];
    [b endEncoding];
    [cb addCompletedHandler:^(id<MTLCommandBuffer>) {
        if (FILE* f = fopen(path.c_str(), "wb")) {
            fprintf(f, "P6 %lu %lu 255\n", (unsigned long)w, (unsigned long)h);
            const uint8_t* p = (const uint8_t*)buf.contents;
            for (NSUInteger i = 0; i < w * h; ++i) {  // BGRA -> RGB
                const uint8_t rgb[3] = {p[i * 4 + 2], p[i * 4 + 1], p[i * 4 + 0]};
                fwrite(rgb, 1, 3, f);
            }
            fclose(f);
        }
    }];
}

// Vigilante: espera a que la copia principal termine y, si terminó sin parar las salidas (Forzar salida, fallo),
// deja la salida en negro y los canales libres (VideoIO).
int RunGuardian(pid_t pid) {
    while (kill(pid, 0) == 0 || errno == EPERM) std::this_thread::sleep_for(std::chrono::milliseconds(200));
    AjaLog("vigilante: el programa ha terminado, limpieza");
    CleanStaleAja();
    return 0;
}

void LaunchGuardian(pid_t pid) {
    const std::string exe = ExePath();
    if (exe.empty()) return;
    const std::string arg = std::to_string((long)pid);
    char* argv[] = {(char*)exe.c_str(), (char*)"--vigilante", (char*)arg.c_str(), nullptr};
    posix_spawnattr_t attr;
    posix_spawnattr_init(&attr);
    posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP);  // grupo propio: no muere con la app
    posix_spawnattr_setpgroup(&attr, 0);
    pid_t child = 0;
    posix_spawn(&child, exe.c_str(), nullptr, &attr, argv, environ);
    posix_spawnattr_destroy(&attr);
}

}  // namespace

namespace plat {

void StartGuardian() { LaunchGuardian(getpid()); }

// ~/Library/Application Support/Project X (la carpeta estándar de ajustes de cada usuario en macOS)
static std::string gAjustes;
static bool gPropios = false;
void SetConfigDir(const std::string& dir) { gAjustes = dir; gPropios = true; }
std::string DocumentsPath() {
    if (gPropios) return gAjustes + "Documentos";  // en las pruebas, dentro de su carpeta
    NSArray* d = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES);
    return d.count ? std::string([d[0] UTF8String]) : ConfigPath("Documentos");
}
std::string ConfigPath(const char* file) {
    if (gAjustes.empty()) {
        NSArray* dirs = NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory, NSUserDomainMask, YES);
        gAjustes = dirs.count ? std::string([dirs[0] UTF8String]) + "/Project X/" : std::string(getenv("HOME") ?: ".") + "/.projectx/";
        mkdir(gAjustes.c_str(), 0755);
    }
    return gAjustes + file;
}
bool AlDisco(FILE* f) { return fflush(f) == 0 && (fcntl(fileno(f), F_FULLFSYNC) == 0 || fsync(fileno(f)) == 0); }
bool Sustituye(const std::string& nuevo, const std::string& ruta, const std::string& anterior) {
    const std::string t = anterior + ".nuevo";
    unlink(t.c_str());
    if (link(ruta.c_str(), t.c_str()) == 0) rename(t.c_str(), anterior.c_str());
    return rename(nuevo.c_str(), ruta.c_str()) == 0;
}

void MakeDir(const std::string& path) { mkdir(path.c_str(), 0755); }

std::string BundledPath(const char* name) { return ResourcePath(name); }

FILE* OpenFile(const std::string& utf8Path, const char* mode) { return fopen(utf8Path.c_str(), mode); }

void SetNoDialogs(bool on) { gNoDialogs = on; }

void ShowError(const std::string& msg) {
    if (gNoDialogs) { fprintf(stderr, "%s\n", msg.c_str()); return; }
    @autoreleasepool {
        NSAlert* a = [NSAlert new];
        a.messageText = @"Project X";
        a.informativeText = @(msg.c_str());
        a.alertStyle = NSAlertStyleCritical;
        [a runModal];
    }
}

bool ALaPapelera(const std::string& ruta) {
    @autoreleasepool {
        return [[NSFileManager defaultManager] trashItemAtURL:[NSURL fileURLWithPath:[NSString stringWithUTF8String:ruta.c_str()]] resultingItemURL:nil error:nil] == YES;
    }
}
void OpenFolder(const std::string& path) {
    @autoreleasepool {
        NSString* p = [NSString stringWithUTF8String:path.c_str()];
        [[NSFileManager defaultManager] createDirectoryAtPath:p withIntermediateDirectories:YES attributes:nil error:nil];
        [[NSWorkspace sharedWorkspace] openURL:[NSURL fileURLWithPath:p isDirectory:YES]];
    }
}
bool AbreArchivo(const std::string& path) {
    @autoreleasepool { return [[NSWorkspace sharedWorkspace] openURL:[NSURL fileURLWithPath:[NSString stringWithUTF8String:path.c_str()]]]; }
}

bool ManejaBuscador(const std::string&, double) { return false; }
std::string DiceManeja() { return ""; }
// Como hoja de la ventana: no para el programa, y el bloque se llama desde PumpEvents. Sin compilar ni probar
void AbreBuscador(const Pedido& p, std::function<void(std::vector<std::string>)> entrega) {
    @autoreleasepool {
        NSOpenPanel* abre = p.que == Pedido::Guardar ? nil : [NSOpenPanel openPanel];
        NSSavePanel* s = abre ? abre : [NSSavePanel savePanel];
        NSString* tit = [NSString stringWithUTF8String:p.titulo.c_str()];
        s.title = tit;
        s.message = tit;  // en una hoja no se ve el título
        if (abre) {
            abre.canChooseFiles = p.que == Pedido::Archivos;
            abre.canChooseDirectories = p.que == Pedido::Carpeta;
            abre.canCreateDirectories = p.que == Pedido::Carpeta;
            abre.allowsMultipleSelection = p.varios;
        } else {
            std::string n = p.nombre;
            for (char& ch : n) if (ch == '/' || ch == ':') ch = '_';
            s.nameFieldStringValue = [NSString stringWithUTF8String:(n + "." + p.ext).c_str()];
        }
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        if (!p.ext.empty()) s.allowedFileTypes = [[NSString stringWithUTF8String:p.ext.c_str()] componentsSeparatedByString:@";"];
#pragma clang diagnostic pop
        void (^fin)(NSModalResponse) = ^(NSModalResponse q) {
            std::vector<std::string> r;
            if (q == NSModalResponseOK) {
                if (abre) { for (NSURL* u in abre.URLs) r.push_back(u.path.UTF8String); }
                else if (s.URL) r.push_back(s.URL.path.UTF8String);
            }
            entrega(r);
        };
        NSWindow* w = gWin ? glfwGetCocoaWindow(gWin) : nil;
        if (w) [s beginSheetModalForWindow:w completionHandler:fin];
        else [s beginWithCompletionHandler:fin];
    }
}

bool AlFrente() { return [NSApp isActive]; }
bool TakeDroppedFiles(std::vector<std::string>& files, float& x, float& y) {
    if (gDropped.empty()) return false;
    files.swap(gDropped);
    gDropped.clear();
    double cx = 0, cy = 0;
    if (gWin) glfwGetCursorPos(gWin, &cx, &cy);  // ImGui en GLFW usa coordenadas de la ventana (puntos)
    x = (float)cx;
    y = (float)cy;
    return true;
}


// Inter (libre, licencia OFL), incluida en la app.
Fonts SystemFonts() {
    Fonts f;
    f.regular = ResourcePath("Inter-Regular.ttf");
    f.bold = ResourcePath("Inter-SemiBold.ttf");
    return f;
}

bool CreateMainWindow(int w, int h, bool maximized, Compositor& comp, std::string& err) {
    if (!glfwInit()) { err = "GLFW no se pudo iniciar"; return false; }
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_MAXIMIZED, maximized ? GLFW_TRUE : GLFW_FALSE);
    gWin = glfwCreateWindow(w, h, "Project X", nullptr, nullptr);
    if (!gWin) { err = "no se pudo crear la ventana"; return false; }
    glfwSetWindowSizeLimits(gWin, 1200, 680, GLFW_DONT_CARE, GLFW_DONT_CARE);
    glfwSetDropCallback(gWin, DropCallback);
    gDev = (__bridge id<MTLDevice>)comp.NativeDevice();
    gQueue = (__bridge id<MTLCommandQueue>)comp.NativeQueue();
    ImGui_ImplGlfw_InitForOther(gWin, true);
    ImGui_ImplMetal_Init(gDev);
    NSWindow* nsw = glfwGetCocoaWindow(gWin);
    gLayer = [CAMetalLayer layer];
    gLayer.device = gDev;
    gLayer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    gLayer.framebufferOnly = NO;  // para las capturas de la autoprueba
    nsw.contentView.layer = gLayer;
    nsw.contentView.wantsLayer = YES;
    gPass = [MTLRenderPassDescriptor new];
    gContentScale = ScaleOf(gWin);
    return true;
}

// En macOS la interfaz trabaja en puntos: la escala de la pantalla la aplica el sistema (Retina).
float WindowDpi() { return 1.0f; }

bool PumpEvents() {
    glfwPollEvents();
    const float s = ScaleOf(gWin);
    if (s != gContentScale) {  // a otra pantalla (Retina o no): rehacer las fuentes a su resolución
        gContentScale = s;
        gDpiChange = 1.0f;
    }
    if (glfwWindowShouldClose(gWin)) return false;
    // Ventana minimizada u oculta: sin dibujar, pero sin bloquear el resto (la salida sigue)
    if (glfwGetWindowAttrib(gWin, GLFW_ICONIFIED)) std::this_thread::sleep_for(std::chrono::milliseconds(30));
    return true;
}

float TakeDpiChange() {
    float d = gDpiChange;
    gDpiChange = 0;
    return d;
}

float FontRasterScale() { return gContentScale > 0 ? gContentScale : 1.0f; }

void SetWindowSize(int w, int h) { glfwSetWindowSize(gWin, w, h); }

void BeginFrame(std::mutex&) {
    // Sin el candado de la GPU: nextDrawable puede esperar al refresco de pantalla y la salida
    // no debe esperar a la interfaz.
    int fw = 0, fh = 0;
    glfwGetFramebufferSize(gWin, &fw, &fh);
    gLayer.drawableSize = CGSizeMake(std::max(fw, 1), std::max(fh, 1));
    gLayer.contentsScale = gContentScale;
    gDrawable = [gLayer nextDrawable];
    gPass.colorAttachments[0].texture = gDrawable.texture;
    gPass.colorAttachments[0].loadAction = MTLLoadActionClear;
    gPass.colorAttachments[0].clearColor = MTLClearColorMake(0.08, 0.08, 0.09, 1);
    gPass.colorAttachments[0].storeAction = MTLStoreActionStore;
    ImGui_ImplMetal_NewFrame(gPass);
    ImGui_ImplGlfw_NewFrame();
}

void EndFrame(std::mutex& gpu, const std::string& screenshot) {
    std::lock_guard<std::mutex> lk(gpu);
    @autoreleasepool {
        if (!gDrawable) return;
        id<MTLCommandBuffer> cb = [gQueue commandBuffer];
        id<MTLRenderCommandEncoder> e = [cb renderCommandEncoderWithDescriptor:gPass];
        ImGui_ImplMetal_RenderDrawData(ImGui::GetDrawData(), cb, e);
        [e endEncoding];
        if (!screenshot.empty()) SaveDrawable(screenshot, cb, gDrawable.texture);
        [cb presentDrawable:gDrawable];
        [cb commit];
        if (!screenshot.empty()) [cb waitUntilCompleted];
        gDrawable = nil;
    }
}

// ---- ventanas virtuales
namespace {
struct ExtWin {
    GLFWwindow* win = nullptr;
    CAMetalLayer* layer = nil;
    bool full = false;
    int x = 100, y = 100, ww = 1280, wh = 720;
    double lastClick = 0;
};
ExtWin gExt[kExtWindows];

ExtWin* ExtOf(GLFWwindow* w) {
    for (ExtWin& e : gExt)
        if (e.win == w) return &e;
    return nullptr;
}

GLFWmonitor* MonitorOf(GLFWwindow* w) {
    int wx, wy, ww, wh;
    glfwGetWindowPos(w, &wx, &wy);
    glfwGetWindowSize(w, &ww, &wh);
    const int cx = wx + ww / 2, cy = wy + wh / 2;
    int n = 0;
    GLFWmonitor** ms = glfwGetMonitors(&n);
    for (int i = 0; i < n; ++i) {
        int mx, my;
        glfwGetMonitorPos(ms[i], &mx, &my);
        const GLFWvidmode* m = glfwGetVideoMode(ms[i]);
        if (m && cx >= mx && cx < mx + m->width && cy >= my && cy < my + m->height) return ms[i];
    }
    return glfwGetPrimaryMonitor();
}

void ExtFullscreen(ExtWin& e, bool on) {
    if (!e.win || on == e.full) return;
    if (on) {
        glfwGetWindowPos(e.win, &e.x, &e.y);
        glfwGetWindowSize(e.win, &e.ww, &e.wh);
        GLFWmonitor* m = MonitorOf(e.win);
        const GLFWvidmode* v = glfwGetVideoMode(m);
        glfwSetWindowMonitor(e.win, m, 0, 0, v->width, v->height, v->refreshRate);
    } else {
        glfwSetWindowMonitor(e.win, nullptr, e.x, e.y, e.ww, e.wh, 0);
    }
    e.full = on;
}

void ExtKey(GLFWwindow* w, int key, int, int action, int) {
    ExtWin* e = ExtOf(w);
    if (!e || action != GLFW_PRESS) return;
    if (key == GLFW_KEY_F) ExtFullscreen(*e, !e->full);
    if (key == GLFW_KEY_ESCAPE) ExtFullscreen(*e, false);
}

void ExtClick(GLFWwindow* w, int button, int action, int) {
    ExtWin* e = ExtOf(w);
    if (!e || button != GLFW_MOUSE_BUTTON_LEFT || action != GLFW_PRESS) return;
    const double t = glfwGetTime();
    if (t - e->lastClick < 0.35) { ExtFullscreen(*e, !e->full); e->lastClick = 0; }
    else e->lastClick = t;
}
}  // namespace

bool ExtWindowOpen(int i, const char* title) {
    if (i < 0 || i >= kExtWindows) return false;
    ExtWin& e = gExt[i];
    if (!e.win) {
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        glfwWindowHint(GLFW_MAXIMIZED, GLFW_FALSE);
        e.win = glfwCreateWindow(1280, 720, title, nullptr, nullptr);
        if (!e.win) return false;
        glfwSetKeyCallback(e.win, ExtKey);
        glfwSetMouseButtonCallback(e.win, ExtClick);
        NSWindow* nsw = glfwGetCocoaWindow(e.win);
        e.layer = [CAMetalLayer layer];
        e.layer.device = gDev;
        e.layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
        e.layer.framebufferOnly = NO;  // se copia con un blit
        nsw.contentView.layer = e.layer;
        nsw.contentView.wantsLayer = YES;
    }
    glfwSetWindowTitle(e.win, title);
    glfwSetWindowShouldClose(e.win, GLFW_FALSE);
    glfwShowWindow(e.win);
    return true;
}

void ExtWindowClose(int i) {
    if (i < 0 || i >= kExtWindows || !gExt[i].win) return;
    ExtFullscreen(gExt[i], false);
    glfwHideWindow(gExt[i].win);
}

bool ExtWindowIsOpen(int i) {
    if (i < 0 || i >= kExtWindows || !gExt[i].win) return false;
    ExtWin& e = gExt[i];
    if (glfwWindowShouldClose(e.win)) {  // cerrada con el botón: se oculta
        glfwSetWindowShouldClose(e.win, GLFW_FALSE);
        ExtFullscreen(e, false);
        glfwHideWindow(e.win);
    }
    return glfwGetWindowAttrib(e.win, GLFW_VISIBLE) != 0;
}

void ExtWindowSize(int i, int& w, int& h) {
    w = h = 0;
    if (!ExtWindowIsOpen(i) || glfwGetWindowAttrib(gExt[i].win, GLFW_ICONIFIED)) return;
    glfwGetFramebufferSize(gExt[i].win, &w, &h);
}

namespace {
bool EnPantalla(const Sitio& s) {
    if (s.w < 100 || s.h < 100) return false;
    int n = 0;
    GLFWmonitor** m = glfwGetMonitors(&n);
    for (int i = 0; i < n; ++i) {
        int x, y, w, h;
        glfwGetMonitorWorkarea(m[i], &x, &y, &w, &h);
        if (s.x < x + w && x < s.x + s.w && s.y < y + h && y < s.y + s.h) return true;
    }
    return false;
}
}  // namespace
void ExtWindowSitio(int i, Sitio& s) {
    if (!ExtWindowIsOpen(i) || glfwGetWindowAttrib(gExt[i].win, GLFW_ICONIFIED)) return;
    if (gExt[i].full) { s.entera = true; return; }  // se queda con el sitio que tenía como ventana
    glfwGetWindowPos(gExt[i].win, &s.x, &s.y);
    glfwGetWindowSize(gExt[i].win, &s.w, &s.h);
    s.entera = false;
}
void ExtWindowPon(int i, const Sitio& s) {
    if (!ExtWindowIsOpen(i) || !EnPantalla(s)) return;
    glfwSetWindowPos(gExt[i].win, s.x, s.y);
    glfwSetWindowSize(gExt[i].win, s.w, s.h);
    ExtFullscreen(gExt[i], s.entera);
}
void MainWindowSitio(Sitio& s) {
    if (!gWin || glfwGetWindowAttrib(gWin, GLFW_ICONIFIED)) return;
    s.entera = glfwGetWindowAttrib(gWin, GLFW_MAXIMIZED) != 0;
    if (s.entera && s.w) return;
    glfwGetWindowPos(gWin, &s.x, &s.y);
    glfwGetWindowSize(gWin, &s.w, &s.h);
}
void MainWindowPon(const Sitio& s) {
    if (!gWin || !EnPantalla(s)) return;
    glfwRestoreWindow(gWin);
    glfwSetWindowPos(gWin, s.x, s.y);
    glfwSetWindowSize(gWin, s.w, s.h);
    if (s.entera) glfwMaximizeWindow(gWin);
}
bool ExtWindowFullscreen(int i) { return i >= 0 && i < kExtWindows && gExt[i].full; }
void ExtWindowSetFullscreen(int i, bool on) {
    if (i >= 0 && i < kExtWindows) ExtFullscreen(gExt[i], on);
}

void ExtWindowPresent(int i, void* viewTexture, int w, int h) {
    if (i < 0 || i >= kExtWindows || !gExt[i].win || !viewTexture || w <= 0 || h <= 0) return;
    ExtWin& e = gExt[i];
    @autoreleasepool {
        e.layer.drawableSize = CGSizeMake(w, h);
        id<CAMetalDrawable> d = [e.layer nextDrawable];
        if (!d) return;
        id<MTLTexture> src = (__bridge id<MTLTexture>)viewTexture;
        if ((int)d.texture.width != w || (int)d.texture.height != h || (int)src.width != w || (int)src.height != h) return;
        id<MTLCommandBuffer> cb = [gQueue commandBuffer];
        id<MTLBlitCommandEncoder> bl = [cb blitCommandEncoder];
        [bl copyFromTexture:src sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0) sourceSize:MTLSizeMake(w, h, 1)
                  toTexture:d.texture destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0, 0, 0)];
        [bl endEncoding];
        [cb presentDrawable:d];
        [cb commit];
    }
}

void DestroyMainWindow() {
    for (ExtWin& e : gExt)
        if (e.win) { glfwDestroyWindow(e.win); e.win = nullptr; }
    ImGui_ImplMetal_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    if (gWin) glfwDestroyWindow(gWin);
    gWin = nullptr;
    glfwTerminate();
}

}  // namespace plat

int main(int argc, char** argv) {
    for (int i = 1; i + 1 < argc; ++i)
        if (std::string(argv[i]) == "--vigilante") return RunGuardian((pid_t)strtol(argv[i + 1], nullptr, 10));
    signal(SIGPIPE, SIG_IGN);
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        [NSApp activateIgnoringOtherApps:YES];
        return ProjectXMain(argc, argv);
    }
}
