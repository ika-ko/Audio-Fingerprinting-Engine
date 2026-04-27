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

class Database{
    private:
    sqlite3* db;
    void check_rc(int rc, const std::string& msg) {
        if (rc != SQLITE_OK && rc != SQLITE_DONE && rc != SQLITE_ROW) {
            throw std::runtime_error(msg + ": " + sqlite3_errmsg(db));
        }
    }
    public:
    Database (const std::string& dbPath){
        if(sqlite3_open(dbPath.c_str(), &db) != SQLITE_OK) {
            throw std::runtime_error("Can't open database: " + std::string(sqlite3_errmsg(db)));
        }
       const char* createTables = R"(
            CREATE TABLE IF NOT EXISTS songs (
                songID INTEGER PRIMARY KEY AUTOINCREMENT,
                title TEXT NOT NULL,
                author TEXT
            );
            
            CREATE TABLE IF NOT EXISTS fingerprints (
                hash INTEGER NOT NULL,
                songID INTEGER NOT NULL,
                frameIndex INTEGER NOT NULL,
                FOREIGN KEY (songID) REFERENCES songs(songID)
            );
            
            CREATE INDEX IF NOT EXISTS idx_hash ON fingerprints(hash);
        )";
        char* errMsg;
        if(sqlite3_exec(db, createTables, nullptr, nullptr, &errMsg) != SQLITE_OK) {
            std::string error = errMsg;
            sqlite3_free(errMsg);
            sqlite3_close(db); 
            throw std::runtime_error("SQL error: " + error);
        }
    }

    uint32_t addSong (const std::string& title, const std::string& author){
        const char* sql = "INSERT INTO songs (title,author) values (?,?)";
        sqlite3_stmt* stmt;
        check_rc(sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr),"Prepare addSong Failed");
        check_rc(sqlite3_bind_text(stmt, 1, title.c_str(), -1, SQLITE_TRANSIENT),"Bind Title failed");
        check_rc(sqlite3_bind_text(stmt, 2, author.c_str(), -1, SQLITE_TRANSIENT),"Bind author failed");        
        // Execute
        sqlite3_step(stmt);
        
        // Get the auto-generated songID
        uint32_t songID = sqlite3_last_insert_rowid(db);
        
        // Clean up
        sqlite3_finalize(stmt);
    
        return songID;
    }

    void addFingerprints(uint32_t songID, std::unordered_map<uint32_t, std::vector<uint32_t>>& hashes) { 
    
    const char* sql = "INSERT INTO fingerprints (hash, songID, frameIndex) VALUES (?, ?, ?)";
    sqlite3_stmt* stmt;
    check_rc(sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr),"Prepare add Fingerprints failed");
    sqlite3_exec(db, "BEGIN TRANSACTION", nullptr, nullptr, nullptr);
    sqlite3_bind_int64(stmt, 2, static_cast<sqlite3_int64>(songID));
    for(auto& [hash, frameIndices] : hashes) {  
        check_rc(sqlite3_bind_int64(stmt, 1, static_cast<sqlite3_int64>(hash)),"Bind hash failed");
        for(uint32_t frameIndex : frameIndices) { 
            check_rc(sqlite3_bind_int64(stmt, 3, static_cast<sqlite3_int64>(frameIndex)),"Bind frameIndex failed");
            sqlite3_step(stmt);
            sqlite3_reset(stmt);
        }
    }
    
    
    sqlite3_exec(db, "COMMIT", nullptr, nullptr, nullptr);
    sqlite3_finalize(stmt);
    }
    

    void fillDB(const std::string& title, const std::string& author, const std::string& filePath,std::unordered_map<uint32_t, std::vector<uint32_t>>& hashes){
        uint32_t songID = addSong(title,author);
        addFingerprints(songID,hashes);
    }

    uint32_t matchSongs(std::unordered_map<uint32_t,std::vector<uint32_t>>& hashes){
        std::unordered_map<uint32_t,std::unordered_map<int32_t,int>> voteTable;
        const char* sql = "SELECT songID, frameIndex FROM fingerprints WHERE hash = ?";
        sqlite3_stmt* stmt;
        check_rc(sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr),"Prepare matchSongs failed"); 
           
        for(auto& [hash,sampleIndices] : hashes){
            check_rc(sqlite3_bind_int64(stmt, 1, static_cast<sqlite3_int64>(hash)),"Bind hash failed");
            while (sqlite3_step(stmt) == SQLITE_ROW) {
            uint32_t songID = static_cast<uint32_t>(sqlite3_column_int64(stmt, 0));
            uint32_t absoluteFrameIndex = static_cast<uint32_t>(sqlite3_column_int64(stmt, 1));
                for (uint32_t sIdx : sampleIndices) {
                    int32_t deltaFrameIndex = static_cast<int32_t>(absoluteFrameIndex) - static_cast<int32_t>(sIdx);
                    voteTable[songID][deltaFrameIndex]++;
                }
            }
            sqlite3_reset(stmt);
            sqlite3_clear_bindings(stmt);
        }
        sqlite3_finalize(stmt);
        int bestOffset = 0;
        int bestSongID = -1;
        int bestScore = 0;

        for(auto& [songID, offsetMap] : voteTable){
            for(auto& [offset, count] : offsetMap){
                if(count>bestScore){
                    bestOffset = offset;
                    bestScore=count;
                    bestSongID = songID;
                }
            }
        }
       if(bestScore > 15) return bestSongID;
       else return 0;
    }

    std::string getSong(std::unordered_map<uint32_t, std::vector<uint32_t>>& hashes) {
        uint32_t songID = matchSongs(hashes);
        
        // Check for invalid ID (SQLite rowids usually start at 1)
        if (songID == 0 || songID == static_cast<uint32_t>(-1)) {
            return "No match found.";
        }

        // Fixed: removed extra comma and corrected 'autor' to 'author'
        const char* sql = "SELECT title, author FROM songs WHERE songID = ?;";
        sqlite3_stmt* stmt;

        check_rc(sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr),"Prepare getSong failed");

        check_rc(sqlite3_bind_int64(stmt, 1, static_cast<sqlite3_int64>(songID)),"Bind songID failed");

        std::string result = "Unknown Song";
        
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            // index 0 = title, index 1 = author
            const unsigned char* titleText = sqlite3_column_text(stmt, 0);
            const unsigned char* authorText = sqlite3_column_text(stmt, 1);
            
            if (titleText && authorText) {
                result = std::string(reinterpret_cast<const char*>(titleText)) + " by " + 
                        std::string(reinterpret_cast<const char*>(authorText));
            }
        }

        sqlite3_finalize(stmt);
        return result;
    }
    ~Database() {
         if(db) {
        sqlite3_close(db);
        }
    }
};
// peaks inside the spectrogram, we keep their freqBin index and FrameIndex
struct Peak{
    uint16_t freqBin; 
    uint32_t frameIndex;
};

