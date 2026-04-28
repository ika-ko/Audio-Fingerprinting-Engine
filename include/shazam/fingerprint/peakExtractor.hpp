#pragma once
#include <vector>
#include <cstdint>
#include "../types.hpp"
class PeakExtractor{
    private:
    int writeIndex;
    bool isFull;
    uint32_t frame;
    std::vector< std::vector<float>> buffer;
    std::vector<Peak> constellationMap;
    public:
    PeakExtractor(int fftWindowSize);
    void feedBuffer(std::vector<float>& magnitudes);
    void detectPeaks();
    std::vector<Peak> PeakExtractor::finalize();
};