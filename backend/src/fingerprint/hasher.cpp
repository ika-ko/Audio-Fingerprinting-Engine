#include <iostream>
#include <vector>
#include <unordered_map>
#include <cstdint>
#include "../../include/shazam/fingerprint/hasher.hpp"
#include "../../include/shazam/types.hpp"
uint32_t generateHash(PeakPair& ppair){
    uint32_t output = 0;
    output |= (ppair.anchorBin&0x3FF)<<22;
    output |= (ppair.targetBin&0x3FF)<<12;
    output |= (ppair.deltaTime&0xFFF);
    return output;
}
std::unordered_map<uint32_t,std::vector<uint32_t>> createHashes(std::vector<Peak>& constellationMap,int targetZone){
    int size = constellationMap.size();
    std::unordered_map<uint32_t,std::vector<uint32_t>> output;
    PeakPair ppair;
    Peak anchor,target;
    for(int i=0;i<size;i++){
        anchor = constellationMap[i];
        for(int j =1;j<=targetZone && j+i<size;j++){
            target = constellationMap[i+j];
            uint32_t dt = target.frameIndex - anchor.frameIndex;
            if(dt==0) continue;
            if(dt >= 4096) break;
            if(anchor.freqBin==target.freqBin) continue;
            ppair.anchorBin = anchor.freqBin;
            ppair.targetBin = target.freqBin;
            ppair.deltaTime = dt;
            uint32_t hash = generateHash(ppair);
            output[hash].push_back(anchor.frameIndex);
        }
    }
    return output;
}