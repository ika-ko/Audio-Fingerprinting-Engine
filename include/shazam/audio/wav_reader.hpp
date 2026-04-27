#pragma once
#include <iostream>
#include <string>
#include <fstream>
class WavReader{
    std::ifstream file;
    public:
    WavReader();
    bool convertToWav(std::string inputFile, std::string outputFile, int sampleRate=11025,int channels=1, std::string sampleFormat="s16");
    bool readWindow();
};