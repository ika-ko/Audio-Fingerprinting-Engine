#pragma once
#include <iostream>
#include <string>
#include <vector>
#include <fstream>
class WavReader{
    private:
    uint16_t bitsPerSample;
    uint32_t subChunk2Size;
    uint16_t channel;
    int cursor;
    std::ifstream file;
    bool parseHeader();
    void validate();
    void parseFmtChunk();
    void parseDataHeader();
    public:
    WavReader(const std::string& filename);
    bool convertToWav(std::string inputFile, std::string outputFile, int sampleRate=11025,int channels=1, std::string sampleFormat="s16");
    bool readWindow(std::vector<int16_t>& output);
};