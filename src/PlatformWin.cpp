// Project X en Windows: ventana Win32, interfaz con Direct3D 11, diálogos, rutas y vigilante.
#include <atomic>
#include <windows.h>
#include <objbase.h>
#include <io.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <d3d11.h>
#include <dxgi1_3.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <string>
#include <thread>
#include <vector>

#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

#include "Compositor.h"
#include "Platform.h"
#include "VideoIO.h"
#include "version.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace {

HWND gHwnd = nullptr;
std::vector<std::string> gDropped;  // archivos soltados en la ventana (WM_DROPFILES)
float gDropX = 0, gDropY = 0;
std::string Utf8(const wchar_t* w);
HINSTANCE gInst = nullptr;
bool gNoDialogs = false;
Compositor* gComp = nullptr;
ID3D11Device* gDev = nullptr;
ID3D11DeviceContext* gCtx = nullptr;
IDXGISwapChain1* gSwap = nullptr;
UINT gSwapFlags = 0;
ID3D11RenderTargetView* gRTV = nullptr;
HANDLE gWait = nullptr;
UINT gResizeW = 0, gResizeH = 0;
float gNewDpi = 0;
bool gQuit = false;

std::wstring Wide(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    return w;
}

std::string Utf8(const wchar_t* w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string s(n > 1 ? n - 1 : 0, '\0');
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, w, -1, &s[0], n, nullptr, nullptr);
    return s;
}

LONG WINAPI CrashHandler(EXCEPTION_POINTERS* e) {
    if (gNoDialogs) {
        fprintf(stderr, "excepción 0x%08lX\n", (unsigned long)e->ExceptionRecord->ExceptionCode);
        return EXCEPTION_EXECUTE_HANDLER;
    }
    char msg[256];
    snprintf(msg, sizeof(msg), "Project X ha fallado (excepción 0x%08lX en %p).\nHaz una captura de este mensaje y envíala.",
             (unsigned long)e->ExceptionRecord->ExceptionCode, e->ExceptionRecord->ExceptionAddress);
    MessageBoxA(nullptr, msg, "Project X", MB_ICONERROR);
    return EXCEPTION_EXECUTE_HANDLER;
}

void CreateRTV() {
    ID3D11Texture2D* bb = nullptr;
    gSwap->GetBuffer(0, IID_PPV_ARGS(&bb));
    gDev->CreateRenderTargetView(bb, nullptr, &gRTV);
    bb->Release();
}

bool CreateSwapChain() {
    IDXGIDevice* dxgiDev = nullptr;
    IDXGIAdapter* adapter = nullptr;
    IDXGIFactory2* factory = nullptr;
    if (FAILED(gDev->QueryInterface(IID_PPV_ARGS(&dxgiDev)))) return false;
    dxgiDev->GetAdapter(&adapter);
    adapter->GetParent(IID_PPV_ARGS(&factory));
    DXGI_SWAP_CHAIN_DESC1 sd = {};
    sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.SampleDesc.Count = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = 2;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
    HRESULT hr = factory->CreateSwapChainForHwnd(gDev, gHwnd, &sd, nullptr, nullptr, &gSwap);
    if (FAILED(hr)) {  // sin espera al refresco (sistemas antiguos)
        sd.Flags = 0;
        hr = factory->CreateSwapChainForHwnd(gDev, gHwnd, &sd, nullptr, nullptr, &gSwap);
    }
    gSwapFlags = sd.Flags;
    factory->Release();
    adapter->Release();
    dxgiDev->Release();
    if (FAILED(hr)) return false;
    IDXGISwapChain2* sc2 = nullptr;
    if (gSwapFlags && SUCCEEDED(gSwap->QueryInterface(IID_PPV_ARGS(&sc2)))) {
        sc2->SetMaximumFrameLatency(1);
        gWait = sc2->GetFrameLatencyWaitableObject();
        sc2->Release();
    }
    CreateRTV();
    return true;
}

const UINT kAboutCmd = 0x0010;  // menú del icono de la ventana: "Acerca de Project X..."

