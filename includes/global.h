#ifndef GLOBAL_H
#define GLOBAL_H
#include <array>
#include <map>
#include <list>
#include <optional>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <utility>
#include <vector>
#include <set>
#include <tuple>
#include <string>
#include <cstring>
#include <sys/types.h> 
#include <sys/stat.h> 
#include <fcntl.h>   
#include <unistd.h>  
#include <unistd.h>
#include <cmath>   
#include <stdexcept>   
#include "MurmurHash.h"

constexpr size_t BUFFER_SIZE = 4096; // buffer size for reading from SST files
constexpr uint64_t INVALIDVALUE = UINT64_MAX; // Mark tombstone (deleted key)
using keyTuple = std::tuple<std::string, uint64_t, uint64_t, uint64_t>; // file name, offset, min_key, max_key
using metadataTuple = std::tuple<std::string, uint64_t, uint64_t, uint64_t, uint64_t>; // file name, offset, min_key, max_key

/*
B-tree node structure for SST files
*/
struct BTreeNode {
    bool isLeaf;                           // True if leaf node
    uint64_t numKeys;                      // Number of keys in node
    std::vector<uint64_t> keys;            // Routing keys
    std::vector<uint64_t> childOffsets;    // File offsets to child nodes
    uint64_t nextLeafOffset;               // For leaf nodes only (optional)
};

/*
SSTFooter: Structure to hold SST file footer information
*/
struct SSTFooter {
    uint64_t numDataPages; // represent number of data pages = number of metadata blocks we need to read
    uint64_t metadataStartOffset;  // byte offset where metadata begins
    uint64_t globalMinKey;  // reserved for future use
    uint64_t globalMaxKey;  // reserved for future use
    // B-tree fields:
    uint64_t rootOffset;                   // Offset to B-tree root node
    uint64_t btreeHeight;                  // Height of B-tree
    uint64_t dataOffset;                   // Offset where data blocks end
    bool hasBTree;                         // Flag indicating B-tree presence
    // Bloom filter fields:
    uint64_t bloomOffset;                  // Offset where Bloom filter bitmap begins
    uint64_t bloomBitCount;                // Total bits in Bloom filter (m)
    uint32_t bloomHashCount;               // Number of hash functions (k)
    uint32_t bloomByteLength;              // Actual bytes written (padded to 4KB)
    bool hasBloom;                         // Flag indicating Bloom filter presence
    
    // Constructor to initialize all fields
    SSTFooter() : numDataPages(0), metadataStartOffset(0), globalMinKey(0), globalMaxKey(0),
                  rootOffset(0), btreeHeight(0), dataOffset(0), hasBTree(false),
                  bloomOffset(0), bloomBitCount(0), bloomHashCount(0), bloomByteLength(0), hasBloom(false) {}
};

/*
Structure to hold metadata for each block in the SST
Each block is 4KB (256 records, 1 page size), and metadata size is 32 bytes
*/
struct BlockMetadata {
        uint64_t offset;     // Actual byte offset of the block in the SST file
        uint64_t numRecords; // Records in this block
        uint64_t minKey;     // Smallest key in block
        uint64_t maxKey;     // Largest key in block  
}; 

/*
Bloom Filter class for membership testing with configurable false positive rate.
Uses double hashing with MurmurHash3 to minimize hash function overhead.
*/
class BloomFilter {
private:
    std::vector<uint8_t> bitmap;  // Bit array stored as bytes
    uint64_t m;                   // Total number of bits
    uint32_t k;                   // Number of hash functions
    
    // Helper: set a specific bit in the bitmap
    void setBit(uint64_t bitIndex) {
        if (bitIndex >= m) return;
        bitmap[bitIndex / 8] |= (1 << (bitIndex % 8));
    }
    
    // Helper: test if a specific bit is set
    bool testBit(uint64_t bitIndex) const {
        if (bitIndex >= m) return false;
        return (bitmap[bitIndex / 8] & (1 << (bitIndex % 8))) != 0;
    }
    
public:
    BloomFilter() : m(0), k(0) {}
    // Constructor: initialize with bits per key and expected number of elements
    BloomFilter(size_t bitsPerKey, size_t numElements) {
        if (numElements == 0) {
            m = 0;
            k = 0;
            return;
        }
        m = bitsPerKey * numElements;
        // Optimal k = (m/n) * ln(2) = bitsPerKey * 0.693
        k = std::max(1u, static_cast<uint32_t>(bitsPerKey * 0.693));
        
        // Round up to nearest byte
        size_t numBytes = (m + 7) / 8;
        // Optionally pad to 4KB for page alignment
        size_t paddedBytes = ((numBytes + 4095) / 4096) * 4096;
        bitmap.resize(paddedBytes, 0);
        m = paddedBytes * 8; // Update m to reflect actual allocated bits
    }
    
    // Add a key to the Bloom filter
    void add(uint64_t key) {
        if (m == 0) return;
        
        // Use MurmurHash3 to generate two 64-bit hashes
        uint64_t hash[2];
        MurmurHash3_x64_128(&key, sizeof(uint64_t), 42, hash);
        uint64_t h1 = hash[0];
        uint64_t h2 = hash[1];
        
        // Double hashing: hash_i = h1 + i*h2
        for (uint32_t i = 0; i < k; i++) {
            uint64_t bitIndex = (h1 + i * h2) % m;
            setBit(bitIndex);
        }
    }
    
