#include <iostream>
#include "include/shazam/audio/wav_reader.hpp"
#include "include/shazam/fingerprint/hasher.hpp"
#include "include/shazam/fingerprint/peakExtractor.hpp"
#include "include/shazam/fingerprint/spectrogram.hpp"
#include "include/shazam/storage/sqlite_store.hpp"
#include <filesystem>
#include <string>
#include <vector>

const int windowSize = 2048;
const int fftWindowSize = windowSize/2+1;

bool convertToWav(const std::string inputFile,const std::string outputFile, int sampleRate=11025,int channels=1, std::string sampleFormat="s16"){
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

std::unordered_map<uint32_t,std::vector<uint32_t>> processAudio(const std::string& inputFile){
    std::string  outputFile = inputFile+".wav";
    try{
    std::vector<Peak> constellationMap;
    {
            bool conversion = convertToWav(inputFile, outputFile);
            
            if (!conversion) throw std::runtime_error("Couldnt convert to wav");
            
            WavReader file(outputFile);
            
            Spectrogram spectr(windowSize);
            
            PeakExtractor peakextr(fftWindowSize);
            
            std::vector<int16_t> samples(windowSize, 0);
            std::vector<float> magnitudes(fftWindowSize, 0);
        while (file.readWindow(samples)) {
        spectr.computeSpectrogram(samples, magnitudes);
        peakextr.feedBuffer(magnitudes);
        }
        constellationMap = peakextr.finalize();
    }
    std::unordered_map<uint32_t,std::vector<uint32_t>> output;
    output = createHashes(constellationMap,5);
    std::filesystem::remove(outputFile);
    return output;
    }
    catch(const std::exception& e){
        if (std::filesystem::exists(outputFile)) std::filesystem::remove(outputFile);
        throw;
    }
}

void runIndex(const std::string& inputFile,const std::string& title,const std::string& author,Database& db){
    std::cout<<"Entering Indexing Mode"<<"\n";
    std::unordered_map<uint32_t,std::vector<uint32_t>> hashes = processAudio(inputFile);
    uint32_t songID = db.addSong(title,author);
    db.addFingerprints(songID,hashes);
}
void runMatch(const std::string& inputFile,Database& db){
    std::cout<<"Entering Matching Mode\n";
    std::unordered_map<uint32_t,std::vector<uint32_t>> hashes = processAudio(inputFile);
    std::string song = db.getSong(hashes);
    std::cout<<song<<"\n";
}

int main(int argc,char* argv[]){
    if(argc<3){
    std::cerr << "Usage: \n"
                << "  Index: ./main.exe --index \"path/to/audio.mp4\" \"Title\" \"Author\" \n"
                << "  Match: ./main.exe --match \"path/to/audio.mp4\" \n";
    return 1;
    }
    std::string  inputFile = argv[2];
    try{
        std::string dbPath = "./data/shazam.db";
        Database db(dbPath);
       
        std::string flag = argv[1];
        if(flag=="--index"){
            if(argc<5){
                std::cerr  << "Error: Librarian mode requires Title, Author, and File Path." << std::endl;
                std::cerr <<"Usage: Index: ./main.exe --index \"path/to/audio.mp4\" \"Title\" \"Author\" \n";
                return 1;
            }
            std::string title = argv[3];
            std::string author = argv[4];
            runIndex(inputFile,title,author,db);
            std::cout<<"indexing Successful";
        }
        else if(flag=="--match"){
            runMatch(inputFile,db);
            std::cout<<"Matching Successful";
        }
    }catch(const std::exception& e){
        std::cerr<<"Error"<< e.what();
    }
    return 0;
}

/*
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
*/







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