struct PeakPair{
    uint16_t anchorBin,targetBin;
    uint32_t deltaTime;
};

struct songEntry{
    uint32_t songID;
    uint32_t absoluteFrameIndex;
};

class FftwWrapper{
    private:
    size_t N;
    int binCount;
    float* inp;
    fftwf_complex* outp;
    fftwf_plan plan;
    public:
        FftwWrapper(size_t n) : N(n){
            inp = fftwf_alloc_real(n);
            size_t outputSize = (N / 2) + 1;
            binCount = outputSize;
            outp =fftwf_alloc_complex(outputSize);
            plan = fftwf_plan_dft_r2c_1d(n, inp, outp, FFTW_MEASURE);
        } 
        void execution(){
            fftwf_execute(plan);
        }
        float* getInputBuffer() { return inp; }
        fftwf_complex* getOutputBuffer() { return outp; }
        int getBinCount(){return binCount;}
    ~FftwWrapper() {
        if (plan) fftwf_destroy_plan(plan);
        if (inp) fftwf_free(inp);
        if (outp) fftwf_free(outp);
    }

    FftwWrapper(const FftwWrapper&) = delete;
    FftwWrapper& operator=(const FftwWrapper&) = delete;
};

std::vector<float> precomputeHann(int windowSize) {
    if (windowSize <= 1) return {1.0f};
    
    std::vector<float> output(windowSize);
    const double factor = 2.0 *M_PI / (windowSize - 1);

    for (int i = 0; i < windowSize; ++i) {
        output[i] = static_cast<float>(0.5 * (1.0 - std::cos(factor * i)));
    }
    return output;
}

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

bool convertToWav(std::string inputFile, std::string outputFile, int sampleRate=11025,int channels=1, std::string sampleFormat="s16"){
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

uint32_t generateHash(PeakPair& ppair){
    uint32_t output = 0;
    output |= (ppair.anchorBin&0x3FF)<<22;
    output |= (ppair.targetBin&0x3FF)<<12;
    output |= (ppair.deltaTime&0xFFF);
    return output;
}
std::unordered_map<uint32_t,std::vector<uint32_t>> createHashes(std::vector<Peak>& constellationMap,int targetZone){
    int size = constellationMap.size();
    std::unordered_map<uint32_t,std::vector<uint32_t>> output;
    PeakPair ppair;
    Peak anchor,target;
    for(int i=0;i<size;i++){
        anchor = constellationMap[i];
        for(int j =1;j<=targetZone && j+i<size;j++){
            target = constellationMap[i+j];
            uint32_t dt = target.frameIndex - anchor.frameIndex;
            if(dt==0) continue;
            if(dt >= 4096) break;
            if(anchor.freqBin==target.freqBin) continue;
            ppair.anchorBin = anchor.freqBin;
            ppair.targetBin = target.freqBin;
            ppair.deltaTime = dt;
            uint32_t hash = generateHash(ppair);
            output[hash].push_back(anchor.frameIndex);
        }
    }
    return output;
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
