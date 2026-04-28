#pragma once
#include <cstdint>
#include <vector>
#include "../../../third_party/fftw/fftw3.h"
class FftwWrapper{
    private:
    size_t N;
    int binCount;
    float* inp;
    fftwf_complex* outp;
    fftwf_plan plan;
    public:
        FftwWrapper(size_t n) ;
        void execution();
        float* getInputBuffer();
        fftwf_complex* getOutputBuffer();
        int getBinCount();
    ~FftwWrapper();

    FftwWrapper(const FftwWrapper&) = delete;
    FftwWrapper& operator=(const FftwWrapper&) = delete;
};
class Spectrogram{
    private:
    FftwWrapper fft;
    float* fftwInputBuffer;
    std::vector<float> hannWindow; 
    public:
    Spectrogram(const int windowSize);
    void computeSpectrogram(std::vector<int16_t>& samples, std::vector<float>& magnitudes);
};