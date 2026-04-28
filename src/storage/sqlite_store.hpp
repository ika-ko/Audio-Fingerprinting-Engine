#pragma once
#include "../../third_party/sqlite/sqlite3.h"
#include <string>
#include <cstdint>
#include <unordered_map>
#include <vector>
#include <stdexcept>
class Database{
    private:
    sqlite3* db;
    void check_rc(int rc, const std::string& msg);
    public:
    Database (const std::string& dbPath);
    uint32_t addSong (const std::string& title, const std::string& author);
    void addFingerprints(uint32_t songID, std::unordered_map<uint32_t, std::vector<uint32_t>>& hashes);
    void fillDB(const std::string& title, const std::string& author, const std::string& filePath,std::unordered_map<uint32_t, std::vector<uint32_t>>& hashes);
    uint32_t matchSongs(std::unordered_map<uint32_t,std::vector<uint32_t>>& hashes);
    std::string getSong(std::unordered_map<uint32_t, std::vector<uint32_t>>& hashes);
    ~Database();
};