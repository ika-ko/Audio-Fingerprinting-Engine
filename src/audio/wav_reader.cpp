#pragma once
#include "../../include/shazam/audio/wav_reader.hpp"
#include <filesystem>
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