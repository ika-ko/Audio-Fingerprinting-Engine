#include "../../third_party/sqlite/sqlite3.h"
#include "../../include/shazam/storage/sqlite_store.hpp"
#include <string>
#include <cstdint>
#include <unordered_map>
#include <vector>
#include <stdexcept>
void Database::check_rc(int rc, const std::string& msg) {
    if (rc != SQLITE_OK && rc != SQLITE_DONE && rc != SQLITE_ROW) {
        throw std::runtime_error(msg + ": " + sqlite3_errmsg(db));
    }
}
Database::Database (const std::string& dbPath){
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

    uint32_t Database::addSong (const std::string& title, const std::string& author){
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

    void Database::addFingerprints(uint32_t songID, std::unordered_map<uint32_t, std::vector<uint32_t>>& hashes) { 
    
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
    

    void Database::fillDB(const std::string& title, const std::string& author,std::unordered_map<uint32_t, std::vector<uint32_t>>& hashes){
        uint32_t songID = addSong(title,author);
        addFingerprints(songID,hashes);
    }

    uint32_t Database::matchSongs(std::unordered_map<uint32_t,std::vector<uint32_t>>& hashes){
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
      //  int bestOffset = 0;
        uint32_t bestSongID = -1;
        int bestScore = 0;

        for(auto& [songID, offsetMap] : voteTable){
            for(auto& [offset, count] : offsetMap){
                if(count>bestScore){
                  //  bestOffset = offset;
                    bestScore=count;
                    bestSongID = songID;
                }
            }
        }
       if(bestScore > 15) return bestSongID;
       else return 0;
    }

    std::string Database::getSong(std::unordered_map<uint32_t, std::vector<uint32_t>>& hashes) {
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
    Database::~Database() {
         if(db) {
        sqlite3_close(db);
        }
    }