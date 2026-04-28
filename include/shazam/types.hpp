#pragma once
#include <cstdint>
struct Peak{
    uint16_t freqBin; 
    uint32_t frameIndex;
};

struct PeakPair{
    uint16_t anchorBin,targetBin;
    uint32_t deltaTime;
};

struct songEntry{
    uint32_t songID;
    uint32_t absoluteFrameIndex;
};