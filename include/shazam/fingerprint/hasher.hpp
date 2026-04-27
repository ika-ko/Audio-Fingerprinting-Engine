#pragma once
#include <iostream>
#include <vector>
#include <unordered_map>
#include <cstdint>
struct Peak{
    uint16_t freqBin; 
    uint32_t frameIndex;
};
struct PeakPair{
    uint16_t anchorBin,targetBin;
    uint32_t deltaTime;
};
class Hasher{
    public:
    Hasher();
    uint32_t generateHash(PeakPair& ppair);
    std::unordered_map<uint32_t,std::vector<uint32_t>> createHashes(std::vector<Peak>& constellationMap,int targetZone);
};