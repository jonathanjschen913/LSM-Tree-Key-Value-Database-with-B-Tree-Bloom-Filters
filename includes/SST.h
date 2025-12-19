#ifndef SST_H 
#define SST_H
#include "global.h"
#include "PageTable.h"

/*
SST (Sorted String Table) class for managing key-value pairs
*/
class SST {
    private:
       std::string SSTName;
       // Buffer pool for caching pages (optional)
       BufferPool* bufferPool = nullptr;
       
       // Cached Bloom filter (loaded lazily on first access)
       mutable BloomFilter* cachedBloom = nullptr;
       mutable bool bloomLoadAttempted = false;
       
       // Helper to load Bloom filter from disk
       void loadBloomFilter() const;
       
       // B-tree construction methods
       void writeBTreeNode(const BTreeNode& node, std::ofstream& outFile);
       BTreeNode readBTreeNode(int fd, uint64_t offset);
       
       // B-tree traversal methods
       uint64_t btreeSearch(int fd, uint64_t key);
       void btreeScan(int fd, uint64_t start, uint64_t end, 
                      std::vector<std::pair<uint64_t, uint64_t>>& result);

    public:
        // Search mode enumeration
        enum SearchMode { BINARY_SEARCH, BTREE_SEARCH };

        SST();
        // Destructor
        ~SST() {
            // Don't delete bufferPool - it's owned by DB
            // Just null the pointer to be safe
            bufferPool = nullptr;
            
            // Clean up cached Bloom filter
            if (cachedBloom) {
                delete cachedBloom;
                cachedBloom = nullptr;
            }
        }
        // Copy constructor
        SST(const SST& other) 
        : SSTName(other.SSTName), 
          bufferPool(other.bufferPool),
          cachedBloom(nullptr),
          bloomLoadAttempted(false)
        {}

        // Copy assignment operator
        SST& operator=(const SST& other) {
        if (this != &other) {
            SSTName = other.SSTName;
            bufferPool = other.bufferPool;
            
            // Clear existing Bloom cache
            if (cachedBloom) {
                delete cachedBloom;
                cachedBloom = nullptr;
            }
            bloomLoadAttempted = false;
        }
            return *this;
        }

        // Move constructor
        SST(SST&& other) noexcept 
        : SSTName(std::move(other.SSTName)),
            bufferPool(other.bufferPool),
            cachedBloom(other.cachedBloom),
            bloomLoadAttempted(other.bloomLoadAttempted)
        {
            other.bufferPool = nullptr;  // Clear moved-from object
            other.cachedBloom = nullptr;
            other.bloomLoadAttempted = false;
        }

        // Move assignment operator
        SST& operator=(SST&& other) noexcept {
        if (this != &other) {
            SSTName = std::move(other.SSTName);
            bufferPool = other.bufferPool;
            other.bufferPool = nullptr;  // Clear moved-from object
            
            // Clean up existing and move new Bloom
            if (cachedBloom) {
                delete cachedBloom;
            }
            cachedBloom = other.cachedBloom;
            bloomLoadAttempted = other.bloomLoadAttempted;
            other.cachedBloom = nullptr;
            other.bloomLoadAttempted = false;
        }
            return *this;
        }
        uint64_t get(uint64_t key, std::string SSTFileName, SearchMode mode);
        
        // Bloom filter query - returns false if key definitely not present, true if possibly present
        bool mayContain(uint64_t key) const;
        
        // Check if SST has a Bloom filter
        bool hasBloomFilter() const;
        
        // Perform binary search to find the value for a given key in the SST file
        uint64_t binarySearch(int fd, uint64_t key);
        // Perform binary search to find all key-value pairs in the range [start, end] in the SST file
        // Note maybe adding cache for bufferpool for scan? std::vector<metadataTuple>& metadataCache
        void binaryScan(uint64_t start, uint64_t end, std::vector<std::pair<uint64_t, uint64_t> > &result);
        void scan(uint64_t start, uint64_t end, std::vector<std::pair<uint64_t, uint64_t> > &result, SearchMode mode = BTREE_SEARCH);

        // Set external buffer pool
        void setBufferPool(BufferPool* bp) { bufferPool = bp; }
        // Set and get SST file name
        void setSSTFileName(const std::string &name) {
        SSTName = name;
        }

        // Get the current SST file name
        std::string getSSTFileName() const{
        return SSTName;
        }
        // Search for key within a specific block using binary search
        uint64_t searchInBlock(int fd, uint64_t key, size_t pageNumber, size_t numRecords, uint64_t minKey = 0, uint64_t maxKey = UINT64_MAX);
        // Scan a specific block sequentially for keys in range [start, end]
        bool scanBlockSequentially(int fd, uint64_t blockPageOffset, uint64_t numRecords, 
                    uint64_t start, uint64_t end, 
                std::vector<std::pair<uint64_t, uint64_t>>& result);

        /*
        Get the Metadata Block that contains min and max key within range values
        */
        std::tuple<metadataTuple, std::vector<std::pair<uint64_t, uint64_t>>> getMetadataBlockAndBufferData(uint64_t key);

        // B-tree construction (public for DB access)
        void buildBTreeFromLeaves(const std::vector<BlockMetadata>& leafMetadata, 
                                std::ofstream& outFile);

        // Get number of key-value pairs in SST file
        size_t getRecordCount() const;
        size_t getRecordCount(const std::string& filename) const;

};
#endif