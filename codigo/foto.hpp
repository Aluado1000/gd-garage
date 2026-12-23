// GD Garage - recorta e grava as fotos (WIC, em JPG 640x360). GPL-3.0.
#pragma once
#include <windows.h>
#include <wincodec.h>
#include <string>
#include <vector>
namespace foto {
struct Com { bool ok; Com() { ok = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)); } ~Com() { if (ok) CoUninitialize(); } };
template <class T> struct P { T* p = nullptr; ~P() { if (p) p->Release(); } T** operator&() { return &p; } T* operator->() const { return p; } operator T*() const { return p; } };
inline IWICImagingFactory* factory() { IWICImagingFactory* f = nullptr; CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, reinterpret_cast<void**>(&f)); return f; }
// recorte central (0..1) de uma imagem para 640x360; false se nao deu ou se a foto saiu preta
inline bool finish(IWICImagingFactory* f, IWICBitmapSource* src, float part, const std::wstring& out) {
    UINT w = 0, h = 0; if (FAILED(src->GetSize(&w, &h)) || w < 320 || h < 180) return false;
    UINT ch = UINT(float(h) * part), cw = ch * 16 / 9; if (cw > w) { cw = w; ch = cw * 9 / 16; }
    P<IWICBitmapClipper> c; P<IWICBitmapScaler> s; P<IWICFormatConverter> k; WICRect r{INT((w - cw) / 2), INT((h - ch) / 2), INT(cw), INT(ch)};
    if (FAILED(f->CreateBitmapClipper(&c)) || FAILED(c->Initialize(src, &r)) || FAILED(f->CreateBitmapScaler(&s)) || FAILED(s->Initialize(c, 640, 360, WICBitmapInterpolationModeFant)) ||
        FAILED(f->CreateFormatConverter(&k)) || FAILED(k->Initialize(s, GUID_WICPixelFormat24bppBGR, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return false;
    std::vector<BYTE> px(640 * 360 * 3); if (FAILED(k->CopyPixels(nullptr, 640 * 3, UINT(px.size()), px.data()))) return false;
    size_t lit = 0; for (size_t i = 0; i < px.size(); i += 7) lit += px[i] > 12; if (lit < px.size() / 7 / 50) return false;
    const std::wstring tmp = out + L".tmp"; bool ok = false;
    {
        P<IWICStream> st; P<IWICBitmapEncoder> e; P<IWICBitmapFrameEncode> fr; P<IPropertyBag2> bag; WICPixelFormatGUID pf = GUID_WICPixelFormat24bppBGR;
        if (FAILED(f->CreateStream(&st)) || FAILED(st->InitializeFromFilename(tmp.c_str(), GENERIC_WRITE)) || FAILED(f->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &e)) || FAILED(e->Initialize(st, WICBitmapEncoderNoCache)) || FAILED(e->CreateNewFrame(&fr, &bag))) return false;
        if (bag) { PROPBAG2 o{}; wchar_t n[] = L"ImageQuality"; o.pstrName = n; VARIANT v; VariantInit(&v); v.vt = VT_R4; v.fltVal = 0.90f; bag->Write(1, &o, &v); }
        ok = SUCCEEDED(fr->Initialize(bag)) && SUCCEEDED(fr->SetSize(640, 360)) && SUCCEEDED(fr->SetPixelFormat(&pf)) && IsEqualGUID(pf, GUID_WICPixelFormat24bppBGR) && SUCCEEDED(fr->WritePixels(360, 640 * 3, UINT(px.size()), px.data())) && SUCCEEDED(fr->Commit()) && SUCCEEDED(e->Commit());
    }
    bool put = false; for (int i = 0; ok && !put && i < 10; ++i) { put = MoveFileExW(tmp.c_str(), out.c_str(), MOVEFILE_REPLACE_EXISTING) != 0; if (!put) Sleep(30); }
    if (!put) { DeleteFileW(tmp.c_str()); return false; }
    return true;
}
inline bool fromPng(const std::wstring& png, float part, const std::wstring& out) {
    Com com; P<IWICImagingFactory> f; f.p = factory(); if (!f) return false; P<IWICBitmapDecoder> d; P<IWICBitmapFrameDecode> fr;
    return SUCCEEDED(f->CreateDecoderFromFilename(png.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d)) && SUCCEEDED(d->GetFrame(0, &fr)) && finish(f, fr, part, out);
}
inline BOOL CALLBACK pick(HWND h, LPARAM p) {
    DWORD pid = 0; GetWindowThreadProcessId(h, &pid); if (pid != GetCurrentProcessId() || !IsWindowVisible(h) || GetWindow(h, GW_OWNER) || (GetWindowLongPtrW(h, GWL_EXSTYLE) & (WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE))) return TRUE;
    RECT r; GetClientRect(h, &r); auto* b = reinterpret_cast<std::pair<HWND, LONG>*>(p); if (r.right >= 640 && r.right * r.bottom > b->second) *b = {h, r.right * r.bottom}; return TRUE;
}
// a janela do jogo direto da tela (so se ela estiver na frente)
inline bool fromScreen(float part, const std::wstring& out) {
    std::pair<HWND, LONG> b{nullptr, 0}; EnumWindows(pick, reinterpret_cast<LPARAM>(&b)); if (!b.first || GetForegroundWindow() != b.first) return false;
    RECT r; GetClientRect(b.first, &r); POINT o{0, 0}; ClientToScreen(b.first, &o); HDC s = GetDC(nullptr), m = CreateCompatibleDC(s); HBITMAP bm = CreateCompatibleBitmap(s, r.right, r.bottom); HGDIOBJ old = SelectObject(m, bm);
    bool ok = BitBlt(m, 0, 0, r.right, r.bottom, s, o.x, o.y, SRCCOPY) != 0; SelectObject(m, old); DeleteDC(m); ReleaseDC(nullptr, s);
    if (ok) { Com com; P<IWICImagingFactory> f; f.p = factory(); P<IWICBitmap> w; ok = f && SUCCEEDED(f->CreateBitmapFromHBITMAP(bm, nullptr, WICBitmapIgnoreAlpha, &w)) && finish(f, w, part, out); }
    DeleteObject(bm); return ok;
}
}
