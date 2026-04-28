#pragma once
#include <iostream>
#include <vector>
#include <unordered_map>
#include <cstdint>
#include "../types.hpp"
    uint32_t generateHash(PeakPair& ppair);
    std::unordered_map<uint32_t,std::vector<uint32_t>> createHashes(std::vector<Peak>& constellationMap,int targetZone);