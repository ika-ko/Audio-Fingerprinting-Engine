#include "../../include/shazam/audio/wav_reader.hpp"
#include <filesystem>
#include <string>
#include <vector>
#include <fstream>
bool WavReader::parseHeader(){
    char chunkID[4];
    file.read(chunkID,4);
    if(std::string(chunkID, 4)!="RIFF"){
        throw std::runtime_error("Input File is not of format RIFF");
    }
    uint32_t  chunkSize;
    file.read(reinterpret_cast<char*>(&chunkSize),4);
    std::cout<<"chunksize : "<<chunkSize<<"\n";
    char fileFormat[4];
    file.read(fileFormat,4);
    if(std::string(fileFormat,4)!="WAVE"){
        throw std::runtime_error("This file iss not of format WAVE");
    }
    return true;
}
void WavReader::parseFmtChunk(){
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
   
    uint16_t audioFormat;
    file.read(reinterpret_cast<char*>(&audioFormat),2);

    uint16_t channel;
    file.read(reinterpret_cast<char*>(&channel),2);
    if(channel!=1){
        throw std::runtime_error("Stereo Channels are not yet supported");
    }
    this->channel = channel;
    uint32_t sampleRate;
    file.read(reinterpret_cast<char*>(&sampleRate),4);

    uint32_t byteRate;
    file.read(reinterpret_cast<char*>(&byteRate),4);
    
    uint16_t blockAlign;
    file.read(reinterpret_cast<char*>(&blockAlign),2);
    
    uint16_t bitsPerSample;
    file.read(reinterpret_cast<char*>(&bitsPerSample),2);
    this->bitsPerSample = bitsPerSample;
    // ───── Validate format ──────────────────────────────────────────────
    if((audioFormat!=1 || bitsPerSample != 16)){
        throw std::runtime_error("Only PCM 16 bit  audios are supported");
    }
    // ───── Skip extra fmt bytes (for non-standard WAV variants) ─────────
    uint32_t extraFmtBytes=subChunk1Size-sizeof(audioFormat)-sizeof(channel)-sizeof(sampleRate)-sizeof(byteRate)-sizeof(blockAlign)-sizeof(bitsPerSample);
    file.seekg(extraFmtBytes, std::ios::cur); 
}
void WavReader::parseDataHeader(){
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
    this->subChunk2Size = subChunk2Size;
}
WavReader::WavReader(const std::string& filename):file(filename){
    if(!file){
        throw std::runtime_error("Couldnt open WAV file");
    }
    parseHeader();
    parseFmtChunk();
    parseDataHeader();
    cursor = 0;
}
bool WavReader::convertToWav(std::string inputFile, std::string outputFile, int sampleRate=11025,int channels=1, std::string sampleFormat="s16"){
    if(!std::filesystem::exists(inputFile)){
        std::cerr << "Error: Input file does not exist: " << inputFile << std::endl;
        return false;
    }
    std::string ffmpegCmd = "ffmpeg -loglevel error -nostdin -i \"" + inputFile + 
                            "\" -vn -f WAV -ar " + std::to_string(sampleRate) + 
                            " -ac " + std::to_string(channels) + 
                            " -sample_fmt " + sampleFormat + 
                            " \"" + outputFile + "\" -y";
    int ffmpegErrorCode = system(ffmpegCmd.c_str());
    if(ffmpegErrorCode != 0){
        std::cerr<< "Error: ffmpeg conversion failed with code : "<<ffmpegErrorCode<<std::endl;
        return false;
    }
    if(!std::filesystem::exists(outputFile)){
        std::cerr << "Error: Output file does not exist: " << outputFile << std::endl;
        return false;   
    }
    return true;
}
bool WavReader::readWindow(std::vector<int16_t>& output) {
    if (cursor >= subChunk2Size) return false;  
    int bytesPerSample = bitsPerSample / 8;
    int bytesPerWindow = bytesPerSample * output.size();

    bool endOfFile = false;
    if (cursor + bytesPerWindow > subChunk2Size) {
        std::fill(output.begin(), output.end(), 0);
        file.read(reinterpret_cast<char*>(output.data()), subChunk2Size - cursor);
        endOfFile = true;
    } else {
        file.read(reinterpret_cast<char*>(output.data()), bytesPerWindow);
    }
    
    if (!endOfFile) {
        file.seekg(-bytesPerWindow / 2, std::ios::cur);
        cursor += bytesPerWindow / 2;
    } else {
        cursor = subChunk2Size;
    }
    return true;
}
