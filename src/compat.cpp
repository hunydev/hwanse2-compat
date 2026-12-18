#define WIN32_LEAN_AND_MEAN
#define CINTERFACE
#include <windows.h>
#include <commctrl.h>
#include <ddraw.h>
#include <bcrypt.h>
#include <cstring>
#include <cwchar>
#include <type_traits>
#include <new>
#include "profile.h"

static_assert(sizeof(void*) == 4, "Build for Win32");
namespace {
constexpr int W=640, H=480;
using DD=IDirectDraw;
using Surf=IDirectDrawSurface;
using Pal=IDirectDrawPalette;
struct Table { BITMAPINFOHEADER header; RGBQUAD colors[256]; };
struct Image : Surf {
    ULONG refs=1;
    int w=0,h=0,pitch=0;
    DWORD caps=0;
    BYTE key=0, *data=nullptr;
    HDC dc=nullptr;
    HBITMAP bitmap=nullptr;
    HGDIOBJ old=nullptr;
    ~Image(){
        if(old) SelectObject(dc,old);
        if(bitmap) DeleteObject(bitmap);
        if(dc) DeleteDC(dc);
    }
};
struct Colors : Pal {
    ULONG refs=1;
    PALETTEENTRY entries[256]{};
};
IDirectDrawVtbl api{};
IDirectDrawSurfaceVtbl surface{};
IDirectDrawPaletteVtbl palette{};
DD draw{&api};
ULONG refs;
HWND game;
Image* screen;
Table display{};
UINT_PTR timer;
bool windowed,dirty;

LONG baseStyle;
constexpr UINT_PTR uiId=420;

void present(){
    if(!screen || !game || IsIconic(game))return;
    RECT r{};
    GetClientRect(game,&r);
    int cw=r.right,ch=r.bottom;
    if(cw<=0 || ch<=0)return;
    int scale=min(cw/W,ch/H);
    int w=scale?W*scale:min(cw,ch*4/3),h=w*3/4;
    int x=(cw-w)/2,y=(ch-h)/2;
    HDC dc=GetDC(game);
    if(!dc)return;
    if(x>0){ PatBlt(dc,0,0,x,ch,BLACKNESS); PatBlt(dc,x+w,0,cw-w-x,ch,BLACKNESS); }
    if(y>0){ PatBlt(dc,x,0,w,y,BLACKNESS); PatBlt(dc,x,y+h,w,ch-h-y,BLACKNESS); }
    SetStretchBltMode(dc,COLORONCOLOR);
    StretchDIBits(dc,x,y,w,h,0,0,W,H,screen->data,
        reinterpret_cast<BITMAPINFO*>(&display),DIB_RGB_COLORS,SRCCOPY);
    ReleaseDC(game,dc);
    dirty=false;
}
void layout(){
    MONITORINFO mi{};mi.cbSize=sizeof(mi);
    GetMonitorInfoW(MonitorFromWindow(game,MONITOR_DEFAULTTONEAREST),&mi);
    RECT r=mi.rcMonitor;
    LONG style=baseStyle;
    if(windowed){
        RECT a=mi.rcWork;
        style=WS_OVERLAPPEDWINDOW|WS_VISIBLE;
        int factor=max(1,min((a.right-a.left-30)/W,(a.bottom-a.top-70)/H));
        r={0,0,W*factor,H*factor};
        AdjustWindowRect(&r,style,FALSE);
        OffsetRect(&r,(a.left+a.right-r.right-r.left)/2,(a.top+a.bottom-r.top-r.bottom)/2);
    }
    if(IsZoomed(game))ShowWindow(game,SW_RESTORE);
    SetWindowLongW(game,GWL_STYLE,style & ~WS_MAXIMIZE);
    SetWindowPos(game,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,
                 SWP_FRAMECHANGED|SWP_SHOWWINDOW);
    dirty=true;
}
LRESULT CALLBACK ui(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
    if(m==WM_GETMINMAXINFO)return DefWindowProcW(h,m,w,l);
    if(m==WM_SYSKEYDOWN && w==VK_RETURN && (l&(1L<<29))){
        if(!(l&(1L<<30))){windowed=!windowed;layout();}
        return 0;
    }
    if(m==WM_SYSCHAR && w==VK_RETURN)return 0;
    if(m==WM_TIMER && w==timer && timer){if(dirty)present();return 0;}
    if(m==WM_PAINT || m==WM_ACTIVATEAPP || m==WM_SIZE)dirty=true;
    if(m==WM_ERASEBKGND)return 1;
    if(m==WM_SETCURSOR && windowed){
        SetCursor(LoadCursor(nullptr,IDC_ARROW));return TRUE;
    }
    if(m==WM_NCDESTROY){RemoveWindowSubclass(h,ui,uiId);game=nullptr;}
    return DefSubclassProc(h,m,w,l);
}
HRESULT WINAPI coop(DD*,HWND h,DWORD){
    if(!h)return DDERR_INVALIDPARAMS;
    game=h;
    baseStyle=GetWindowLongW(h,GWL_STYLE);
    if(!SetWindowSubclass(h,ui,uiId,0))return DDERR_GENERIC;
    timer=SetTimer(h,uiId,15,nullptr);
    if(!timer)return DDERR_GENERIC;
    layout();
    return DD_OK;
}
HRESULT WINAPI mode(DD*,DWORD w,DWORD h,DWORD bits){
    return w==W && h==H && bits==8 ? DD_OK:DDERR_INVALIDMODE;
}
ULONG WINAPI releaseDraw(DD*){
    if(refs && !--refs){
        if(game){ KillTimer(game,timer);RemoveWindowSubclass(game,ui,uiId); }
        game=nullptr;timer=0;
    }
    return refs;
}
HRESULT WINAPI createSurface(DD*,DDSURFACEDESC* sd,Surf** out,IUnknown*){
    if(!sd || !out)return DDERR_INVALIDPARAMS;
    *out=nullptr;
    DWORD caps=sd->ddsCaps.dwCaps;
    bool primary=(caps&DDSCAPS_PRIMARYSURFACE)!=0;
    int w=primary?W:int(sd->dwWidth),h=primary?H:int(sd->dwHeight);
    if(w<=0 || h<=0 || w>8192 || h>8192)return DDERR_INVALIDPARAMS;
    Image* im=new(std::nothrow) Image();
    if(!im)return DDERR_OUTOFMEMORY;
    im->lpVtbl=&surface; im->w=w; im->h=h; im->pitch=(w+3)&~3;im->caps=caps;
    Table tb=display;
    tb.header.biWidth=w;tb.header.biHeight=-h;
    im->dc=CreateCompatibleDC(nullptr);
    im->bitmap=CreateDIBSection(im->dc,reinterpret_cast<BITMAPINFO*>(&tb),
                     DIB_RGB_COLORS,reinterpret_cast<void**>(&im->data),nullptr,0);
    if(!im->dc || !im->bitmap){delete im;return DDERR_OUTOFMEMORY;}
    im->old=SelectObject(im->dc,im->bitmap);
    if(primary)screen=im;
    *out=im;
    return DD_OK;
}
ULONG WINAPI releaseSurface(Surf* s){
    auto im=static_cast<Image*>(s);
    if(--im->refs)return im->refs;
    if(screen==im)screen=nullptr;
    delete im;return 0;
}
HRESULT WINAPI describe(Surf* s,DDSURFACEDESC* d){
    if(!d)return DDERR_INVALIDPARAMS;
    auto im=static_cast<Image*>(s);
    *d={};d->dwSize=sizeof(*d);
    d->dwFlags=DDSD_CAPS|DDSD_HEIGHT|DDSD_WIDTH|DDSD_PITCH|DDSD_PIXELFORMAT|DDSD_LPSURFACE;
    d->dwWidth=im->w;d->dwHeight=im->h;d->lPitch=im->pitch;d->lpSurface=im->data;
    d->ddsCaps.dwCaps=im->caps;
    d->ddpfPixelFormat.dwSize=sizeof(DDPIXELFORMAT);
    d->ddpfPixelFormat.dwFlags=DDPF_RGB|DDPF_PALETTEINDEXED8;
    d->ddpfPixelFormat.dwRGBBitCount=8;
    return DD_OK;
}
HRESULT WINAPI lock(Surf* s,RECT* rc,DDSURFACEDESC* d,DWORD,HANDLE){
    HRESULT hr=describe(s,d);
    if(FAILED(hr))return hr;
    if(rc){
        if(rc->left<0 || rc->top<0 || rc->right>LONG(d->dwWidth) || rc->bottom>LONG(d->dwHeight)
            || IsRectEmpty(rc))return DDERR_INVALIDRECT;
        d->lpSurface=static_cast<BYTE*>(d->lpSurface)+rc->top*d->lPitch+rc->left;
    }
    return DD_OK;
}
HRESULT WINAPI unlock(Surf* s,void*){if(s==screen)dirty=true;return DD_OK;}
HRESULT WINAPI getDC(Surf* s,HDC* out){
    if(!out)return DDERR_INVALIDPARAMS;
    *out=static_cast<Image*>(s)->dc;
    SetDIBColorTable(*out,0,256,display.colors);
    return DD_OK;
}
HRESULT WINAPI doneDC(Surf* s,HDC){GdiFlush();return unlock(s,nullptr);}
HRESULT WINAPI colorKey(Surf* s,DWORD,DDCOLORKEY* k){
    static_cast<Image*>(s)->key=k?BYTE(k->dwColorSpaceLowValue):0;return DD_OK;
}
HRESULT WINAPI blt(Surf* dst,RECT* dr,Surf* src,RECT* sr,DWORD flags,DDBLTFX* fx){
    auto d=static_cast<Image*>(dst);
    auto s=static_cast<Image*>(src);
    RECT b=dr?*dr:RECT{0,0,d->w,d->h},clip{},limits{0,0,d->w,d->h};
    if(!IntersectRect(&clip,&b,&limits))return DD_OK;
    if(d==screen)dirty=true;
    if((flags&DDBLT_COLORFILL) && fx){
        for(int y=clip.top;y<clip.bottom;++y)
            memset(d->data+y*d->pitch+clip.left,BYTE(fx->dwFillColor),clip.right-clip.left);
        return DD_OK;
    }
    if(!s)return DDERR_INVALIDPARAMS;
    RECT a=sr?*sr:RECT{0,0,s->w,s->h};
    int sw=a.right-a.left,sh=a.bottom-a.top,dw=b.right-b.left,dh=b.bottom-b.top;
    if(sw<=0 || sh<=0)return DD_OK;
    bool key=(flags&DDBLT_KEYSRC)!=0;
    bool reverse=d==s && b.top>a.top;
    for(int row=clip.top;row<clip.bottom;row++){
        int y=reverse?clip.bottom-1-(row-clip.top):row;
        int sy=a.top+(y-b.top)*sh/dh;
        if(sy<0||sy>=s->h)continue;
        BYTE* to=d->data+y*d->pitch;
        const BYTE* from=s->data+sy*s->pitch;
        if(sw==dw && !key){
            int x=max(clip.left,b.left-a.left);
            int end=min(clip.right,b.left-a.left+s->w);
            if(x<end)memmove(to+x,from+(a.left+x-b.left),end-x);
        }else{
            for(int x=clip.left;x<clip.right;x++){
                int sx=a.left+(x-b.left)*sw/dw;
                if(sx>=0 && sx<s->w && (!key||from[sx]!=s->key))to[x]=from[sx];
            }
        }
    }
    return DD_OK;
}
HRESULT WINAPI fast(Surf* d,DWORD x,DWORD y,Surf* s,RECT* sr,DWORD f){
    if(!s)return DDERR_INVALIDPARAMS;
    Image* im=static_cast<Image*>(s);
    RECT r=sr?*sr:RECT{0,0,im->w,im->h};
    RECT t={LONG(x),LONG(y),LONG(x)+r.right-r.left,LONG(y)+r.bottom-r.top};
    return blt(d,&t,s,&r,(f&DDBLTFAST_SRCCOLORKEY)?DDBLT_KEYSRC:0,nullptr);
}
HRESULT WINAPI setEntries(Pal* p,DWORD,DWORD start,DWORD n,PALETTEENTRY* data){
    if(start>=256 || n>256-start || !data)return DDERR_INVALIDPARAMS;
    auto c=static_cast<Colors*>(p);
    for(DWORD i=0;i<n;i++){
        auto e=data[i];c->entries[start+i]=e;
        display.colors[start+i]={e.peBlue,e.peGreen,e.peRed,0};
    }
    dirty=true;
    return DD_OK;
}
HRESULT WINAPI getEntries(Pal* p,DWORD,DWORD start,DWORD n,PALETTEENTRY* data){
    if(start>=256 || n>256-start || !data)return DDERR_INVALIDPARAMS;
    memcpy(data,static_cast<Colors*>(p)->entries+start,n*sizeof(*data));return DD_OK;
}
HRESULT WINAPI createPalette(DD*,DWORD,PALETTEENTRY* data,Pal** out,IUnknown*){
    if(!out||!data)return DDERR_INVALIDPARAMS;
    auto c=new(std::nothrow) Colors();
    if(!c)return DDERR_OUTOFMEMORY;
    c->lpVtbl=&palette;*out=c;
    return setEntries(c,0,0,256,data);
}
ULONG WINAPI releasePalette(Pal* p){
    auto c=static_cast<Colors*>(p);
    if(--c->refs)return c->refs;
    delete c;return 0;
}
HRESULT WINAPI attachPalette(Surf*,Pal*){return DD_OK;}
HRESULT WINAPI restore(Surf*){return DD_OK;}
HRESULT WINAPI desktop(DD*){return DD_OK;}
ULONG WINAPI refDraw(DD*){return ++refs;}
ULONG WINAPI refSurface(Surf* s){return ++static_cast<Image*>(s)->refs;}
ULONG WINAPI refPalette(Pal* p){return ++static_cast<Colors*>(p)->refs;}
// Variant builds can request extra methods. Return a typed COM failure rather
// than calling an empty vtable slot, retaining each method's x86 calling convention.
template<class... A>
HRESULT WINAPI unsupported(A...){return DDERR_UNSUPPORTED;}
template<typename T>
HRESULT WINAPI query(T* self,REFIID id,void** out){
    if(!out)return E_POINTER;
    *out=nullptr;
    const IID* type=nullptr;
    if constexpr(std::is_same_v<T,DD>)type=&IID_IDirectDraw;
    else if constexpr(std::is_same_v<T,Surf>)type=&IID_IDirectDrawSurface;
    else type=&IID_IDirectDrawPalette;
    if(!IsEqualIID(id,IID_IUnknown) && !IsEqualIID(id,*type))return E_NOINTERFACE;
    self->lpVtbl->AddRef(self);
    *out=self;
    return S_OK;
}
HRESULT WINAPI displayMode(DD*,DDSURFACEDESC* d){
    if(!d || d->dwSize!=sizeof(*d))return DDERR_INVALIDPARAMS;
    *d={};d->dwSize=sizeof(*d);
    d->dwFlags=DDSD_WIDTH|DDSD_HEIGHT|DDSD_PITCH|DDSD_PIXELFORMAT;
    d->dwWidth=W;d->dwHeight=H;d->lPitch=W;
    d->ddpfPixelFormat.dwSize=sizeof(DDPIXELFORMAT);
    d->ddpfPixelFormat.dwFlags=DDPF_RGB|DDPF_PALETTEINDEXED8;
    d->ddpfPixelFormat.dwRGBBitCount=8;
    return DD_OK;
}
HRESULT WINAPI surfaceCaps(Surf* s,DDSCAPS* caps){
    if(!caps)return DDERR_INVALIDPARAMS;
    caps->dwCaps=static_cast<Image*>(s)->caps;
    return DD_OK;
}
HRESULT WINAPI pixelFormat(Surf*,DDPIXELFORMAT* format){
    if(!format || format->dwSize!=sizeof(*format))return DDERR_INVALIDPARAMS;
    DDSURFACEDESC d{}; d.dwSize=sizeof(d);
    displayMode(nullptr,&d);
    *format=d.ddpfPixelFormat;
    return DD_OK;
}
void init(){
    auto& h=display.header;
    h.biSize=sizeof(h);h.biWidth=W;h.biHeight=-H;h.biPlanes=1;
    h.biBitCount=8;h.biCompression=BI_RGB;h.biClrUsed=256;
    display.colors[255]={255,255,255,0};
    api.AddRef=refDraw;api.Release=releaseDraw;api.SetCooperativeLevel=coop;api.SetDisplayMode=mode;
    api.CreateSurface=createSurface;api.CreatePalette=createPalette;api.RestoreDisplayMode=desktop;
    surface.AddRef=refSurface;surface.Release=releaseSurface;surface.Blt=blt;surface.BltFast=fast;
    surface.GetSurfaceDesc=describe;surface.Lock=lock;surface.Unlock=unlock;
    surface.GetDC=getDC;surface.ReleaseDC=doneDC;surface.SetColorKey=colorKey;
    surface.SetPalette=attachPalette;surface.Restore=restore;surface.IsLost=restore;
    palette.AddRef=refPalette;palette.Release=releasePalette;
    palette.GetEntries=getEntries;palette.SetEntries=setEntries;
    api.QueryInterface=query;surface.QueryInterface=query;palette.QueryInterface=query;
    api.GetDisplayMode=displayMode;surface.GetCaps=surfaceCaps;surface.GetPixelFormat=pixelFormat;
    api.Compact=unsupported;api.CreateClipper=unsupported;api.DuplicateSurface=unsupported;
    api.EnumDisplayModes=unsupported;api.EnumSurfaces=unsupported;api.FlipToGDISurface=unsupported;
    api.GetCaps=unsupported;api.GetFourCCCodes=unsupported;api.GetGDISurface=unsupported;
    api.GetMonitorFrequency=unsupported;api.GetScanLine=unsupported;api.GetVerticalBlankStatus=unsupported;
    api.Initialize=unsupported;api.WaitForVerticalBlank=unsupported;
    surface.AddAttachedSurface=unsupported;surface.AddOverlayDirtyRect=unsupported;
    surface.BltBatch=unsupported;surface.DeleteAttachedSurface=unsupported;
    surface.EnumAttachedSurfaces=unsupported;surface.EnumOverlayZOrders=unsupported;
    surface.Flip=unsupported;surface.GetAttachedSurface=unsupported;surface.GetBltStatus=unsupported;
    surface.GetClipper=unsupported;surface.GetColorKey=unsupported;surface.GetFlipStatus=unsupported;
    surface.GetOverlayPosition=unsupported;surface.GetPalette=unsupported;surface.Initialize=unsupported;
    surface.SetClipper=unsupported;surface.SetOverlayPosition=unsupported;
    surface.UpdateOverlay=unsupported;surface.UpdateOverlayDisplay=unsupported;
    surface.UpdateOverlayZOrder=unsupported;
    palette.GetCaps=unsupported;palette.Initialize=unsupported;
}
}
extern "C" HRESULT WINAPI DirectDrawCreate(GUID*,DD** out,IUnknown* outer){
    if(!out||outer)return DDERR_INVALIDPARAMS;
    *out=nullptr;
    if(!refs){
        const bool reference=matchGame();
        if(!reference && !gameFolder())return DDERR_UNSUPPORTED;
        init();
        if(reference){
            configureFonts();
            camp::registerMenu();
        }
    }
    refDraw(&draw); *out=&draw;
    return DD_OK;
}