// Acerca de: icono, nombre, versión y autor
void ShowAbout(HWND owner) {
    const std::wstring text = Wide(std::string("Project X\nVersión ") + PROJECTX_VERSION +
                                   "\n\nEtalonaje en directo en set.\n\n" + PROJECTX_COPYRIGHT);
    MSGBOXPARAMSW p = {};
    p.cbSize = sizeof(p);
    p.hwndOwner = owner;
    p.hInstance = gInst;
    p.lpszText = text.c_str();
    p.lpszCaption = L"Acerca de Project X";
    p.dwStyle = MB_OK | MB_USERICON;
    p.lpszIcon = MAKEINTRESOURCEW(1);
    MessageBoxIndirectW(&p);
}

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) return true;
    switch (msg) {
        case WM_DPICHANGED: {  // la ventana pasa a una pantalla con otra escala, o cambia la escala de Windows
            gNewDpi = HIWORD(wParam) / 96.0f;
            const RECT* r = (const RECT*)lParam;  // tamaño que propone Windows para la nueva escala
            SetWindowPos(hWnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED) { gResizeW = LOWORD(lParam); gResizeH = HIWORD(lParam); }
            return 0;
        case WM_GETMINMAXINFO: {
            auto* mmi = (MINMAXINFO*)lParam;
            const double k = GetDpiForWindow(hWnd) / 96.0;
            RECT wa = {0, 0, 1280, 720};
            SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
            mmi->ptMinTrackSize.x = std::min<LONG>((LONG)(1200 * k), wa.right - wa.left);
            mmi->ptMinTrackSize.y = std::min<LONG>((LONG)(680 * k), wa.bottom - wa.top);
            if (gNoDialogs) { mmi->ptMaxTrackSize.x = 4000; mmi->ptMaxTrackSize.y = 3000; }  // autoprueba: más grande que la pantalla
            return 0;
        }
        case WM_SYSCOMMAND:
            if ((wParam & 0xfff0) == kAboutCmd) { ShowAbout(hWnd); return 0; }
            if ((wParam & 0xfff0) == SC_KEYMENU && lParam != ' ') return 0;  // Alt solo no abre el menú; Alt+Espacio sí
            break;
        case WM_DROPFILES: {  // archivos arrastrados desde el Explorador
            HDROP d = (HDROP)wParam;
            POINT pt = {};
            DragQueryPoint(d, &pt);
            const UINT n = DragQueryFileW(d, 0xFFFFFFFF, nullptr, 0);
            for (UINT i = 0; i < n; ++i) {
                wchar_t f[2048];
                if (DragQueryFileW(d, i, f, 2048)) gDropped.push_back(Utf8(f));
            }
            gDropX = (float)pt.x;
            gDropY = (float)pt.y;
            DragFinish(d);
            return 0;
        }
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

void SaveBackbuffer(const std::string& path) {
    ID3D11Texture2D* bb = nullptr;
    gSwap->GetBuffer(0, IID_PPV_ARGS(&bb));
    D3D11_TEXTURE2D_DESC d;
    bb->GetDesc(&d);
    d.Usage = D3D11_USAGE_STAGING; d.BindFlags = 0; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ; d.MiscFlags = 0;
    ID3D11Texture2D* st = nullptr;
    if (SUCCEEDED(gDev->CreateTexture2D(&d, nullptr, &st))) {
        gCtx->CopyResource(st, bb);
        D3D11_MAPPED_SUBRESOURCE m;
        if (SUCCEEDED(gCtx->Map(st, 0, D3D11_MAP_READ, 0, &m))) {
            if (FILE* f = _wfopen(Wide(path).c_str(), L"wb")) {
                fprintf(f, "P6 %u %u 255\n", d.Width, d.Height);
                for (UINT y = 0; y < d.Height; ++y) {
                    const uint8_t* row = (const uint8_t*)m.pData + (size_t)y * m.RowPitch;
                    for (UINT x = 0; x < d.Width; ++x) fwrite(row + x * 4, 1, 3, f);
                }
                fclose(f);
            }
            gCtx->Unmap(st, 0);
        }
        st->Release();
    }
    bb->Release();
}

// Vigilante: espera a que la copia principal termine. Si terminó sin parar las salidas (Finalizar tarea, fallo),
// deja la salida en negro y los canales libres (VideoIO: CleanStaleAja).
int RunGuardian(DWORD pid) {
    HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, pid);
    if (!h) return 0;
    WaitForSingleObject(h, INFINITE);
    CloseHandle(h);
    AjaLog("vigilante: el programa ha terminado, limpieza");
    CleanStaleAja();  // si cerró bien no queda nada suyo y no hace nada
    return 0;
}

// El vigilante no puede ser hijo directo: "Finalizar tarea" cierra la aplicación con sus hijos, y moriría con ella.
// Se lanza a través de un intermediario que termina enseguida: así queda suelto y sobrevive.
void LaunchGuardian(DWORD pid, bool direct) {
    wchar_t exe[MAX_PATH];
    if (!GetModuleFileNameW(nullptr, exe, MAX_PATH)) return;
    std::wstring cmd = L"\"" + std::wstring(exe) + (direct ? L"\" --vigilante " : L"\" --lanzar-vigilante ") + std::to_wstring(pid);
    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {};
    if (CreateProcessW(exe, &cmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}

}  // namespace

namespace plat {

void StartGuardian() { LaunchGuardian(GetCurrentProcessId(), false); }

// Configuración en la carpeta estándar de Windows para los ajustes de cada usuario
// (%APPDATA%\Project X, oculta como la Library de macOS), no junto al programa.
static std::string gAjustes;
static bool gPropios = false;
void SetConfigDir(const std::string& dir) { gAjustes = dir; gPropios = true; }
std::string DocumentsPath() {
    if (!gAjustes.empty() && gPropios) return gAjustes + "Documentos";  // en las pruebas, dentro de su carpeta
    PWSTR p = nullptr;
    std::string r;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &p)) && p) r = Utf8(p);
    CoTaskMemFree(p);
    return r.empty() ? ConfigPath("Documentos") : r;
}
std::string ConfigPath(const char* file) {
    if (gAjustes.empty()) {
        if (const wchar_t* ad = _wgetenv(L"APPDATA")) gAjustes = Utf8(ad) + "\\Project X\\";  // en UTF-8: el nombre del usuario puede llevar acentos
        if (gAjustes.empty() || (!CreateDirectoryW(Wide(gAjustes).c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)) gAjustes = BundledPath("");  // sin AppData utilizable: junto al programa
    }
    return gAjustes + file;
}
bool AlDisco(FILE* f) { return fflush(f) == 0 && _commit(_fileno(f)) == 0; }
bool Sustituye(const std::string& nuevo, const std::string& ruta, const std::string& anterior) {
    const std::wstring n = Wide(nuevo), r = Wide(ruta), a = Wide(anterior);
    for (int k = 0; k < 20; ++k) {  // un antivirus o una copia de seguridad puede tenerlo cogido un momento
        if (GetFileAttributesW(r.c_str()) != INVALID_FILE_ATTRIBUTES && CopyFileW(r.c_str(), (a + L".nuevo").c_str(), FALSE)) MoveFileExW((a + L".nuevo").c_str(), a.c_str(), MOVEFILE_REPLACE_EXISTING);
        if (MoveFileExW(n.c_str(), r.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
        Sleep(25);
    }
    return false;
}

void MakeDir(const std::string& path) { CreateDirectoryW(Wide(path).c_str(), nullptr); }

std::string BundledPath(const char* name) {
    wchar_t p[MAX_PATH];
    GetModuleFileNameW(nullptr, p, MAX_PATH);
    std::string s = Utf8(p);
    const size_t k = s.find_last_of("\\/");
    return (k == std::string::npos ? std::string() : s.substr(0, k + 1)) + name;
}

FILE* OpenFile(const std::string& utf8Path, const char* mode) {
    return _wfopen(Wide(utf8Path).c_str(), Wide(mode).c_str());
}

void SetNoDialogs(bool on) { gNoDialogs = on; }

void ShowError(const std::string& msg) {
    if (gNoDialogs) { fprintf(stderr, "%s\n", msg.c_str()); return; }
    MessageBoxW(gHwnd, Wide(msg).c_str(), L"Project X", MB_ICONERROR);
}

bool ALaPapelera(const std::string& ruta) {
    std::wstring w = Wide(ruta);
    for (auto& c : w) if (c == L'/') c = L'\\';
    w += L'\0';  // la lista acaba en dos ceros
    SHFILEOPSTRUCTW o = {};
    o.wFunc = FO_DELETE;
    o.pFrom = w.c_str();
    o.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING | FOF_SILENT | FOF_NOERRORUI;  // si ese disco no tiene papelera, Windows pregunta
    return SHFileOperationW(&o) == 0 && !o.fAnyOperationsAborted;
}
void OpenFolder(const std::string& path) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    std::wstring w(n > 0 ? n : 1, L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, &w[0], n);
    for (wchar_t& c : w) if (c == L'/') c = L'\\';
    CreateDirectoryW(w.c_str(), nullptr);
    ShellExecuteW(nullptr, L"open", w.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
bool AbreArchivo(const std::string& path) {
    std::wstring w = Wide(path);
    for (wchar_t& c : w) if (c == L'/') c = L'\\';
    SHELLEXECUTEINFOW e = {};
    e.cbSize = sizeof(e);
    e.fMask = SEE_MASK_FLAG_NO_UI;               // sin programa para ese tipo de archivo, que no pregunte Windows
    e.lpFile = w.c_str();
    e.nShow = SW_SHOWNORMAL;
    return GetFileAttributesW(w.c_str()) != INVALID_FILE_ATTRIBUTES && ShellExecuteExW(&e);
}

// IFileDialog solo funciona en un hilo STA. En el principal, que es MTA, el de carpetas no llega a salir y se queda colgado
// para siempre (comprobado en Windows el 25/12/2026). Además, en su hilo no para el directo.
static std::vector<std::string> Elige(const Pedido& p, HWND due) {
    std::vector<std::string> r;
    IFileDialog* d = nullptr;
    const bool guardar = p.que == Pedido::Guardar;
    if (FAILED(CoCreateInstance(guardar ? CLSID_FileSaveDialog : CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return r;
    DWORD o = 0;
    d->GetOptions(&o);
    o |= FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR | FOS_PATHMUSTEXIST;
    if (p.que == Pedido::Carpeta) o |= FOS_PICKFOLDERS;
    if (p.que == Pedido::Archivos) o |= FOS_FILEMUSTEXIST | (p.varios ? FOS_ALLOWMULTISELECT : 0);
    if (guardar) o |= FOS_OVERWRITEPROMPT;
    d->SetOptions(o);
    d->SetTitle(Wide(p.titulo).c_str());
    std::string pats;  // "mov;mp4" -> "*.mov;*.mp4"
    for (size_t a = 0; a < p.ext.size();) {
        const size_t b = std::min(p.ext.find(';', a), p.ext.size());
        if (b > a) pats += (pats.empty() ? "*." : ";*.") + p.ext.substr(a, b - a);
        a = b + 1;
    }
    const std::wstring nom = Wide(p.filtro + " (" + pats + ")"), pat = Wide(pats), ext = Wide(p.ext);
    const COMDLG_FILTERSPEC f[] = {{nom.c_str(), pat.c_str()}, {L"Todos los archivos", L"*.*"}};
    if (p.que != Pedido::Carpeta && !pats.empty()) d->SetFileTypes(guardar ? 1 : 2, f);
    if (guardar) {
        std::wstring n = Wide(p.nombre);
        for (wchar_t& c : n) if (wcschr(L"\\/:*?\"<>|", c)) c = L'_';
        d->SetFileName(n.c_str());
        d->SetDefaultExtension(ext.c_str());
    }
    if (SUCCEEDED(d->Show(due))) {
        auto pon = [&](IShellItem* it) {
            wchar_t* w = nullptr;
            if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &w))) { r.push_back(Utf8(w)); CoTaskMemFree(w); }
            it->Release();
        };
        IFileOpenDialog* a = nullptr;
        IShellItemArray* v = nullptr;
        IShellItem* it = nullptr;
        if (p.varios && SUCCEEDED(d->QueryInterface(IID_PPV_ARGS(&a)))) {
            DWORD n = 0;
            if (SUCCEEDED(a->GetResults(&v))) { v->GetCount(&n); for (DWORD i = 0; i < n; ++i) if (SUCCEEDED(v->GetItemAt(i, &it))) pon(it); v->Release(); }
            a->Release();
        } else if (SUCCEEDED(d->GetResult(&it))) pon(it);
    }
    d->Release();
    return r;
}
std::atomic<int> gCasilla{-1}, gIntentos{0};  // lo que ha hecho, por si falla la prueba
std::string DiceManeja() { return gCasilla < 0 ? "no ha salido" : "casilla " + std::to_string(gCasilla) + ", " + std::to_string(gIntentos) + " intentos"; }
bool ManejaBuscador(const std::string& ruta, double seg) {
    gCasilla = -1;
    gIntentos = 0;
    std::thread([w = Wide(ruta), seg] {
        HWND h = nullptr;
        for (int k = 0; k < 200 && !h; ++k) {
            Sleep(50);
            for (HWND q = nullptr; (q = FindWindowExW(nullptr, q, L"#32770", nullptr));) { DWORD p; GetWindowThreadProcessId(q, &p); if (p == GetCurrentProcessId() && IsWindowVisible(q)) h = q; }
        }
        if (!h) return;
        Sleep((DWORD)(seg * 1000));
        for (int k = 0; k < 25 && IsWindow(h); ++k) {  // en un ordenador lento tarda en tener todos sus controles
            HWND e = nullptr;
            DWORD_PTR r;
            EnumChildWindows(h, [](HWND q, LPARAM l) -> BOOL {  // la del nombre es la 1152; si no está, la última
                wchar_t c[32];
                GetClassNameW(q, c, 32);
                if (wcscmp(c, L"Edit") || !IsWindowVisible(q)) return TRUE;
                *(HWND*)l = q;
                return GetDlgCtrlID(q) != 1152;
            }, (LPARAM)&e);
            gCasilla = e ? GetDlgCtrlID(e) : 0;
            gIntentos = k + 1;
            if (!w.empty()) {
                if (!e || !SendMessageTimeoutW(e, WM_SETTEXT, 0, (LPARAM)w.c_str(), SMTO_NORMAL, 3000, &r)) { Sleep(1000); continue; }
                Sleep(200);
            }
            if (HWND b = GetDlgItem(h, w.empty() ? IDCANCEL : IDOK)) PostMessageW(b, BM_CLICK, 0, 0);
            for (int j = 0; j < 40 && IsWindow(h); ++j) Sleep(100);  // con tiempo: insistir demasiado pronto lo corta
        }
    }).detach();
    return true;
}
void AbreBuscador(const Pedido& p, std::function<void(std::vector<std::string>)> entrega) {
    std::thread([p, entrega, due = gHwnd] {  // con la ventana de dueña: sale siempre delante, y ella no admite clics hasta que se cierra
        std::vector<std::string> r;
        if (SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE))) { r = Elige(p, due); CoUninitialize(); }
        entrega(r);
    }).detach();
}

bool AlFrente() {
    const HWND h = GetForegroundWindow();
    DWORD p = 0;
    return !h || (GetWindowThreadProcessId(h, &p), p == GetCurrentProcessId());  // sin ninguna: se está cambiando de una a otra
}
bool TakeDroppedFiles(std::vector<std::string>& files, float& x, float& y) {
    if (gDropped.empty()) return false;
    files.swap(gDropped);
    gDropped.clear();
    x = gDropX;
    y = gDropY;
    return true;
}


Fonts SystemFonts() {
    Fonts f;
    f.regular = BundledPath("Inter-Regular.ttf");
    f.bold = BundledPath("Inter-SemiBold.ttf");
    return f;
}

bool CreateMainWindow(int w, int h, bool maximized, Compositor& comp, std::string& err) {
    gComp = &comp;
    gDev = (ID3D11Device*)comp.NativeDevice();
    gCtx = (ID3D11DeviceContext*)comp.NativeQueue();
    HICON icon = LoadIconW(gInst, MAKEINTRESOURCEW(1));
    WNDCLASSEXW wc = {sizeof(wc), CS_CLASSDC, WndProc, 0, 0, gInst, icon, LoadCursor(nullptr, IDC_ARROW),
                      nullptr, nullptr, L"Project X", icon};
    RegisterClassExW(&wc);
    gHwnd = CreateWindowW(wc.lpszClassName, L"Project X", WS_OVERLAPPEDWINDOW, 0, 0, w, h, nullptr, nullptr, gInst, nullptr);
    if (!gHwnd || !CreateSwapChain()) {
        err = "no se pudo crear la ventana Direct3D";
        return false;
    }
    if (HMENU sys = GetSystemMenu(gHwnd, FALSE)) {  // menú del icono de la ventana (y Alt+Espacio)
        AppendMenuW(sys, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(sys, MF_STRING, kAboutCmd, L"Acerca de Project X...");
    }
    DragAcceptFiles(gHwnd, TRUE);
    ShowWindow(gHwnd, maximized ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL);
    UpdateWindow(gHwnd);
    ImGui_ImplWin32_Init(gHwnd);
    ImGui_ImplDX11_Init(gDev, gCtx);
    return true;
}

float WindowDpi() { return ImGui_ImplWin32_GetDpiScaleForHwnd(gHwnd); }

float FontRasterScale() { return 1.0f; }  // en Windows la escala ya va en el tamaño (WindowDpi)

bool PumpEvents() {
    if (gWait) WaitForSingleObjectEx(gWait, 50, TRUE);
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
        if (msg.message == WM_QUIT) gQuit = true;
    }
    return !gQuit;
}

float TakeDpiChange() {
    float d = gNewDpi;
    gNewDpi = 0;
    return d;
}

void SetWindowSize(int w, int h) { SetWindowPos(gHwnd, nullptr, 0, 0, w, h, SWP_NOMOVE | SWP_NOZORDER); }

void BeginFrame(std::mutex& gpu) {
    if (gResizeW) {
        std::lock_guard<std::mutex> lk(gpu);
        if (gRTV) { gRTV->Release(); gRTV = nullptr; }
        gSwap->ResizeBuffers(0, gResizeW, gResizeH, DXGI_FORMAT_UNKNOWN, gSwapFlags);
        gResizeW = gResizeH = 0;
        CreateRTV();
    }
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
}

void EndFrame(std::mutex& gpu, const std::string& screenshot) {
    std::lock_guard<std::mutex> lk(gpu);
    const float clear[4] = {0.08f, 0.08f, 0.09f, 1};
    gCtx->OMSetRenderTargets(1, &gRTV, nullptr);
    gCtx->ClearRenderTargetView(gRTV, clear);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    gCtx->OMSetRenderTargets(0, nullptr, nullptr);
    if (!screenshot.empty()) SaveBackbuffer(screenshot);
    gSwap->Present(1, 0);
}

// ---- ventanas virtuales
namespace {
struct ExtWin {
    HWND hwnd = nullptr;
    IDXGISwapChain1* swap = nullptr;
    int w = 0, h = 0;
    bool full = false;
    RECT restore = {};
    LONG style = 0;
};
ExtWin gExt[kExtWindows];

ExtWin* ExtOf(HWND h) {
    for (ExtWin& e : gExt)
        if (e.hwnd == h) return &e;
    return nullptr;
}

void ExtFullscreen(ExtWin& e, bool on) {
    if (!e.hwnd || on == e.full) return;
    if (on) {
        GetWindowRect(e.hwnd, &e.restore);
        e.style = GetWindowLongW(e.hwnd, GWL_STYLE);
        MONITORINFO mi = {sizeof(mi)};
        GetMonitorInfoW(MonitorFromWindow(e.hwnd, MONITOR_DEFAULTTONEAREST), &mi);
        SetWindowLongW(e.hwnd, GWL_STYLE, (e.style & ~WS_OVERLAPPEDWINDOW) | WS_POPUP);
        SetWindowPos(e.hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    } else {
        SetWindowLongW(e.hwnd, GWL_STYLE, e.style);
        SetWindowPos(e.hwnd, nullptr, e.restore.left, e.restore.top, e.restore.right - e.restore.left,
                     e.restore.bottom - e.restore.top, SWP_FRAMECHANGED | SWP_NOZORDER | SWP_SHOWWINDOW);
    }
    e.full = on;
}

LRESULT WINAPI ExtProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    ExtWin* e = ExtOf(h);
    switch (msg) {
    case WM_LBUTTONDBLCLK: if (e) ExtFullscreen(*e, !e->full); return 0;
    case WM_KEYDOWN:
        if (e && wp == 'F') ExtFullscreen(*e, !e->full);
        if (e && wp == VK_ESCAPE) ExtFullscreen(*e, false);
        return 0;
    case WM_CLOSE: if (e) ExtFullscreen(*e, false); ShowWindow(h, SW_HIDE); return 0;  // se oculta; Project X la da por cerrada
    case WM_ERASEBKGND: return 1;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

std::wstring Wide(const char* s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    std::wstring w(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s, -1, &w[0], n);
    return w;
}
}  // namespace

bool ExtWindowOpen(int i, const char* title) {
    if (i < 0 || i >= kExtWindows) return false;
    ExtWin& e = gExt[i];
    if (!e.hwnd) {
        static bool registered = false;
        if (!registered) {
            HICON icon = LoadIconW(gInst, MAKEINTRESOURCEW(1));
            WNDCLASSEXW wc = {sizeof(wc), CS_DBLCLKS, ExtProc, 0, 0, gInst, icon, LoadCursor(nullptr, IDC_ARROW),
                              (HBRUSH)GetStockObject(BLACK_BRUSH), nullptr, L"ProjectXVentana", icon};
            RegisterClassExW(&wc);
            registered = true;
        }
        e.hwnd = CreateWindowW(L"ProjectXVentana", Wide(title).c_str(), WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1280, 720,
                               nullptr, nullptr, gInst, nullptr);
        if (!e.hwnd) return false;
        IDXGIDevice* dxgiDev = nullptr;
        IDXGIAdapter* adapter = nullptr;
        IDXGIFactory2* factory = nullptr;
        if (FAILED(gDev->QueryInterface(IID_PPV_ARGS(&dxgiDev)))) return false;
        dxgiDev->GetAdapter(&adapter);
        adapter->GetParent(IID_PPV_ARGS(&factory));
        DXGI_SWAP_CHAIN_DESC1 sd = {};
        sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.SampleDesc.Count = 1;
        sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.BufferCount = 2;
        sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        HRESULT hr = factory->CreateSwapChainForHwnd(gDev, e.hwnd, &sd, nullptr, nullptr, &e.swap);
        factory->Release();
        adapter->Release();
        dxgiDev->Release();
        if (FAILED(hr)) { DestroyWindow(e.hwnd); e.hwnd = nullptr; return false; }
    }
    SetWindowTextW(e.hwnd, Wide(title).c_str());
    ShowWindow(e.hwnd, SW_SHOWNORMAL);
    return true;
}

void ExtWindowClose(int i) {
    if (i < 0 || i >= kExtWindows || !gExt[i].hwnd) return;
    ExtFullscreen(gExt[i], false);
    ShowWindow(gExt[i].hwnd, SW_HIDE);
}

bool ExtWindowIsOpen(int i) { return i >= 0 && i < kExtWindows && gExt[i].hwnd && IsWindowVisible(gExt[i].hwnd); }

void ExtWindowSize(int i, int& w, int& h) {
    w = h = 0;
    if (!ExtWindowIsOpen(i) || IsIconic(gExt[i].hwnd)) return;
    RECT r;
    GetClientRect(gExt[i].hwnd, &r);
    w = r.right - r.left;
    h = r.bottom - r.top;
}

namespace {
bool EnPantalla(const Sitio& s) { const RECT r = {s.x, s.y, s.x + s.w, s.y + s.h}; return s.w >= 100 && s.h >= 100 && MonitorFromRect(&r, MONITOR_DEFAULTTONULL); }
}
void ExtWindowSitio(int i, Sitio& s) {
    if (!ExtWindowIsOpen(i) || IsIconic(gExt[i].hwnd)) return;
    RECT r;
    if (gExt[i].full) r = gExt[i].restore;
    else GetWindowRect(gExt[i].hwnd, &r);
    s = {(int)r.left, (int)r.top, (int)(r.right - r.left), (int)(r.bottom - r.top), gExt[i].full};
}
void ExtWindowPon(int i, const Sitio& s) {
    if (!ExtWindowIsOpen(i) || !EnPantalla(s)) return;
    SetWindowPos(gExt[i].hwnd, nullptr, s.x, s.y, s.w, s.h, SWP_NOZORDER);
    ExtFullscreen(gExt[i], s.entera);
}
void MainWindowSitio(Sitio& s) {
    WINDOWPLACEMENT p = {sizeof(p)};
    if (!gHwnd || IsIconic(gHwnd) || !GetWindowPlacement(gHwnd, &p)) return;
    const RECT& r = p.rcNormalPosition;
    s = {(int)r.left, (int)r.top, (int)(r.right - r.left), (int)(r.bottom - r.top), IsZoomed(gHwnd) != 0};
}
void MainWindowPon(const Sitio& s) {
    if (!gHwnd || !EnPantalla(s)) return;
    WINDOWPLACEMENT p = {sizeof(p)};
    GetWindowPlacement(gHwnd, &p);
    p.rcNormalPosition = {s.x, s.y, s.x + s.w, s.y + s.h};
    p.showCmd = SW_SHOWNORMAL;  // primero en su pantalla; luego, si estaba, maximizada en ella
    SetWindowPlacement(gHwnd, &p);
    if (s.entera) ShowWindow(gHwnd, SW_SHOWMAXIMIZED);
}
bool ExtWindowFullscreen(int i) { return i >= 0 && i < kExtWindows && gExt[i].full; }
void ExtWindowSetFullscreen(int i, bool on) {
    if (i >= 0 && i < kExtWindows) ExtFullscreen(gExt[i], on);
}

void ExtWindowPresent(int i, void* viewTexture, int w, int h) {
    if (i < 0 || i >= kExtWindows) return;
    ExtWin& e = gExt[i];
    if (!e.swap || !viewTexture || w <= 0 || h <= 0) return;
    if (w != e.w || h != e.h) {
        gCtx->OMSetRenderTargets(0, nullptr, nullptr);
        e.swap->ResizeBuffers(0, (UINT)w, (UINT)h, DXGI_FORMAT_UNKNOWN, 0);
        e.w = w;
        e.h = h;
    }
    ID3D11Texture2D* bb = nullptr;
    if (FAILED(e.swap->GetBuffer(0, IID_PPV_ARGS(&bb)))) return;
    gCtx->CopyResource(bb, (ID3D11Texture2D*)viewTexture);
    bb->Release();
    e.swap->Present(0, 0);  // sin esperar al refresco: la interfaz ya marca el ritmo
}

void DestroyMainWindow() {
    for (ExtWin& e : gExt) {
        if (e.swap) { e.swap->Release(); e.swap = nullptr; }
        if (e.hwnd) { DestroyWindow(e.hwnd); e.hwnd = nullptr; }
    }
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    if (gRTV) { gRTV->Release(); gRTV = nullptr; }
    if (gSwap) { gSwap->Release(); gSwap = nullptr; }
    if (gHwnd) DestroyWindow(gHwnd);
    UnregisterClassW(L"Project X", gInst);
    gHwnd = nullptr;
}

}  // namespace plat

// Con autoguardado, dos copias abiertas a la vez se pisarían. Si la que hay se ha colgado, se ofrece cerrarla. False: no seguir
static bool UnicaCopia() {
    HANDLE h = CreateMutexW(nullptr, FALSE, L"Local\\ProjectXAbierto");  // se suelta solo al acabar el proceso
    if (!h) return true;
    for (int k = 0; k < 40; ++k) {
        const DWORD w = WaitForSingleObject(h, 250);
        if (w == WAIT_OBJECT_0 || w == WAIT_ABANDONED) return true;
        const HWND v = FindWindowW(L"Project X", nullptr);
        if (!v) continue;  // está arrancando o acabando
        DWORD_PTR nada = 0;
        if (SendMessageTimeoutW(v, WM_NULL, 0, 0, SMTO_ABORTIFHUNG, 4000, &nada)) {  // contesta
            if (IsIconic(v)) ShowWindow(v, SW_RESTORE);
            SetForegroundWindow(v);
            return false;
        }
        if (MessageBoxW(nullptr, L"Project X ya está abierto, pero no responde.\n\n¿Cerrarlo y volver a abrirlo? Sigue como estaba.", L"Project X", MB_YESNO | MB_ICONWARNING | MB_SETFOREGROUND) != IDYES) return false;
        DWORD pid = 0;
        GetWindowThreadProcessId(v, &pid);
        if (HANDLE p = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid)) { TerminateProcess(p, 1); WaitForSingleObject(p, 5000); CloseHandle(p); }
    }
    return true;
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int) {
    gInst = hInst;
    for (int i = 1; i + 1 < __argc; ++i) {
        const std::string a = __argv ? __argv[i] : "";
        if (a == "--vigilante") return RunGuardian((DWORD)strtoul(__argv[i + 1], nullptr, 10));
        if (a == "--lanzar-vigilante") { LaunchGuardian((DWORD)strtoul(__argv[i + 1], nullptr, 10), true); return 0; }
    }
    if (__argc < 2 && !UnicaCopia()) return 0;
    SetUnhandledExceptionFilter(CrashHandler);
    ImGui_ImplWin32_EnableDpiAwareness();
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return 1;
    int argc = 0;  // argumentos en UTF-8
    wchar_t** wv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::vector<std::string> store;
    for (int i = 0; i < argc; ++i) store.push_back(Utf8(wv[i]));
    std::vector<char*> argv;
    for (auto& a : store) argv.push_back(&a[0]);
    const int r = ProjectXMain(argc, argv.data());
    CoUninitialize();
    return r;
}
