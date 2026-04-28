#include <iostream>
#include <chrono>
#include <vector>
#include <cmath>
#include <filesystem>
#include "third_party/fftw/fftw3.h"
#include <cmath>
#include <complex>
#include <unordered_map>
#include "third_party/sqlite/sqlite3.h"
#include <fstream>
#define DR_WAV_IMPLEMENTATION
#include "third_party/dr_wav.h"
#ifndef M_PI
    #define M_PI 3.14159265358979323846
#endif
std::vector<Peak> parseForPeaks(std::string filename){
    std::ifstream file(filename, std::ios::binary);
    if(!file){
       throw std::runtime_error("Couldn't open file");
    }

    char chunkId[4];
    file.read(chunkId,4);
    if(std::string(chunkId, 4)!="RIFF"){
        throw std::runtime_error("Input File is not of format RIFF");
    }
    std::cout<<std::string(chunkId,4)<<"\n";

    uint32_t  chunkSize;
    file.read(reinterpret_cast<char*>(&chunkSize),4);
    std::cout<<"chunksize : "<<chunkSize<<"\n";

    char fileFormat[4];
    file.read(fileFormat,4);
    if(std::string(fileFormat,4)!="WAVE"){
        throw std::runtime_error("This file iss not of format WAVE");
    }
    std::cout<<std::string(fileFormat,4)<<"\n";

    char subChunk1Id[4];
    uint32_t subChunk1Size;
    while(true) {
        file.read(subChunk1Id, 4);
        file.read(reinterpret_cast<char*>(&subChunk1Size), 4);

        std::string id(subChunk1Id,4);
        if(id == "fmt ") break;     
        else {
            file.seekg(subChunk1Size, std::ios::cur); 
        }
    }
    std::cout<<"sub chunk 1 : "<<std::string(subChunk1Id,4)<<"\n";
    std::cout<<"sub chunk 1 size : "<<subChunk1Size<<"\n";
   
    uint16_t audioFormat;
    file.read(reinterpret_cast<char*>(&audioFormat),2);
    std::cout<<"audioFormat : ";
    std::cout<<(audioFormat==1? "PCM" : "different value")<<"\n";

    uint16_t channel;
    file.read(reinterpret_cast<char*>(&channel),2);
    std::cout<<"channel : "<<(channel==1? "mono" : "stereo" )<<"\n";

    uint32_t sampleRate;
    file.read(reinterpret_cast<char*>(&sampleRate),4);
    std::cout<<"sampleRate : "<<sampleRate<<"\n";

    uint32_t byteRate;
    file.read(reinterpret_cast<char*>(&byteRate),4);
    std::cout<<"byteRate : "<<byteRate<<"\n";
    
    uint16_t blockAlign;
    file.read(reinterpret_cast<char*>(&blockAlign),2);
    std::cout<<"blockAlign : "<<blockAlign<<"\n";
    
    uint16_t bitsPerSample;
    file.read(reinterpret_cast<char*>(&bitsPerSample),2);
    std::cout<<"bitsPerSample : "<<bitsPerSample<<"\n";

    if((audioFormat!=1 || bitsPerSample != 16)){
        throw std::runtime_error("Only PCM 16 bit  audios are supported");
    }

    uint32_t extraFmtBytes=subChunk1Size-sizeof(audioFormat)-sizeof(channel)-sizeof(sampleRate)-sizeof(byteRate)-sizeof(blockAlign)-sizeof(bitsPerSample);
    file.seekg(extraFmtBytes, std::ios::cur); 
    std::cout<<"Extra fmt bytes : "<<extraFmtBytes<<"\n";
    
    char subChunk2Id[4];
    uint32_t subChunk2Size;

    
    while(true) {
        file.read(subChunk2Id, 4);
        file.read(reinterpret_cast<char*>(&subChunk2Size), 4);

        std::string id(subChunk2Id,4);
        if(id == "data") break;     
        else {
            file.seekg(subChunk2Size, std::ios::cur); 
        }
    }
    std::cout<<"sub chunk 2 : "<<std::string(subChunk2Id,4)<<"\n";
    std::cout<<"sub chunk 2 size : "<<subChunk2Size<<"\n";
 
    

    
    int windowSize = 2048;
    int framesPerWindow = windowSize * channel;
    
    int bytesPerSample = bitsPerSample / 8;
    int bytesPerWindow = bytesPerSample * framesPerWindow;
   
    std::vector<int16_t> output(framesPerWindow);
    //running pointer inside audiofile to read window sized chunks at a time
    int cursor = 0;

    //circle buffer to cycle through 3 fft windows at a time
    const int fftWindowSize = windowSize/2 + 1;
    std::vector< std::vector<float>> buffer(3, std::vector<float>(fftWindowSize,0));

    //fft window number inside the buffer to monitor the cycle
    //starting at 1 to ensure we dont skip first 1 frames
    
    int writeIndex = 1;

    //allows us to start peakfinding after first 8 frames are set inside the buffer
    bool isFull = false;

    //frameCounter for frameIndex
    uint32_t frame=0;
    //peak vector
    std::vector<Peak> constellationMap;

    //call fftwWrapper constructor
    FftwWrapper fft(windowSize);

    //input buffer pointer where we write raw samples 
    float* fftwInputBuffer = fft.getInputBuffer();

    //precomputed hannWindow values to reduce spectral leakage
    std::vector<float> hannWindow = precomputeHann(windowSize);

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
    std::vector<int> binIndices(bandCount);
    //start reading the wav file data chunk
    while(cursor < subChunk2Size){
        bool endOfFile = false;
        if(cursor+bytesPerWindow>subChunk2Size){
            std::cout<<subChunk2Size-cursor<<"\n";
            std::fill(output.begin(),output.end(),0);
            file.read(reinterpret_cast<char*>(output.data()),subChunk2Size-cursor);
            endOfFile=true;
        }else{
            file.read(reinterpret_cast<char*>(output.data()),bytesPerWindow);
        }

        //apply hann window to raw samples vector
        for(int i =0;i<windowSize;i++){
            fftwInputBuffer[i] = (static_cast<float>(output[i]) / 32768.0f) * hannWindow[i];
        }
        
        //excecute actual fft function 
        fft.execution();
        fftwf_complex* fftwOutputBuffer = fft.getOutputBuffer();
        int binCount = fft.getBinCount();

        //calculate magnitudes for each fft window and start filling up buffer starting from index 7
        for(int i=0;i<binCount;i++){
            float realPart = fftwOutputBuffer[i][0];
            float imPart = fftwOutputBuffer[i][1];
            float magSq = (realPart * realPart ) + (imPart * imPart);
            buffer[writeIndex][i] = magSq;
        }
        //triggers when writeIndex first reaches 15, meaning the first 8 fft frames are in buffer 
        if(isFull){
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
                frame++;
            }   
        
            //increases after writing magnitudes into buffer every time 
            writeIndex +=1;
            if(writeIndex >= 3) isFull = true;
            writeIndex %=3;
            //goes back 1024 samples to ensure 50% overlap in fft windows
            if(!endOfFile){
            file.seekg(-bytesPerWindow/2,std::ios::cur);
            cursor+=bytesPerWindow/2;
            }else{
                break;
            }
        }
        return constellationMap;
    }  


