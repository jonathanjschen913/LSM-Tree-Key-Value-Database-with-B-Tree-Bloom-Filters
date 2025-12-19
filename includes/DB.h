#ifndef DB_H
#define DB_H

#include <chrono>
#include <unordered_set>
#include <queue>
#include "global.h"
#include "MemTable.h"
#include "SST.h"
#include "PageTable.h"
/*
SSTLevel: Represents a level in the LSM-tree structure, containing multiple SST files.
*/
 struct SSTLevel {
    std::vector<SST> files;
    size_t levelNumber; 
    size_t currentSize; // in bytes
    size_t maxFileSize; // in bytes
};

/*
LevelScanContext: Manages scanning context for a single SST level in LSM scan algorithm.
Each level maintains its own buffer with size BUFFER_SIZE/16 for efficient multi-level scanning.
Uses streaming approach with lastProcessedKey to avoid storing all level data in memory.
*/
struct LevelScanContext {
    std::vector<std::pair<uint64_t, uint64_t>> buffer;
    size_t bufferIndex = 0;
    size_t currentSSTIndex = 0;
    bool hasMoreData = true;
    uint64_t lastProcessedKey = 0; // Streaming approach: track the largest key processed so far
    bool isFirstFill = true;
    LevelScanContext() {
        const size_t BUFFER_RECORDS = BUFFER_SIZE / 16; // 4096 / 16 = 256 records per buffer
        buffer.reserve(BUFFER_RECORDS);
    }
};   

/*
DB: Main database class for LSM-tree-like key-value store.
Handles in-memory storage (memTable), persistent storage (SST), and basic DB operations.
*/
class DB {
private:
    AVLTree memTable;         // In-memory AVL tree for fast access
    // std::vector<SST> sstList;                  // Persistent storage (stub for now)
    std::string DBName;       // Name of the database (used for file paths)
    bool useBTree = true;     // Configuration flag for B-tree usage
    size_t SSTMaxLevels; // Max levels for SST
    BufferPool bufferPool;    // Buffer pool for caching pages in memory
    // Bloom filter configuration
    size_t bloomBitsPerKey = 8;  // Default 8 bits per key
    bool bloomEnabled = true;      // Bloom filters enabled by default
 
public:
    // Constructor: Initialize DB with a name
    DB(std::string databaseName, int MEM_CAPACITY);
    int getBufferPoolSize() { return bufferPool.getSize(); }
    BufferPool* getBufferPool() { return &bufferPool; }
    std::vector<SSTLevel> sstLevels; // Levels of SST files for LSM-tree structure

    // Insert or update a key-value pair
    void put(uint64_t key, uint64_t value);
    // Retrieve value for a key; throws if not found
    uint64_t get(uint64_t key);
    // Open or restore the database from disk
    void open(std::string dbName);
    // Return all key-value pairs in [start, end]
    std::vector<std::pair<uint64_t, uint64_t>> scan(uint64_t start, uint64_t end);
    // Persist memTable to disk and free memory
    void close();
    // Delete a key from the database
    void remove(uint64_t key);
   
    // LSM scan helper methods
    bool fillLevelBuffer(LevelScanContext& context, size_t level, uint64_t start, uint64_t end);
    bool refillLevelBuffer(LevelScanContext& context, size_t level, uint64_t start, uint64_t end);
 
    // Save the current memTable to disk in simple key-value format.
    void saveMemTableToDisk(const std::string& filename);
    // Repopulate memTable from file (future use)
    void populateMemTable(std::string dbName);

    // Helper: Write memTable to a binary file (key-value pairs)
    void writeMemTableToSSTFile(const std::string& filename);
    void writeMemTableToSSTFile(const std::string& filename, bool buildBTree);
    
    // Helper methods for scan operation
    bool fillInputBufferFromSST(int fd, std::vector<std::pair<uint64_t, uint64_t>>& buffer, 
                               size_t maxRecords, size_t& filePosition, size_t totalRecords, size_t dataStart);

    
    void flushOutputBuffer(std::ofstream& outFile,
                          const std::vector<std::pair<uint64_t, uint64_t>>& outputBuffer,
                          std::vector<BlockMetadata>& metadataList,
                          size_t& currentOffset, size_t recordSize);
    
    // Configuration methods
    void setBTreeMode(bool enabled) { useBTree = enabled; }
    bool getBTreeMode() const { return useBTree; }
    
    // Bloom filter configuration
    void setBloomBitsPerKey(size_t bits) { bloomBitsPerKey = bits; }
    size_t getBloomBitsPerKey() const { return bloomBitsPerKey; }
    void setBloomEnabled(bool enabled) { bloomEnabled = enabled; }
    bool getBloomEnabled() const { return bloomEnabled; }

    // Print memTable in-order (for debugging)
    void inorderPrint() { memTable.inorderPrint(); }

    // Get current memTable size
    int getMemSize() {
        return memTable.getMemSize();
    };

    // Get memTable pointer (for testing or advanced use)
    AVLTree* getMemTable() { return &memTable; }

    // Helper function for setting max sst levels for performance testing
    void setSSTMaxLevels(size_t maxLevels) {
        SSTMaxLevels = maxLevels;
    }

    // Generate unique SST file name for a given level
    std::string generateFileName(int level);

    // Preinitialize and load existing SST files from disk
    void loadExistingSSTFiles();

    // SST Compaction Methods
    void mergeSSTs(const std::string& sst1, const std::string& sst2, const std::string& outputSST);
    void compactIfNeeded(size_t level);
    void removeOldestSSTFile(size_t level);
    size_t getRecordSize(const SST& sst);
    bool mergeAndCompact(size_t level); // Recursive compaction helper functions
    void recalculateLevelSize(size_t level);  // Recompute level size after compaction
    std::pair<uint64_t, uint64_t> selectNextRecord(
        const std::vector<std::pair<uint64_t, uint64_t>>& buffer1,
        const std::vector<std::pair<uint64_t, uint64_t>>& buffer2,
        size_t& buffer1Idx, size_t& buffer2Idx);
    void writeSSTMetadataAndFooter(std::ofstream& outFile,
                                  const std::vector<BlockMetadata>& metadataList,
                                  uint64_t dataBlockEndOffset,
                                  uint64_t globalMinKey, uint64_t globalMaxKey,
                                  const std::vector<uint64_t>& liveKeys = {});
    
    // Helper Debug method: Create an SST file from given key-value data helper
    static void createSSTFile(const std::string& filename, const std::vector<std::pair<uint64_t, uint64_t>>& data, bool buildBTree=true);

   
    // Deprecated ⛔️ - Bitstring scan methods experimentation in step 1
    std::vector<std::pair<uint64_t, uint64_t>> bitstringScan(uint64_t start, uint64_t end); // Return all key-value pairs in [start, end] using bitstring approach
    void setBitAndValue(std::vector<uint8_t> &bitstring, size_t keyIndex, uint64_t value);
    bool getBitAndValue(const std::vector<uint8_t> &bitstring, size_t keyIndex, uint64_t &value);
    void scanSST(const std::string& SSTFileName, uint64_t start, uint64_t end, std::vector<uint8_t>& bitstring);


};
#endif // DB_H
