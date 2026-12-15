#include "../src/compat.cpp"
#include <cassert>
#include <cstdio>
int main(){
    // Check the actual release library and undecorated name from build/, too.
    HMODULE dll = LoadLibraryW(L".\\ddraw.dll");
    assert(dll);
    auto create = GetProcAddress(dll, "DirectDrawCreate");
    assert(create);
    using Create = HRESULT (WINAPI *)(GUID*, DD**, IUnknown*);
    DD* output = nullptr;
    assert(reinterpret_cast<Create>(create)(nullptr, &output, nullptr) == DDERR_UNSUPPORTED);
    assert(!output);
    assert(FreeLibrary(dll));
    puts("PASS: packaged x86 DLL loads, exports DirectDrawCreate and rejects non-game host");
    assert(!matchGame());
    init();
    assert(mode(&draw,640,480,8)==DD_OK);
    assert(FAILED(mode(&draw,800,600,32)));
    for(unsigned id=0;id<70;id++)
        for(unsigned mp=0;mp<256;mp++)
            for(unsigned cost=0;cost<256;cost++){
                unsigned want=(!id || id>65)?0:((mp<cost)?2:1);
                assert(skills::state(id,65,mp,cost)==want);
            }
    DDSURFACEDESC d{};
    d.dwSize=sizeof(d);d.dwWidth=7;d.dwHeight=5;
    Surf *a,*b;
    assert(createSurface(&draw,&d,&a,nullptr)==DD_OK);
    assert(createSurface(&draw,&d,&b,nullptr)==DD_OK);
    auto src=static_cast<Image*>(a);
    auto dst=static_cast<Image*>(b);
    assert(src->pitch==8);
    DDBLTFX f{};f.dwFillColor=19;
    assert(blt(b,nullptr,nullptr,nullptr,DDBLT_COLORFILL,&f)==DD_OK);
    src->data[1]=7;
    RECT pos={-1,1,6,6};
    blt(b,&pos,a,nullptr,DDBLT_KEYSRC,nullptr);
    assert(dst->data[8]==7 && dst->data[9]==19);
    RECT from={0,0,2,1},to={2,2,6,4};
    blt(b,&to,a,&from,0,nullptr);
    assert(dst->data[18]==0 && dst->data[20]==7 && dst->data[29]==7);
    fast(b,0,0,a,nullptr,DDBLTFAST_SRCCOLORKEY);
    assert(dst->data[0]==19 && dst->data[1]==7);
    RECT outside={-1,-1,4,4};
    assert(FAILED(lock(b,&outside,&d,0,0)));
    PALETTEENTRY entries[256]{};entries[22]={7,8,9,0};
    Pal* p=nullptr;
    assert(createPalette(&draw,0,entries,&p,nullptr)==DD_OK);
    assert(display.colors[22].rgbBlue==9 && display.colors[22].rgbRed==7);
    assert(FAILED(setEntries(p,0,255,2,entries)));
    assert(releasePalette(p)==0);
    assert(releaseSurface(a)==0 && releaseSurface(b)==0);
    puts("PASS: unsupported host, display modes, skill states, pitch, clipping, stretch, transparency, palette");
}