    // Test if a key might be in the set (may have false positives)
    bool mayContain(uint64_t key) const {
        if (m == 0) return false;
        
        uint64_t hash[2];
        MurmurHash3_x64_128(&key, sizeof(uint64_t), 42, hash);
        uint64_t h1 = hash[0];
        uint64_t h2 = hash[1];
        
        // Check all k bit positions
        for (uint32_t i = 0; i < k; i++) {
            uint64_t bitIndex = (h1 + i * h2) % m;
            if (!testBit(bitIndex)) {
                return false; // Definite absence
            }
        }
        return true; // Possible presence (or false positive)
    }
    // Serialize to binary stream
    void serialize(std::ofstream& out) const {
        out.write(reinterpret_cast<const char*>(bitmap.data()), bitmap.size());
    }
    // Deserialize from binary data
    void deserialize(const char* data, size_t numBytes, uint64_t bitCount, uint32_t hashCount) {
        m = bitCount;
        k = hashCount;
        bitmap.resize(numBytes);
        std::memcpy(bitmap.data(), data, numBytes);
    }
    // Get serialized size in bytes
    size_t getByteLength() const {
        return bitmap.size();
    }
    uint64_t getBitCount() const { return m; }
    uint32_t getHashCount() const { return k; }
    bool isEmpty() const { return m == 0; }
};

/*
Helper function to convert a binary SST file to human-readable text format.
Note this function is in step 2, for printing out SST Metadata and contents for debugging.
*/
inline void convertSSTBinToText(const std::string& binPath, const std::string& txtPath) {
    std::ifstream inFile(binPath, std::ios::binary);
    std::ofstream outFile(txtPath);
    if (!inFile || !outFile) {
        std::cout << "Error opening files." << std::endl;
        return;
    }

    // Get file size
    inFile.seekg(0, std::ios::end);
    
    // Read footer offset from last 8 bytes
    uint64_t footerOffset;
    inFile.seekg(-8, std::ios::end);
    inFile.read(reinterpret_cast<char*>(&footerOffset), sizeof(uint64_t));

    // Read footer at that offset
    inFile.seekg(footerOffset, std::ios::beg);
    SSTFooter footer;
    inFile.read(reinterpret_cast<char*>(&footer), sizeof(SSTFooter));

    // Read metadata
    std::vector<BlockMetadata> metadataList(footer.numDataPages);
    inFile.seekg(footer.metadataStartOffset, std::ios::beg);
    for (size_t i = 0; i < footer.numDataPages; ++i) {
        inFile.read(reinterpret_cast<char*>(&metadataList[i]), sizeof(BlockMetadata));
    }

    // Write all key-value pairs to text file
    for (size_t blockIdx = 0; blockIdx < footer.numDataPages; ++blockIdx) {
        const BlockMetadata& meta = metadataList[blockIdx];
        inFile.seekg(meta.offset, std::ios::beg);
        outFile << "Block " << blockIdx << " (offset " << meta.offset << ", records " << meta.numRecords << ", minKey " << meta.minKey << ", maxKey " << meta.maxKey << "):\n";
        for (size_t rec = 0; rec < meta.numRecords; ++rec) {
            uint64_t key, value;
            inFile.read(reinterpret_cast<char*>(&key), sizeof(uint64_t));
            inFile.read(reinterpret_cast<char*>(&value), sizeof(uint64_t));
            outFile << "  Key: " << key << ", Value: " << value << "\n";
        }
    }
    outFile.close();
}

/*
Helper function to print footer and metadata block from an SST file for debugging.
*/
inline void readSSTFile(const std::string& filename) {
    std::ifstream in(filename, std::ios::binary);
    if (!in.is_open()) {
        std::cerr << "Failed to open SST file: " << filename << std::endl;
        return;
    }

    // Read footer from end of file
    in.seekg(-static_cast<int>(sizeof(SSTFooter)), std::ios::end);
    SSTFooter footer;
    in.read(reinterpret_cast<char*>(&footer), sizeof(SSTFooter));
    
    // Check for corruption
    if (footer.globalMinKey == UINT64_MAX) {
        std::cout << "⚠️  CORRUPTED SST FILE DETECTED!" << std::endl;
        std::cout << "Footer: numDataPages=" << footer.numDataPages
                  << ", globalMinKey=" << footer.globalMinKey
                  << ", globalMaxKey=" << footer.globalMaxKey
                  << ", dataOffset=" << footer.dataOffset << std::endl;
        in.close();
        return;
    }
    
    std::cout << "Footer: numDataPages=" << footer.numDataPages
              << "\n, metadataStartOffset=" << footer.metadataStartOffset
              << "\n, globalMinKey=" << footer.globalMinKey 
              << "\n, globalMaxKey=" << footer.globalMaxKey
              << "\n, rootOffset=" << footer.rootOffset
              << "\n, btreeHeight=" << footer.btreeHeight
              << "\n, dataOffset=" << footer.dataOffset
              << "\n, hasBTree=" << footer.hasBTree
              << "\n, bloomOffset=" << footer.bloomOffset
              << "\n, bloomBitCount=" << footer.bloomBitCount
              << "\n, bloomHashCount=" << footer.bloomHashCount
              << "\n, bloomByteLength=" << footer.bloomByteLength
              << "\n, hasBloom=" << footer.hasBloom
              << std::endl;
    // Read metadata from metadataStartOffset
    in.seekg(footer.metadataStartOffset, std::ios::beg);
    std::vector<BlockMetadata> metadataList(footer.numDataPages);
    for (size_t i = 0; i < footer.numDataPages; ++i) {
        in.read(reinterpret_cast<char*>(&metadataList[i]), sizeof(BlockMetadata));
        std::cout << "Block " << i << ": offset=" << metadataList[i].offset
                  << ", numRecords=" << metadataList[i].numRecords
                  << ", minKey=" << metadataList[i].minKey
                  << ", maxKey=" << metadataList[i].maxKey << std::endl;
    }

    in.close();
}

#endif // GLOBAL_H