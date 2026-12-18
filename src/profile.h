#pragma once
// A known local reference, not a publisher signature or a list of all editions.
inline bool matchGame(){
    static constexpr BYTE target[32]={
        0xe6,0x46,0x2f,0xbd,0x0f,0x0b,0xcd,0xb7,0xba,0x19,0x84,0xb3,0xc8,0x15,0x77,0xf3,
        0x24,0x1e,0x54,0x34,0x95,0xca,0x5f,0xac,0xe5,0x10,0x4f,0x52,0x76,0xea,0xf1,0xd8
    };
    WCHAR path[32768];
    DWORD n=GetModuleFileNameW(nullptr,path,32768);
    if(!n || n>=32768)return false;
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,
                         OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)return false;
    LARGE_INTEGER size{};
    bool ok=GetFileSizeEx(file,&size) && size.QuadPart==1523200;
    HANDLE mapping=ok?CreateFileMappingW(file,nullptr,PAGE_READONLY,0,0,nullptr):nullptr;
    auto data=mapping?static_cast<BYTE*>(MapViewOfFile(mapping,FILE_MAP_READ,0,0,0)):nullptr;
    BYTE digest[32]{};
    BCRYPT_ALG_HANDLE alg{};
    ok=data && BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)==0
        && BCryptHash(alg,nullptr,0,data,size.LowPart,digest,sizeof digest)==0
        && memcmp(digest,target,sizeof target)==0;
    if(alg)BCryptCloseAlgorithmProvider(alg,0);
    if(data)UnmapViewOfFile(data);
    if(mapping)CloseHandle(mapping);
    CloseHandle(file);
    return ok;
}
// The display-only path uses public DirectDraw calls exclusively. This check
// limits accidental use by unrelated programs, not a claim of authenticity.
inline bool gameFolder(){
    WCHAR path[32768];
    const auto n=GetModuleFileNameW(nullptr,path,32768);
    if(!n || n>=32768)return false;
    WCHAR* slash=wcsrchr(path,L'\\');
    if(!slash || _wcsicmp(slash+1,L"Hwanse2.exe")!=0)return false;
    constexpr WCHAR data[]=L"GAMEDATA.DAT";
    if(size_t(slash+1-path)+_countof(data)>_countof(path))return false;
    memcpy(slash+1,data,sizeof(data));
    const auto attr=GetFileAttributesW(path);
    return attr!=INVALID_FILE_ATTRIBUTES && !(attr&FILE_ATTRIBUTE_DIRECTORY);
}
inline void configureFonts(){
    // Five writable LOGFONTA records read during the game's font initialization.
    auto fonts=reinterpret_cast<LOGFONTA*>(reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr))+0x54768);
    static_assert(sizeof(LOGFONTA)==60);
    const int original[]={9,-7,-16,-12,-24};
    for(int i=0;i<5;i++)if(fonts[i].lfWidth!=original[i])return;
    fonts[0].lfHeight=16;
    for(int i=0;i<5;i++) fonts[i].lfWidth+=original[i]>0?-1:1;
}
#include "skills.h"
namespace camp {
struct Command { BYTE op,bank,kind,extra; };
struct Menu { BYTE reserved[64]; Command* current; };
using MenuAction=void (__cdecl*)(Menu*);
static MenuAction original;
struct Skill { BYTE prefix[17]; BYTE cost; };
struct Entry { const Skill* skill; DWORD icon; };
struct Actor { BYTE prefix[14]; WORD mp; };
static_assert(sizeof(Entry)==8 && sizeof(Command)==4);

static void __cdecl options(Menu* menu){
    const auto cmd=menu->current;
    if(cmd->kind!=5){original(menu);return;}
    // Only the camp skill selector has a missing hero-table lookup.
    const auto base=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    BYTE* enabled=base+(cmd->bank?0x19e360:0x19e370);
    std::memset(enabled,0,12);
    const unsigned slot=base[0x19e33e],category=base[0x19e341];
    const unsigned hero=slot<3?base[0x576e9+slot]:255u;
    if(hero<3 && category<6){
        const auto actor=reinterpret_cast<Actor**>(base+0x19db30)[slot];
        const auto entries=reinterpret_cast<Entry**>(base+0xd2488)[hero];
        const auto list=base+0x577a6+216*hero+6*category;
        constexpr unsigned last[]={65,52,39};
        for(int k=0;k<6;k++){
            unsigned id=list[k];
            if(!actor || !entries || !id || id>last[hero])continue;
            const Skill* s=entries[id].skill;
            if(s)enabled[k]=skills::state(id,last[hero],actor->mp,s->cost);
        }
    }
    ++menu->current;
}
static bool registerMenu(){
    // This build has an in-game event table in writable data.
    // Leave all other commands and the on-disk game files untouched.
    if(original)return true;
    auto base=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    auto& action=*reinterpret_cast<MenuAction*>(base+0x40760);
    if(action!=reinterpret_cast<MenuAction>(base+0xb49e))return false;
    original=action;
    action=options;
    return true;
}
}
