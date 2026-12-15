#pragma once
#include <cstdint>
namespace skills {
// Menu values consumed by the game: unavailable, ready, and low MP.
inline unsigned char state(unsigned id, unsigned maxId, unsigned current, unsigned cost){
    if(id==0 || id>maxId)return 0;
    return current>=cost ? 1:2;
}
}