int main(int argc, char* argv[]) {
    if(argc<3){
        std::cerr << "Usage: \n"
                  << "  Index: ./main.exe --index \"path/to/audio.mp4\" \"Title\" \"Author\" \n"
                  << "  Match: ./main.exe --match \"path/to/audio.mp4\" \n";
        return 1;
    }
        std::string  inputFile = argv[2];
        std::string  outputFile = inputFile+".wav";
    try{
        std::string dbPath = "./data/shazam.db";
        Database db(dbPath);
       
        std::string flag = argv[1];
        if(flag=="--index"){
            std::cout<<"Entering Indexing Mode"<<"\n";
            if(argc<5){
                std::cerr  << "Error: Librarian mode requires Title, Author, and File Path." << std::endl;
                std::cerr <<"Usage: Index: ./main.exe --index \"path/to/audio.mp4\" \"Title\" \"Author\" \n";
                return 1;
            }
            if(convertToWav(inputFile,outputFile)){
                std::cerr<<"Wav conversion Successful!"<<"\n";
            }else {
                std::cerr<<"Wav conversion Failed!"<<"\n";
            }
            std::vector<Peak> constell = parseForPeaks(outputFile);
            std::unordered_map<uint32_t,std::vector<uint32_t>> hashes = createHashes(constell,5);
            std::string title = argv[3];
            std::string author = argv[4];
            uint32_t songID = db.addSong(title,author);
            db.addFingerprints(songID,hashes);
        }
        else if(flag=="--match"){
            std::cout<<"Entering Matching Mode\n";
            if(convertToWav(inputFile,outputFile)){
                std::cerr<<"Wav conversion Successful!"<<"\n";
            }else {
                std::cerr<<"Wav conversion Failed!"<<"\n";
            }
            std::vector<Peak> constell = parseForPeaks(outputFile);
            std::unordered_map<uint32_t,std::vector<uint32_t>> hashes = createHashes(constell,5);
            std::string song = db.getSong(hashes);
            std::cout<<song<<"\n";
        }
           // std::remove(inputFile.c_str());
            std::remove(outputFile.c_str());


    }catch(const std::exception& e){
        if (std::filesystem::exists(outputFile)) std::filesystem::remove(outputFile);
    //  if (std::filesystem::exists(inputFile)) std::filesystem::remove(inputFile);
        std::cerr<<"Error"<< e.what()<<"\n";
    }
    return 0;
}








/*
void executeFunction(){
    std::string inputFile = "C:\\Coding\\c++\\Shazam\\songs\\ztest.mp3";
    std::string outputFile = "C:\\Coding\\c++\\Shazam\\songs\\test.wav";
    auto start = std::chrono::high_resolution_clock::now();
    if(convertToWav(inputFile,outputFile)){
        std::cout<<"Wav conversion Successful!"<<"\n";
    }else {
        std::cout<<"Wav conversion Failed!"<<"\n";
        
    }
    auto end = std::chrono::high_resolution_clock::now();

    std::chrono::duration<double> elapsed = end - start;
    std::cout << "Conversion took " << elapsed.count() << " seconds.\n";
   // system("ffmpeg -i C:\\Coding\\c++\\Shazam\\songs\\Lezginka.wav");
    std::vector<Peak> constell = parseForPeaks(outputFile);
    std::unordered_map<uint32_t,std::vector<uint32_t>> hashes = createHashes(constell,5);
     std::string argument = argv[1];
    if(argument == "--index"){
        std::cout<<"Starting Librarian mode \n";
        uint32_t songID = db.addSong(title,author,path);
        db.addFingerprints(songID,hashes);
    }
    if(argument == "--match"){
        std::cout<<"Starting Matching mode \n";
        std::string song = db.getSong(hashes);
        std::cout<<song<<"\n";
    }
}
     */
