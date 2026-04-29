#include "../../include/shazam/fingerprint/peakExtractor.hpp"
#include "../../include/shazam/types.hpp"
const int bandCount=6;
const int bands[] = {20, 40, 80, 160, 320, 640, 1015};
const float multipliers[6] = {
    2.0f, // Band 1 (Bass): Very strict to avoid drum noise
    1.8f, // Band 2 (Low-Mid)
    1.5f, // Band 3 (Mid)
    1.4f, // Band 4 (High-Mid)
    1.3f, // Band 5 (Treble)
    1.2f  // Band 6 (High Treble): Lenient to capture faint sparkle
};

PeakExtractor::PeakExtractor(int fftWindowSize): buffer(3, std::vector<float>(fftWindowSize,0)){
    writeIndex = 1;
    isFull = false;
    frame = 0;
}
void PeakExtractor::feedBuffer(std::vector<float>& magnitudes){
    for(size_t i =0 ;i < magnitudes.size();i++){
        buffer[writeIndex][i] = magnitudes[i];
    }
    if(isFull){
        detectPeaks();
        frame++;
    }
    writeIndex++;
    if (writeIndex >= 3) isFull = true;
    writeIndex %= 3;
}
void PeakExtractor::detectPeaks(){
    
            //center of the 3x3 buffer grid
            int centerIndex = (writeIndex + 1)%3; 
            //i is bin number we ignore first 10 and last 10 bins very low/high bins 
            // starts at bin number 11 and ends at 1007
            //we keep 1 peak from each of the 6 logarithmic bands(excluding first/last 10 bins) which are as follows
            // Band	    Freq 	      Start 	End	    Description
            // Band 1	108 — 215	    10	    20	    Deep Bass / Kick Drums
            // Band 2	216 — 430	    20	    40	    Bass Guitar / Low Vocals
            // Band 3	431 — 861	    40	    80	    Midrange / Snare / Guitar
            // Band 4	862 — 1722	    80	    160	    High Mids / Vocals / Keys
            // Band 5	1723 — 5512	    160	    512	    Treble / High Overtones
            // Band 6	5513 — 10932	512	    1015	Sparkle / Cymbals / Sibilance
            for(int i =0;i<bandCount;i++){
                int startBin = bands[i];
                int endBin = bands[i+1];

                int maxBinForBand = -1;
                float maxMagForBand = -1.0f;
                float totalBandMagnitude =0;
                // Inner loop: scan only the bins within this specific band
                for (int b = startBin; b < endBin; b++) {
                    float currentMag = buffer[centerIndex][b];
                    totalBandMagnitude += currentMag; 
                    if (currentMag > maxMagForBand) {
                        maxMagForBand = currentMag;
                        maxBinForBand = b;
                    }
                }
            float threshold = totalBandMagnitude/(endBin-startBin) * multipliers[i];
            
                if(maxBinForBand != -1 &&buffer[centerIndex][maxBinForBand]>threshold&& maxMagForBand > 0.1f){
                    float curr = buffer[(centerIndex)][maxBinForBand];
                    float next = buffer[(centerIndex+1)%3][maxBinForBand];
                    float prev = buffer[(centerIndex+2)%3][maxBinForBand];
                    
                    if(curr>next&&curr>prev){
                        Peak p;
                        p.freqBin = maxBinForBand;
                        p.frameIndex = frame;
                        constellationMap.push_back(p);
                    }
                }
            }           
}
std::vector<Peak> PeakExtractor::finalize() {
    return std::move(constellationMap);
}