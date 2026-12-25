// Abre el buscador de carpetas de varias maneras y mira si la ventana del programa y la del buscador contestan
#include <windows.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <atomic>
#include <cstdio>
#include <string>
#include <thread>
static HWND gMain;
static std::atomic<long> gCuadros{0};
static std::atomic<bool> gFin{false};
static LRESULT CALLBACK P(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcW(h, m, w, l); }
static std::string U(const wchar_t* w) { char b[2048]; WideCharToMultiByte(CP_UTF8, 0, w, -1, b, sizeof b, 0, 0); return b; }
static std::string Elige(HWND due) {
    IFileOpenDialog* d = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d));
    if (FAILED(hr)) { printf("  no se crea %08lx\n", hr); return ""; }
    DWORD o; d->GetOptions(&o); d->SetOptions(o | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR);
    d->SetTitle(L"PRUEBA");
    hr = d->Show(due);
    std::string out;
    if (SUCCEEDED(hr)) { IShellItem* it; if (SUCCEEDED(d->GetResult(&it))) { wchar_t* p; if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p))) out = U(p); it->Release(); } }
    else printf("  Show %08lx\n", hr);
    d->Release();
    return out;
}
static HWND Busca() { HWND h = nullptr; while ((h = FindWindowExW(nullptr, h, L"#32770", L"PRUEBA"))) { DWORD p; GetWindowThreadProcessId(h, &p); if (p == GetCurrentProcessId()) return h; } return nullptr; }
static bool Contesta(HWND h) { DWORD_PTR r; return SendMessageTimeoutW(h, WM_NULL, 0, 0, SMTO_NORMAL, 1500, &r) != 0; }
static HWND gEdit;
static BOOL CALLBACK Hijos(HWND h, LPARAM) { wchar_t c[64]; GetClassNameW(h, c, 64); if (!wcscmp(c, L"Edit") && IsWindowVisible(h)) { gEdit = h; printf("  edit id %d\n", GetDlgCtrlID(h)); } return TRUE; }
static void Vigila(const wchar_t* carpeta) {
    HWND h = nullptr;
    const DWORD t0 = GetTickCount();
    while (!h && GetTickCount() - t0 < 20000) { Sleep(100); h = Busca(); }
    printf("  buscador %s a los %lu ms\n", h ? "abierto" : "NO SALE", GetTickCount() - t0);
    if (h) {
        for (int k = 0; k < 6 && !gFin; ++k) {
            const long c = gCuadros;
            const bool b = Contesta(h), m = Contesta(gMain);
            Sleep(500);
            printf("  buscador %s, ventana %s, cuadros en 0,5 s: %ld\n", b ? "contesta" : "NO CONTESTA", m ? "contesta" : "NO CONTESTA", gCuadros - c);
        }
        gEdit = nullptr;
        EnumChildWindows(h, Hijos, 0);
        if (gEdit) { DWORD_PTR r; printf("  escribe %d\n", (int)SendMessageTimeoutW(gEdit, WM_SETTEXT, 0, (LPARAM)carpeta, SMTO_NORMAL, 3000, &r)); }
        Sleep(300);
        PostMessageW(h, WM_COMMAND, IDOK, 0);
        const DWORD t1 = GetTickCount();
        while (!gFin && GetTickCount() - t1 < 15000) Sleep(50);
        printf("  tras aceptar: %s a los %lu ms\n", gFin ? "cerrado" : "COLGADO", GetTickCount() - t1);
    }
    fflush(stdout);
    if (!gFin) { Sleep(3000); if (!gFin) { printf("  SE HA QUEDADO COLGADO\n"); fflush(stdout); TerminateProcess(GetCurrentProcess(), 3); } }
}
int wmain(int argc, wchar_t** argv) {
    const std::wstring modo = argc > 1 ? argv[1] : L"mta", carpeta = argc > 2 ? argv[2] : L"C:\\";
    wprintf(L"== %ls  %ls\n", modo.c_str(), carpeta.c_str());
    fflush(stdout);
    CoInitializeEx(nullptr, modo == L"sta" ? COINIT_APARTMENTTHREADED : COINIT_MULTITHREADED);
    WNDCLASSW wc = {}; wc.lpfnWndProc = P; wc.lpszClassName = L"X"; wc.hInstance = GetModuleHandleW(nullptr); RegisterClassW(&wc);
    gMain = CreateWindowW(L"X", L"principal", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 50, 50, 1000, 700, nullptr, nullptr, wc.hInstance, nullptr);
    std::thread v(Vigila, carpeta.c_str());
    std::string r;
    if (modo == L"hilo") {  // lo nuevo: en su hilo, y la ventana sigue
        std::thread t([&] { CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE); r = Elige(gMain); CoUninitialize(); gFin = true; });
        while (!gFin) { MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } ++gCuadros; Sleep(16); }
        t.join();
    } else { r = Elige(gMain); gFin = true; }
    v.join();
    printf("  resultado: '%s'\n", r.c_str());
    return r.empty() ? 1 : 0;
}
