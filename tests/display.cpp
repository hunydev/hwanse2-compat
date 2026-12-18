// Synthetic 32-bit client, without game code or actual game data.
#define WIN32_LEAN_AND_MEAN
#define CINTERFACE
#include <windows.h>
#include <ddraw.h>
#include <cassert>
#include <cstdio>
int main(){
    WCHAR path[32768],loaded[32768];
    const auto len=GetFullPathNameW(L"ddraw.dll",_countof(path),path,nullptr);
    assert(len && len<_countof(path));
    HMODULE dll=LoadLibraryW(path);
    assert(dll && GetModuleFileNameW(dll,loaded,_countof(loaded))==len && !_wcsicmp(path,loaded));
    using Create=HRESULT (WINAPI *)(GUID*,IDirectDraw**,IUnknown*);
    auto create=reinterpret_cast<Create>(GetProcAddress(dll,"DirectDrawCreate"));
    assert(create);
    for(int i=0;i<2;++i){
        IDirectDraw* dd=nullptr;
        assert(create(nullptr,&dd,nullptr)==DD_OK && dd);
        void* same=nullptr;
        assert(dd->lpVtbl->QueryInterface(dd,IID_IUnknown,&same)==S_OK && same==dd);
        assert(dd->lpVtbl->Release(dd)==1);
        assert(dd->lpVtbl->QueryInterface(dd,IID_IDirectDraw2,&same)==E_NOINTERFACE && !same);
        assert(dd->lpVtbl->SetDisplayMode(dd,640,480,8)==DD_OK);
        assert(dd->lpVtbl->Compact(dd)==DDERR_UNSUPPORTED);
        DDSURFACEDESC d{};d.dwSize=sizeof(d);
        assert(dd->lpVtbl->GetDisplayMode(dd,&d)==DD_OK && d.dwWidth==640 && d.dwHeight==480);
        d.ddsCaps.dwCaps=DDSCAPS_PRIMARYSURFACE;
        IDirectDrawSurface* s=nullptr;
        assert(dd->lpVtbl->CreateSurface(dd,&d,&s,nullptr)==DD_OK);
        assert(s->lpVtbl->Flip(s,nullptr,0)==DDERR_UNSUPPORTED);
        assert(s->lpVtbl->GetPixelFormat(s,&d.ddpfPixelFormat)==DD_OK && d.ddpfPixelFormat.dwRGBBitCount==8);
        assert(s->lpVtbl->Lock(s,nullptr,&d,0,nullptr)==DD_OK && d.lpSurface && d.lPitch==640);
        assert(s->lpVtbl->Unlock(s,d.lpSurface)==DD_OK);
        assert(s->lpVtbl->Release(s)==0);
        assert(dd->lpVtbl->Release(dd)==0);
    }
    assert(FreeLibrary(dll));
    puts("PASS: different executable, display only, COM calls, graceful fallback, reopen");
}
