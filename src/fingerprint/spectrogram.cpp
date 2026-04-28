#include <vector>
#include "../../third_party/fftw/fftw3.h"
#include "../../include/shazam/fingerprint/spectrogrm.hpp"
#include "../../include/shazam/audio/wav_reader.hpp"
#include <cmath>
#ifndef M_PI
    #define M_PI 3.14159265358979323846
#endif

        FftwWrapper::FftwWrapper(size_t n) : N(n){
            inp = fftwf_alloc_real(n);
            size_t outputSize = (N / 2) + 1;
            binCount = outputSize;
            outp =fftwf_alloc_complex(outputSize);
            plan = fftwf_plan_dft_r2c_1d(n, inp, outp, FFTW_MEASURE);
        } 
        void FftwWrapper::execution(){
            fftwf_execute(plan);
        }
        float* FftwWrapper::getInputBuffer() { return inp; }
        fftwf_complex* FftwWrapper::getOutputBuffer() { return outp; }
        int FftwWrapper::getBinCount(){return binCount;}
    FftwWrapper::~FftwWrapper() {
        if (plan) fftwf_destroy_plan(plan);
        if (inp) fftwf_free(inp);
        if (outp) fftwf_free(outp);
    }


std::vector<float> precomputeHann(int windowSize) {
    if (windowSize <= 1) return {1.0f};
    
    std::vector<float> output(windowSize);
    const double factor = 2.0 *M_PI / (windowSize - 1);

    for (int i = 0; i < windowSize; ++i) {
        output[i] = static_cast<float>(0.5 * (1.0 - std::cos(factor * i)));
    }
    return output;
}

Spectrogram::Spectrogram(const int windowSize): fft(windowSize){
    fftwInputBuffer = fft.getInputBuffer();
    hannWindow = precomputeHann(windowSize);
}
void Spectrogram::computeSpectrogram(std::vector<int16_t>& samples, std::vector<float>& magnitudes ){
    for(int i =0;i<samples.size();i++){
            fftwInputBuffer[i] = (static_cast<float>(samples[i]) / 32768.0f) * hannWindow[i];
    }
    fft.execution();
    fftwf_complex* fftwOutputBuffer = fft.getOutputBuffer();
    int binCount = fft.getBinCount();        
    //calculate magnitudes for each fft window and start filling up buffer starting from index 7
    for(int i=0;i<binCount;i++){
       float realPart = fftwOutputBuffer[i][0];
        float imPart = fftwOutputBuffer[i][1];
        float magSq = (realPart * realPart ) + (imPart * imPart);
        magnitudes[i] = magSq;
    }    
}