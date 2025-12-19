#include "DB.h"

const std::string memFile = "memTable.bin";
const std::string SSTFile = "SST.txt";

const size_t BUFFER_POOL_SIZE = 2560; //TEST CASE: 10 MB total = (2560 * 4096 bytes)
const size_t SSTLEVEL_MAX_LEVELS = 11; // Default max 11 levels
/*
Constructor: Initializes the database with a name, empty memTable, and SST.
*/
DB::DB(std::string databaseName, int MEM_CAPACITY)
        : memTable(MEM_CAPACITY),
            DBName(databaseName),
            SSTMaxLevels(SSTLEVEL_MAX_LEVELS),
            bufferPool(BUFFER_POOL_SIZE), // Buffer pool for caching 1GB data
            sstLevels() {} // empty SST levels

/*
Inserts a key value pair into the database.
Cases:
1. If memTable size < MEMSIZE, insert into memTable.
2. If memTable size == MEMSIZE, flush memTable to SST, clear memTable, then insert into the new memTable.
*/
void DB::put(uint64_t key, uint64_t value) {
    // Check if memTable has space
    if (memTable.getMemSize() < memTable.getMemCapacity()) {
        memTable.put(key, value);
    } else {       
        // Create directory if it doesn't exist
        namespace fs = std::filesystem;
        std::string dirPath = "./" + DBName;
        if (!fs::exists(dirPath)) {
            fs::create_directory(dirPath);
        } 
        // Using timestamp + microseconds for better uniqueness
        std::string SSTFileName = generateFileName(0);

        // Write memTable to SST file
        writeMemTableToSSTFile(SSTFileName);

        // we need to load the existing SST files to update the sstLevels structure
        if (sstLevels.empty()) {
            // Note: since we already write memtable to SST, this also populate the new SST and size to level 0
            loadExistingSSTFiles();
        }else {
            // If levels already exist, just add the new SST to level 0
            SST newSST;
            newSST.setSSTFileName(SSTFileName);
            newSST.setBufferPool(&this->bufferPool);
            // always add to level 0
            sstLevels[0].files.push_back(newSST);
            sstLevels[0].currentSize += getRecordSize(newSST);
        }
        // Start iterative compaction check from level 0
        compactIfNeeded(0); 
        // Clear memTable and insert new key-value pair
        memTable.resetTree();
        memTable.put(key, value); // will automatically increment memSize after insertion
    }
} 

/*
Generates a unique filename for a new SST file based on the current timestamp and level.
*/
std::string DB::generateFileName(int level) {
    auto now = std::chrono::system_clock::now();
    auto timestamp = std::chrono::duration_cast<std::chrono::microseconds>(now.time_since_epoch()).count();
    std::string outputFile = "./" + DBName + "/SST_" + std::to_string(timestamp) + "_" + std::to_string(level) + ".bin";

    // Polling to ensure unique filename
    while (std::filesystem::exists(outputFile)) {
        now = std::chrono::system_clock::now();
        timestamp = std::chrono::duration_cast<std::chrono::microseconds>(now.time_since_epoch()).count();
        outputFile = "./" + DBName + "/SST_" + std::to_string(timestamp) + "_" + std::to_string(level) + ".bin";
    }
    return outputFile;
}

/*
Compacts SST files starting from specific levels
1. If level exceeds max levels, stop.
2. Remove oldest SST file from level to free up space.
3. Merge SST files if multiple exist at the same level.
*/
void DB::compactIfNeeded(size_t startLevel) {
    size_t currentLevel = startLevel;
    
    // Iterative loop instead of recursion
    while (currentLevel < sstLevels.size()) {
        // Check if this level needs compaction
        bool needsCompaction = (sstLevels[currentLevel].files.size() > 1);

        // If no compaction needed, stop here (no further levels need checking)
        if (!needsCompaction) {
           // std::cout << "✅ Level " << currentLevel << " OK" << std::endl;
            break; // Exit the loop - no more levels need compaction
        }
        // If Multiple files - merge and decide where to place the result
        if (sstLevels[currentLevel].files.size() > 1) {
            if (!mergeAndCompact(currentLevel)) {
                // If compaction failed, should not happen normally, but will gracefully exit and try to merge level next time
                std::cout << "⚠️ Compaction failed at level " << currentLevel << std::endl;
                break; // Exit on failure
            }
            // Move to next level to check if it needs compaction
            currentLevel++;
        } else {
            // No more files to compact at this level
            break;
        }
    }
}

/*
Compacts and merges SST files at the specified level.
Gracefully handles mergeSSTs in case if two files cannot be merged at this time,
then it will try again next time compactIfNeeded is called.
*/
bool DB::mergeAndCompact(size_t level) {
   // std::cout << "🔄 Merging files at level " << level << std::endl;
     // Merge first two files
    std::string file1 = sstLevels[level].files[0].getSSTFileName();
    std::string file2 = sstLevels[level].files[1].getSSTFileName();

    // Merged file size
    size_t mergedSize = getRecordSize(sstLevels[level].files[0]) + getRecordSize(sstLevels[level].files[1]);

    // Decide destination: promote to next level if needed, otherwise merge in-place
    size_t targetLevel = level;
    // Promote if merged size exceeds current level max size
    if (mergedSize > sstLevels[level].maxFileSize && level + 1 < sstLevels.size() ) {
        targetLevel = level + 1; 
    }

    // Check if target level is last level and no more space
    if (targetLevel == sstLevels.size() - 1) {
        size_t lastLevelSize = sstLevels[targetLevel].currentSize;
        // Check if we need to evict oldest file
        if (lastLevelSize + mergedSize > sstLevels[targetLevel].maxFileSize &&
            !sstLevels[targetLevel].files.empty()) {
            removeOldestSSTFile(targetLevel);
            lastLevelSize = sstLevels[targetLevel].currentSize;
        }
    }
    std::string outputFile = generateFileName(targetLevel);
    try {
        mergeSSTs(file1, file2, outputFile);
        // Create new SST object
        SST newSST;
        newSST.setSSTFileName(outputFile);
        newSST.setBufferPool(&this->bufferPool);
        
        // Remove merged files
        std::filesystem::remove(file1);
        std::filesystem::remove(file2);
        sstLevels[level].files.clear();
        // Add merged file to target level
        sstLevels[targetLevel].files.push_back(newSST);
        // Recalculate sizes
        recalculateLevelSize(level);
        if (targetLevel != level) {
            recalculateLevelSize(targetLevel);
        }
        return true;
    } catch (const std::exception& e) {
        // if output file exists in system
        if (std::filesystem::exists(outputFile)) {
            std::filesystem::remove(outputFile); // Clean up partial output file
        }
        std::cout << "⚠️ Merge failed: 😞, try the level again the next time\n" << e.what() << std::endl;
        return false;
    }
}

/*
Recalculates the current size of the specified level.
*/
void DB::recalculateLevelSize(size_t level) {
    if (level >= sstLevels.size()) return;
    sstLevels[level].currentSize = 0;
    for (const auto& sst : sstLevels[level].files) {
        sstLevels[level].currentSize += getRecordSize(sst);
    }
}

/*
Get total key/value bytes in an SST file.
Uses record count * 16 bytes to compute total bytes of key-value pairs.
Ignores metadata/B-tree overhead.
*/
size_t DB::getRecordSize(const SST& sst) {
    return sst.getRecordCount() * 16; // 8 bytes key + 8 bytes value
}

/*
Removes the oldest SST file in the last level.
*/
void DB::removeOldestSSTFile(size_t level) {
    if (level >= sstLevels.size() || sstLevels[level].files.empty()) {
        return;
    }
    // Remove the oldest file (first in vector, assuming chronological order)
    std::string oldestFile = sstLevels[level].files[0].getSSTFileName();
    size_t fileSize = getRecordSize(sstLevels[level].files[0]);

    std::filesystem::remove(oldestFile);
    sstLevels[level].files.erase(sstLevels[level].files.begin());
    sstLevels[level].currentSize -= fileSize;
}

/*
Retrieves the value of a given key.
1. Search memTable for the key. If found, return the value.
2. If not found in memTable, search SST.
3. If not found in SST, throw an error.
*/
uint64_t DB::get(uint64_t key) {
    AVLNode* node = memTable.get(key);
    // Check to make sure the value is not a tombstone
    if (node != nullptr) {
        if (node->value == INVALIDVALUE) {
            throw std::runtime_error("Key not found in DB, as it is a tombstone");
        }
        return node->value;
    }
    // Search all levels, newest to oldest
    for (size_t level = 0; level < sstLevels.size(); level++) {
        if (sstLevels[level].files.empty()) continue;
        for (int i = sstLevels[level].files.size() - 1; i >= 0; i--) {
            std::string SSTFileName = sstLevels[level].files[i].getSSTFileName();
            if (!SSTFileName.empty() && std::filesystem::exists(SSTFileName)) {
                try {
                    // Check Bloom filter first (skip SST if key definitely not present)
                    if (bloomEnabled && sstLevels[level].files[i].hasBloomFilter()) {
                        if (!sstLevels[level].files[i].mayContain(key)) {
                             // Key definitely not in this SST, skip it
                                 continue;
                        }
                    }
                    // Ensure buffer pool is set for this SST before get operation
                    sstLevels[level].files[i].setBufferPool(&bufferPool);
                    uint64_t value = sstLevels[level].files[i].get(key, SSTFileName, 
                    this -> getBTreeMode() ? SST::BTREE_SEARCH : SST::BINARY_SEARCH);
                    return value;
                } catch (const std::exception& e) {
                // if it is a tombstone, we treat as not found
                std::string errorMsg = e.what();
                if (errorMsg.find("tombstone") != std::string::npos) {
                    throw std::runtime_error("Key not found in DB");
                }
                // Key not found in this SST, continue searching
                continue;
               }
           }
        }
    }
    throw std::runtime_error("Key not found in DB");
}
/*
Scans the database for all key-value pairs where the key is in the range [start, end].
1. Validate the range (start <= end). If invalid, return empty list.
2. Scan memTable for keys in range and add to result list.
3. Scan SST for keys in range and add to result list.
4. Return the combined result list.
*  Assuming the key inserted are all unique for now.
*/
std::vector<std::pair<uint64_t, uint64_t>> DB::scan(uint64_t start, uint64_t end) {
    std::vector<std::pair<uint64_t, uint64_t>> result;
    std::unordered_set<uint64_t> tombstones;
    std::unordered_set<uint64_t> seenKeys;

    // Scan memTable and add directly to result if not seen/tombstone
    std::vector<std::pair<uint64_t, uint64_t>> memResult;
    memTable.scan(start, end, memResult);
    for (const auto& kv : memResult) {
        if (seenKeys.find(kv.first) == seenKeys.end() && tombstones.find(kv.first) == tombstones.end()) {
            seenKeys.insert(kv.first);
            if (kv.second != INVALIDVALUE) {
                result.push_back(kv);
            } else {
                tombstones.insert(kv.first);
            }
        }
    }
    // LSM Scan Algorithm: Initialize level contexts for SSTs only
    std::vector<LevelScanContext> levelContexts(sstLevels.size());
    for (size_t level = 0; level < sstLevels.size(); level++) {
        if (!sstLevels[level].files.empty()) {
            fillLevelBuffer(levelContexts[level], level, start, end);
        } else {
            levelContexts[level].hasMoreData = false;
        }
    }
    // Multi-level merge using min-heap (priority queue) for SSTs only
    struct HeapNode {
        uint64_t key;
        uint64_t value;
        size_t level;
        size_t bufferIndex;
    };
    struct CompareHeapNode {
        bool operator()(const HeapNode& a, const HeapNode& b) const {
            return a.key > b.key; // min-heap
        }
    };
    std::priority_queue<HeapNode, std::vector<HeapNode>, CompareHeapNode> minHeap;

    // Initialize heap with first element from each SST level
    for (size_t level = 0; level < levelContexts.size(); ++level) {
        if (levelContexts[level].hasMoreData && !levelContexts[level].buffer.empty()) {
            minHeap.push({levelContexts[level].buffer[0].first,
                         levelContexts[level].buffer[0].second,
                         level, 0});
        }
    }
    while (!minHeap.empty()) {
        HeapNode node = minHeap.top();
        minHeap.pop();
        // Deduplication and tombstone logic
        if (tombstones.find(node.key) == tombstones.end() && seenKeys.find(node.key) == seenKeys.end()) {
            seenKeys.insert(node.key);
            if (node.value != INVALIDVALUE) {
                result.push_back({node.key, node.value});
            } else {
                tombstones.insert(node.key);
            }
        }
        // Push next key from the same SST level buffer
        size_t nextIndex = node.bufferIndex + 1;
        if (nextIndex < levelContexts[node.level].buffer.size()) {
            minHeap.push({levelContexts[node.level].buffer[nextIndex].first,
                         levelContexts[node.level].buffer[nextIndex].second,
                         node.level, nextIndex});
        } else {
            refillLevelBuffer(levelContexts[node.level], node.level, start, end);
            if (!levelContexts[node.level].buffer.empty()) {
                minHeap.push({levelContexts[node.level].buffer[0].first,
                             levelContexts[node.level].buffer[0].second,
                             node.level, 0});
            }
        }
    }
    // Sort result by key
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    return result;
}

/*
Opens a database.
1. Checks for saved state of memtable on disk. If found, repopulate memtable.
2. If no saved state, create new memtable.
3. Reads SSTCounter from disk if exists, else initializes to 0.
*/
void DB::open(std::string dbName) {
    try {
        this->DBName = dbName;
        this->populateMemTable(this->DBName);
        // Load existing SST files into sstLevels structure
        loadExistingSSTFiles();
    }catch (const std::exception& e) {
        std::cout << "⚠️ Error opening DB: " << e.what() << std::endl;
    }
}

/*
Loads existing SST files from disk into the sstLevels structure.
Initializes sstLevels based on SSTMaxLevels and size configurations.
*/
void DB::loadExistingSSTFiles() {
    // Initialize all SST levels
    sstLevels.clear();
    for (size_t i = 0; i < this->SSTMaxLevels; ++i) {
        SSTLevel level;
        level.levelNumber = i;
        level.currentSize = 0;
        size_t baseSize = this->memTable.getMemCapacity() * 16;
        if (i == 0) {
            level.maxFileSize = baseSize;
        } else {
            level.maxFileSize = baseSize * (1 << i);
        }
        sstLevels.push_back(level);
    }

    std::string dirPath = "./" + DBName;
    if (!std::filesystem::exists(dirPath)) return;

    for (const auto& entry : std::filesystem::directory_iterator(dirPath)) {
        if (entry.path().extension() == ".bin") {
            std::string filename = entry.path().filename().string();
            size_t lastUnderscore = filename.find_last_of('_');
            size_t dotPos = filename.find_last_of('.');
            if (lastUnderscore != std::string::npos) {
                try {
                    int level = std::stoi(filename.substr(lastUnderscore + 1, dotPos - lastUnderscore - 1));
                    if (level >= 0 && static_cast<size_t>(level) < sstLevels.size()) {
                        SST sst;
                        sst.setSSTFileName(entry.path().string());
                        sst.setBufferPool(&this->bufferPool);
                        sstLevels[level].files.push_back(sst);
                        sstLevels[level].currentSize += getRecordSize(sst);
                    }
                } catch (const std::exception& e) {
                    std::cout << "⚠️ Skipping malformed SST filename: " << filename << " (" << e.what() << ")" << std::endl;
                }
            }
        }
    }
}

/*
Populate the memtable of this database using a binary file that contains the last memtable
which was stored on disk upon closing the database.
1. Configure the name of the binary file based on the database name.
2. Find the binary file and read all key-value pairs.
3. Insert each key-value pair into the memtable by creating AVLNode objects.

The format of the binary file is as follows:
Every key-value pair consists of two uint64_t values (8 bytes each i.e. 64 bits).
We will assume the file then stores 64-bit key followed by a 64-bit value, repeatedly.
We will assume that when creating this file, we have sorted the key-value pairs by key in ascending order already.
*/
void DB::populateMemTable(std::string dbName) {
    std::string filename = "./" + dbName + "/" + memFile;
    
    // Check if file exists first
    int fd = ::open(filename.c_str(), O_RDONLY);
    if (fd == -1) return; // file doesn't exist, nothing to populate
    
    size_t fileSize = std::filesystem::file_size(filename);
    size_t numOfPairs = fileSize / (sizeof(uint64_t) * 2); // each pair is 16 bytes

    for(size_t i = 0; i < numOfPairs; i++){
        uint64_t key;
        uint64_t value;
        pread(fd, &key, sizeof(uint64_t), i * 16);
        pread(fd, &value, sizeof(uint64_t), i * 16 + 8);

        this->memTable.put(key, value);
    }
    ::close(fd);
    return;
}


/*
Writes the memTable to a binary file as key-value pairs.
1. Open the output file in binary mode.
2. Traverse the memTable in-order to get all nodes (sorted by key).
3. Write each node's key and value to the file as binary data.
4. Close the file.
*/
void DB::writeMemTableToSSTFile(const std::string& filename) {
    writeMemTableToSSTFile(filename, useBTree);
}

/*
Writes memtable to SST file with optional B-tree construction
1. Get sorted data from memtable via in-order traversal
2. Write data blocks (these become leaf nodes in B-tree)
3. If B-tree enabled, build and write B-tree internal nodes
4. Write metadata section and footer with offsets and stats
*/
void DB::writeMemTableToSSTFile(const std::string& filename, bool buildBTree) {
    std::ofstream outFile(filename, std::ios::binary);
    std::vector<AVLNode*> result = memTable.inorderTraversal();
    
    size_t recordSize = 16;
    size_t recordsPerBlock = 256;
    size_t totalRecords = result.size();
    size_t numBlocks = (totalRecords + recordsPerBlock - 1) / recordsPerBlock;
    
    std::vector<BlockMetadata> metadataList;
    
    // ========== WRITE DATA BLOCKS (LEAF NODES) ==========
    size_t currentOffset = 0;
    
    for (size_t blockIdx = 0; blockIdx < numBlocks; blockIdx++) {
        BlockMetadata metadata;
        metadata.offset = currentOffset;
        size_t startRecord = blockIdx * recordsPerBlock;
        size_t endRecord = std::min(startRecord + recordsPerBlock, totalRecords);
        size_t recordsInBlock = endRecord - startRecord;
        
        metadata.numRecords = recordsInBlock;
        metadata.minKey = result[startRecord]->key;
        metadata.maxKey = result[endRecord - 1]->key;
        
        // Write records continuously
        for (size_t i = startRecord; i < endRecord; i++) {
            outFile.write(reinterpret_cast<char*>(&result[i]->key), sizeof(uint64_t));
            outFile.write(reinterpret_cast<char*>(&result[i]->value), sizeof(uint64_t));
        }
        
        currentOffset += recordsInBlock * recordSize;
        metadataList.push_back(metadata);
    }

    uint64_t dataBlockEndOffset = currentOffset;
    // ========== BUILD AND WRITE B-TREE (IF ENABLED) ==========
    size_t rootOffset = 0;
    uint64_t btreeHeight = 0;
    
    if (buildBTree && !metadataList.empty()) {
        // Create SST object to use B-tree construction methods
        SST sstBuilder;
        
        // Build B-tree from leaf metadata
        sstBuilder.buildBTreeFromLeaves(metadataList, outFile);
        
        // Calculate B-tree height (log base MAX_KEYS_PER_NODE of numBlocks)
        btreeHeight = 1;
        size_t levelSize = numBlocks;
        while (levelSize > 1) {
            levelSize = (levelSize + 253) / 254; // 254 keys per internal node
            btreeHeight++;
        }
        outFile.flush();
        // Root is at the end of B-tree section
        std::streamoff currentPos = outFile.tellp();
        rootOffset = static_cast<size_t>(currentPos - static_cast<std::streamoff>(4096)); // Last 4KB page written
    }
    // ========== BUILD AND WRITE BLOOM FILTER (IF ENABLED) ==========
    uint64_t bloomOffset = 0;
    uint64_t bloomBitCount = 0;
    uint32_t bloomHashCount = 0;
    uint32_t bloomByteLength = 0;
    bool hasBloom = false;
    
    if (bloomEnabled && totalRecords > 0) {
        // Count non-tombstone keys
        size_t liveKeys = 0;
        for (size_t i = 0; i < totalRecords; i++) {
            if (result[i]->value != INVALIDVALUE) {
                liveKeys++;
            }
        }
        if (liveKeys > 0) {
            bloomOffset = static_cast<uint64_t>(outFile.tellp());
            
            // Build Bloom filter
            BloomFilter bloom(bloomBitsPerKey, liveKeys);
            for (size_t i = 0; i < totalRecords; i++) {
                if (result[i]->value != INVALIDVALUE) {
                    bloom.add(result[i]->key);
                }
            }
            // Write Bloom filter
            bloom.serialize(outFile);
            outFile.flush();
            
            bloomBitCount = bloom.getBitCount();
            bloomHashCount = bloom.getHashCount();
            bloomByteLength = static_cast<uint32_t>(bloom.getByteLength());
            hasBloom = true;
        }
    }

    // ========== WRITE METADATA ==========
    size_t metadataStartOffset = static_cast<size_t>(outFile.tellp());
    for (auto& metadata : metadataList) {
        outFile.write(reinterpret_cast<const char*>(&metadata), sizeof(metadata));
    }
    outFile.flush();

    // ========== WRITE FOOTER ==========
    SSTFooter footer;
    footer.numDataPages = numBlocks;
    footer.metadataStartOffset = metadataStartOffset;
    footer.globalMinKey = result.front()->key;
    footer.globalMaxKey = result.back()->key;
    footer.dataOffset = dataBlockEndOffset;
    
    // B-tree fields
    footer.hasBTree = buildBTree;
    footer.rootOffset = rootOffset;
    footer.btreeHeight = btreeHeight;
    
    // Bloom filter fields
    footer.bloomOffset = bloomOffset;
    footer.bloomBitCount = bloomBitCount;
    footer.bloomHashCount = bloomHashCount;
    footer.bloomByteLength = bloomByteLength;
    footer.hasBloom = hasBloom;
    
     // Ensure 4KB alignment before writing footer
    outFile.write(reinterpret_cast<char*>(&footer), sizeof(footer));
    outFile.close();
}

/*
3-buffer merge: stream data from two SST files into an output SST file using three buffers.
1. Open input SST files and read their metadata.
2. Initialize three buffers: two for input files, one for output.
3. Continuously select the smallest key from the two input buffers and add to output buffer.
4. When output buffer is full, flush to output SST file and update metadata.
5. Refill input buffers as needed until all data from both input SSTs is processed.
*/ 
void DB::mergeSSTs(const std::string& sst1, const std::string& sst2, const std::string& outputSST) {
    // Calculate buffer capacity using global BUFFER_SIZE
    const size_t BUFFER_RECORDS = BUFFER_SIZE / 16; // 4096 / 16 = 256 records per buffer
    // Open input files and read their metadata
    int fd1 = ::open(sst1.c_str(), O_RDONLY);
    int fd2 = ::open(sst2.c_str(), O_RDONLY);
    if (fd1 < 0 || fd2 < 0) {
        if (fd1 >= 0) ::close(fd1);
        if (fd2 >= 0) ::close(fd2);
      
        throw std::runtime_error("Failed to open input SST files for merging");
    }

    // std::cout << "🔄 Merging SST files: " << sst1 << " and " << sst2 << std::endl;
    // Streaming footer + per-block metadata instead of bulk loading all metadata vectors
   auto readFooter = [&](int fd) -> SSTFooter {
        std::string filename = (fd == fd1) ? sst1 : sst2;
        size_t fileSize = std::filesystem::file_size(filename);
        if (fileSize < sizeof(SSTFooter)) throw std::runtime_error("SST file too small to contain footer");
        SSTFooter f; 
        size_t footerOffset = fileSize - sizeof(SSTFooter);
        if (pread(fd, &f, sizeof(SSTFooter), footerOffset) != sizeof(SSTFooter)) {
            throw std::runtime_error("Failed to read SST footer");
        }
        if (f.dataOffset > fileSize) {
        // read first 3 keys of the file
        for (int i = 0; i < 3; i++) {
            uint64_t key;
            if (pread(fd, &key, sizeof(uint64_t), i * 16) == sizeof(uint64_t)) {
                std::cout << "Key[" << i << "] = " << key << std::endl;
            } else {
                std::cout << "Failed to read key[" << i << "]" << std::endl;
            }
        }
            throw std::runtime_error("Corrupted footer: dataOffset exceeds file size " + std::to_string(f.dataOffset) + " > " + std::to_string(fileSize));
        }
        if (f.metadataStartOffset > fileSize) {

            for (int i = 0; i < 3; i++) {
            uint64_t key;
            if (pread(fd, &key, sizeof(uint64_t), i * 16) == sizeof(uint64_t)) {
                std::cout << "Key[" << i << "] = " << key << std::endl;
            } else {
                std::cout << "Failed to read key[" << i << "]" << std::endl;
            }
            }
            throw std::runtime_error("Corrupted footer: metadataStartOffset exceeds file size " + std::to_string(f.metadataStartOffset) + " > " + std::to_string(fileSize));
        }
            return f;
    };
    SSTFooter footer1 = readFooter(fd1);
    SSTFooter footer2 = readFooter(fd2);
    size_t dataStart1 = 0; // data always starts at beginning
    size_t dataStart2 = 0;
    size_t totalRecords1 = footer1.dataOffset / 16; // 16 bytes per (key,value)
    size_t totalRecords2 = footer2.dataOffset / 16;
    // Initialize output file
    std::ofstream outFile(outputSST, std::ios::binary);
    if (!outFile.is_open()) {
        ::close(fd1);
        ::close(fd2);
        throw std::runtime_error("Failed to create output SST file");
    }
    
    // Initialize three buffers for streaming
    std::vector<std::pair<uint64_t, uint64_t>> buffer1, buffer2, outputBuffer;
    buffer1.reserve(BUFFER_RECORDS);
    buffer2.reserve(BUFFER_RECORDS);
    outputBuffer.reserve(BUFFER_RECORDS);
    
    // Track positions in input files
    size_t file1RecordPos = 0, file2RecordPos = 0;
    size_t buffer1Idx = 0, buffer2Idx = 0;
    
    // SST format tracking
    size_t recordSize = 16;
    size_t recordsPerBlock = 256;
    std::vector<BlockMetadata> metadataList;
    size_t currentOffset = 0;
    uint64_t globalMinKey = UINT64_MAX, globalMaxKey = 0;
    
    // Fill initial buffers
    fillInputBufferFromSST(fd1, buffer1, BUFFER_RECORDS, file1RecordPos, totalRecords1, dataStart1);
    fillInputBufferFromSST(fd2, buffer2, BUFFER_RECORDS, file2RecordPos, totalRecords2, dataStart2);

    std::unordered_set<uint64_t> tombstones; // To keep track of tombstoned keys
    std::vector<uint64_t> liveKeys; // Track all live keys for Bloom filter
    liveKeys.reserve(totalRecords1 + totalRecords2); // Reserve approximate capacity
    
    // 3-buffer merge loop
    while (buffer1Idx < buffer1.size() || buffer2Idx < buffer2.size()) {
        // Return the next record to write
        auto [key, value] = selectNextRecord(buffer1, buffer2, buffer1Idx, buffer2Idx);

        if (value == INVALIDVALUE) {
            // Record tombstone for this key
            std::cout << "🪦 Found tombstone for key " << key << std::endl;
            tombstones.insert(key);
            continue; // skip adding tombstone to output
        }

          if (tombstones.find(key) != tombstones.end()) {
            // Already processed this key, skip
            continue;
        }
        // Add to output buffer and track for Bloom filter
        outputBuffer.push_back({key, value});
        liveKeys.push_back(key);
        
        // Track global min/max keys
        if (key < globalMinKey) globalMinKey = key;
        if (key > globalMaxKey) globalMaxKey = key;
        
        // Flush output buffer when full
        if (outputBuffer.size() >= recordsPerBlock) {
            flushOutputBuffer(outFile, outputBuffer, metadataList, currentOffset, recordSize);
            // Clear output buffer after flushing
            outputBuffer.clear();
        }
        // Refill buffer if exhausted and more data remains in file
        if (buffer1Idx >= buffer1.size() && file1RecordPos < totalRecords1) {
            buffer1.clear();
            fillInputBufferFromSST(fd1, buffer1, BUFFER_RECORDS, file1RecordPos, totalRecords1, dataStart1);
            buffer1Idx = 0; // reset index
        }
        if (buffer2Idx >= buffer2.size() && file2RecordPos < totalRecords2) {
            buffer2.clear();
            fillInputBufferFromSST(fd2, buffer2, BUFFER_RECORDS, file2RecordPos, totalRecords2, dataStart2);
            buffer2Idx = 0; // reset index
        }
    }
    
    // Flush any remaining output buffer
    if (!outputBuffer.empty()) {
        flushOutputBuffer(outFile, outputBuffer, metadataList, currentOffset, recordSize);
    }
    
    ::close(fd1);
    ::close(fd2);
    uint64_t dataBlockEndOffset = currentOffset;
    
    // Write SST metadata and footer (B-tree, Bloom filter, metadata, footer)
    writeSSTMetadataAndFooter(outFile, metadataList, dataBlockEndOffset, globalMinKey, globalMaxKey, liveKeys);
    outFile.close();
  }

/*
Helper function to fill input buffer from SST file with streaming read
*/
bool DB::fillInputBufferFromSST(int fd, std::vector<std::pair<uint64_t, uint64_t>>& buffer, 
                                size_t maxRecords, size_t& filePosition, size_t totalRecords, size_t dataStart) {
    buffer.clear();
    
    size_t recordsToRead = std::min(maxRecords, totalRecords - filePosition);
    if (recordsToRead == 0) return false;
    
    buffer.reserve(recordsToRead);
    
    // Calculate byte offset: dataStart + (filePosition * 16 bytes per record)
    size_t byteOffset = dataStart + (filePosition * 16);
    
    // Read records sequentially
    for (size_t i = 0; i < recordsToRead; i++) {
        uint64_t key, value;
        if (pread(fd, &key, sizeof(uint64_t), byteOffset) != sizeof(uint64_t) ||
            pread(fd, &value, sizeof(uint64_t), byteOffset + sizeof(uint64_t)) != sizeof(uint64_t)) {
            break; // End of file or read error
        }
        
        buffer.push_back({key, value});
        filePosition++;
        byteOffset += 16;
    }
    
    return !buffer.empty();
}

/*
Helper method to select the next record during merge
Remove duplicates: if both buffers have the same key, take from buffer2 (newer file)
*/ 
std::pair<uint64_t, uint64_t> DB::selectNextRecord(
    const std::vector<std::pair<uint64_t, uint64_t>>& buffer1,
    const std::vector<std::pair<uint64_t, uint64_t>>& buffer2,
    size_t& buffer1Idx, size_t& buffer2Idx) {

    // Determine which record to take next (minimum key wins)
    if (buffer1Idx >= buffer1.size()) {
        // Buffer1 exhausted, take from buffer2
        return buffer2[buffer2Idx++];
    } else if (buffer2Idx >= buffer2.size()) {
        // Buffer2 exhausted, take from buffer1
        return buffer1[buffer1Idx++];
    } else {
        // Both buffers have data, compare keys
        if (buffer1[buffer1Idx].first < buffer2[buffer2Idx].first) {
            return buffer1[buffer1Idx++];
        } else if (buffer1[buffer1Idx].first > buffer2[buffer2Idx].first) {
            return buffer2[buffer2Idx++];
        } else {
            // Duplicate key - newer file (buffer2) wins
            auto result = buffer2[buffer2Idx++];
            buffer1Idx++; // Skip older value
            return result;
        }
    }
}

/*
 Helper method to flush output buffer to output file when full
*/
void DB::flushOutputBuffer(std::ofstream& outFile,
                          const std::vector<std::pair<uint64_t, uint64_t>>& outputBuffer,
                          std::vector<BlockMetadata>& metadataList,
                          size_t& currentOffset, size_t recordSize) {
    if (outputBuffer.empty()) return;
    
    // Create metadata for this block
    BlockMetadata metadata;
    metadata.offset = currentOffset;
    metadata.numRecords = outputBuffer.size();
    metadata.minKey = outputBuffer.front().first;
    metadata.maxKey = outputBuffer.back().first;
    
    // Write records continuously
    for (const auto& record : outputBuffer) {
        outFile.write(reinterpret_cast<const char*>(&record.first), sizeof(uint64_t));
        outFile.write(reinterpret_cast<const char*>(&record.second), sizeof(uint64_t));
    }
    // flush data immmediately to avoid buffer issues
    outFile.flush();

    // Update current offset and metadata list
    currentOffset += outputBuffer.size() * recordSize;
    metadataList.push_back(metadata);
}

/*
Helper method to write SST metadata and footer (B-tree, metadata, footer)
*/
void DB::writeSSTMetadataAndFooter(std::ofstream& outFile,
                                  const std::vector<BlockMetadata>& metadataList,
                                  uint64_t dataBlockEndOffset,
                                  uint64_t globalMinKey, uint64_t globalMaxKey,
                                  const std::vector<uint64_t>& liveKeys) {
    outFile.flush();
    // ========== BUILD AND WRITE B-TREE (IF ENABLED) ==========
    size_t rootOffset = 0;
    uint64_t btreeHeight = 0;
    bool buildBTree = useBTree; // Use the DB's B-tree mode

    if (buildBTree && !metadataList.empty()) {
        SST sstBuilder;
        sstBuilder.buildBTreeFromLeaves(metadataList, outFile);

        btreeHeight = 1;
        size_t levelSize = metadataList.size();
        while (levelSize > 1) {
            levelSize = (levelSize + 253) / 254;
            btreeHeight++;
        }
        outFile.flush();
        std::streamoff currentPos = outFile.tellp();
        rootOffset = static_cast<size_t>(currentPos - static_cast<std::streamoff>(4096));
    }

    // ========== BUILD AND WRITE BLOOM FILTER (IF ENABLED) ==========
    uint64_t bloomOffset = 0;
    uint64_t bloomBitCount = 0;
    uint32_t bloomHashCount = 0;
    uint32_t bloomByteLength = 0;
    bool hasBloom = false;
    
    if (bloomEnabled && !liveKeys.empty()) {
        bloomOffset = static_cast<uint64_t>(outFile.tellp());
        
        // Build Bloom filter from live keys
        BloomFilter bloom(bloomBitsPerKey, liveKeys.size());
        for (uint64_t key : liveKeys) {
            bloom.add(key);
        }
        
        // Write Bloom filter
        bloom.serialize(outFile);
        outFile.flush();

        bloomBitCount = bloom.getBitCount();
        bloomHashCount = bloom.getHashCount();
        bloomByteLength = static_cast<uint32_t>(bloom.getByteLength());
        hasBloom = true;
    }

    // ========== WRITE METADATA ==========
    size_t metadataStartOffset = static_cast<size_t>(outFile.tellp());
    for (const auto& metadata : metadataList) {
        outFile.write(reinterpret_cast<const char*>(&metadata), sizeof(metadata));
    }
    outFile.flush();
    // ========== WRITE FOOTER ==========
    SSTFooter footer;
    footer.numDataPages = metadataList.size();
    footer.metadataStartOffset = metadataStartOffset;
    footer.globalMinKey = globalMinKey;
    footer.globalMaxKey = globalMaxKey;
    footer.dataOffset = dataBlockEndOffset;

    // B-tree fields
    footer.hasBTree = buildBTree;
    footer.rootOffset = rootOffset;
    footer.btreeHeight = btreeHeight;
    
    // Bloom filter fields
    footer.bloomOffset = bloomOffset;
    footer.bloomBitCount = bloomBitCount;
    footer.bloomHashCount = bloomHashCount;
    footer.bloomByteLength = bloomByteLength;
    footer.hasBloom = hasBloom;

    outFile.write(reinterpret_cast<char*>(&footer), sizeof(footer));
    outFile.flush();
}

/*
Closes the database and persists the memTable to disk.
1. Ensure the database directory exists (create if needed).
2. Write the memTable to memTable.txt in the database directory.
3. Free all AVL tree nodes to avoid memory leaks.
4. Reset the memTable size to 0.
*/
void DB::close() {
    namespace fs = std::filesystem;
    std::string dirPath = "./" + DBName;
    if (!fs::exists(dirPath)) {
        fs::create_directory(dirPath);
    }
    std::string memTablefilename = dirPath + "/" + memFile;
    saveMemTableToDisk(memTablefilename); // Save memTable to disk
    memTable.resetTree();
}

/*
Saves the current memTable to disk in simple key-value format.
This is different from SST format - it's just raw key-value pairs.
*/
void DB::saveMemTableToDisk(const std::string& filename) {
    std::cout << "💾 Saving memTable to disk: " << filename << std::endl;
    
    std::ofstream outFile(filename, std::ios::binary);
    if (!outFile.is_open()) {
        std::cerr << "❌ Failed to open memTable file for writing: " << filename << std::endl;
        return;
    }
    
    std::vector<AVLNode*> result = memTable.inorderTraversal();
    std::cout << "📊 Saving " << result.size() << " records to memTable file" << std::endl;
    
    // Write simple key-value pairs (no metadata, no blocks, no padding)
    for (AVLNode* node : result) {
        outFile.write(reinterpret_cast<char*>(&node->key), sizeof(uint64_t));
        outFile.write(reinterpret_cast<char*>(&node->value), sizeof(uint64_t));
    }
    
    outFile.close();
    std::cout << "✅ MemTable saved successfully" << std::endl;
}

/*
Marks a key as deleted in the memTable by inserting INVALIDVALUE.
It is ok to if the key does not exist - we still insert the tombstone.
Actual deletion will occur during SST merge.
*/
void DB::remove(uint64_t key) {
    // see if key exists in memTable first
    this->memTable.put(key, INVALIDVALUE);
   
}

/*
LSM Scan Algorithm Helper Methods
*/

bool DB::fillLevelBuffer(LevelScanContext& context, size_t level, uint64_t start, uint64_t end) {
    const size_t BUFFER_RECORDS = BUFFER_SIZE / 16; // 256 records per buffer
    
    context.buffer.clear();
    context.bufferIndex = 0;
    
    // Determine scan range: first fill uses [start, end], subsequent fills use [lastProcessedKey+1, end]
    uint64_t scanStart = context.isFirstFill ? start : (context.lastProcessedKey + 1);
    
    if (scanStart > end) {
        context.hasMoreData = false;
        return false;
    }

    std::set<uint64_t> seenKeys; // For deduplication within this buffer fill
    
    // Scan files in reverse order (newest first within level for deduplication)
    for (int fileIdx = static_cast<int>(sstLevels[level].files.size()) - 1; fileIdx >= 0; fileIdx--) {
        std::vector<std::pair<uint64_t, uint64_t>> fileResult;
        
        // Ensure buffer pool is set for this SST before scanning
        sstLevels[level].files[fileIdx].setBufferPool(&bufferPool);
        
        // SST scan will automatically check buffer pool for cached pages via scanBlockSequentially
        sstLevels[level].files[fileIdx].scan(scanStart, end, fileResult, 
                                           getBTreeMode() ? SST::BTREE_SEARCH : SST::BINARY_SEARCH);
        
        // Add records to buffer, respecting deduplication and buffer size limit
        for (const auto& record : fileResult) {
            if (seenKeys.find(record.first) == seenKeys.end() && context.buffer.size() < BUFFER_RECORDS) {
                seenKeys.insert(record.first);
                context.buffer.push_back(record);
            }
            if (context.buffer.size() >= BUFFER_RECORDS) break;
        }
        
        if (context.buffer.size() >= BUFFER_RECORDS) break;
    }
    
    // Sort buffer by key (optimization: only if multiple files contributed data)
    // Single SST files are already sorted, but multiple files may need interleaving
    if (sstLevels[level].files.size() > 1) {
        std::sort(context.buffer.begin(), context.buffer.end());
    }
    
    // Update lastProcessedKey to the largest key in this buffer
    if (!context.buffer.empty()) {
        context.lastProcessedKey = context.buffer.back().first;
    }
    
    context.isFirstFill = false;
    context.hasMoreData = !context.buffer.empty();
    
    return context.hasMoreData;
}

/*
LSM Scan Algorithm Helper Methods
Refill level buffer if needed for Scan operation
*/
bool DB::refillLevelBuffer(LevelScanContext& context, size_t level, uint64_t start, uint64_t end) {
    // Refill simply calls fillLevelBuffer with updated lastProcessedKey
    // This will scan from lastProcessedKey+1 onwards
    return fillLevelBuffer(context, level, start, end);
}

/*
Helper Testing function to create a sample SST file with given key-value pairs
buildBTree flag indicates whether to construct a B-tree index, default set to true
Note: This function is for step 2 testing purposes (excluding Bloom filter creation)
*/
void DB::createSSTFile(const std::string& filename, const std::vector<std::pair<uint64_t, uint64_t>>& data, bool buildBTree) {
// filepath: /Users/bethlin/Desktop/group-csc343-repo/includes/global.h
    std::ofstream outFile(filename, std::ios::binary);

    size_t recordSize = 16;
    size_t recordsPerBlock = 256;
    size_t totalRecords = data.size();
    size_t numBlocks = (totalRecords + recordsPerBlock - 1) / recordsPerBlock;

    std::vector<BlockMetadata> metadataList;
    size_t currentOffset = 0;

    // ========== WRITE DATA BLOCKS ==========
    for (size_t blockIdx = 0; blockIdx < numBlocks; blockIdx++) {
        BlockMetadata metadata;
        metadata.offset = currentOffset;
        size_t startRecord = blockIdx * recordsPerBlock;
        size_t endRecord = std::min(startRecord + recordsPerBlock, totalRecords);
        size_t recordsInBlock = endRecord - startRecord;

        metadata.numRecords = recordsInBlock;
        metadata.minKey = data[startRecord].first;
        metadata.maxKey = data[endRecord - 1].first;

        // Write records continuously
        for (size_t i = startRecord; i < endRecord; i++) {
            outFile.write(reinterpret_cast<const char*>(&data[i].first), sizeof(uint64_t));
            outFile.write(reinterpret_cast<const char*>(&data[i].second), sizeof(uint64_t));
        }

        currentOffset += recordsInBlock * recordSize;
        metadataList.push_back(metadata);
    }

    uint64_t dataBlockEndOffset = currentOffset;

    // ========== BUILD AND WRITE B-TREE (IF ENABLED) ==========
    size_t rootOffset = 0;
    uint64_t btreeHeight = 0;

    if (buildBTree && !metadataList.empty()) {
        SST sstBuilder;
        sstBuilder.buildBTreeFromLeaves(metadataList, outFile);

        btreeHeight = 1;
        size_t levelSize = numBlocks;
        while (levelSize > 1) {
            levelSize = (levelSize + 253) / 254;
            btreeHeight++;
        }
        outFile.flush();
        std::streamoff currentPos = outFile.tellp();
        rootOffset = static_cast<size_t>(currentPos - static_cast<std::streamoff>(4096));
        currentOffset = static_cast<size_t>(currentPos);
    }

    // ========== WRITE METADATA ==========
   size_t metadataStartOffset = currentOffset;

    for (auto& metadata : metadataList) {
        outFile.write(reinterpret_cast<const char*>(&metadata), sizeof(metadata));
    }

    // ========== WRITE FOOTER ==========
    SSTFooter footer;
    footer.numDataPages = numBlocks;
    footer.metadataStartOffset = metadataStartOffset;
    footer.globalMinKey = data.front().first;
    footer.globalMaxKey = data.back().first;
    footer.hasBTree = buildBTree;
    footer.rootOffset = rootOffset;
    footer.btreeHeight = btreeHeight;
    footer.dataOffset = dataBlockEndOffset;

    outFile.write(reinterpret_cast<char*>(&footer), sizeof(footer));
    outFile.close();
}

/*
Deprecated ⛔️ version of scan using bitstring for deduplication. (Step 1 experimentation)
Scans the database for all key-value pairs where the key is in the range [start, end].
1. Validate the range (start <= end). If invalid, return empty list.
2. Create a bitstring of (end - start) * (sizeof(uint64_t) + 1) bits to hold all key-value pairs in range. Key can be inferred from index, so we only store value and a bit.
The extra bit will be used to keep track of whether we have found a value for a given key yet.
3. Scan memTable for keys in range and add to bitstring.
4. Scan SST for keys in range and add to bitstring.

Logic: When we find a key that is in the range [start, end] for the first time, we will set the corresponding bit in the bitstring to 1
and write the value to the bitstring. If we find the same key again, we will skip it since we have already recorded the first occurrence.

5. Convert the bitstring to a vector of key-value pairs and return it.
*/

/*
Deprecated ⛔️helper functions for bitstring manipulation.
Sets the existence bit and 64-bit value for a given key index in the bitstring.
*/
void DB::setBitAndValue(std::vector<uint8_t>& bitstring, size_t keyIndex, uint64_t value) {
    size_t entryOffset = keyIndex * 9; // 9 bytes per entry
    
    // Set existence byte to 1
    bitstring[entryOffset] = 1;
    
    // Set 64-bit value in the next 8 bytes
    std::memcpy(&bitstring[entryOffset + 1], &value, sizeof(uint64_t));
}

/*
Deprecated ⛔️ helper functions for bitstring manipulation.
Gets the existence bit and 64-bit value for a given key index in the bitstring.
Returns true if the key exists, false otherwise.
*/
bool DB::getBitAndValue(const std::vector<uint8_t>& bitstring, size_t keyIndex, uint64_t& value) {
    size_t entryOffset = keyIndex * 9; // 9 bytes per entry
    
    // Check existence byte
    if (bitstring[entryOffset] == 0) {
        return false;
    }
    
    // Get 64-bit value from the next 8 bytes
    std::memcpy(&value, &bitstring[entryOffset + 1], sizeof(uint64_t));
    return true;
}

/*
Deprecated ⛔️ helper method for scanSST().
Scans a binary SST file for all key-value pairs where the key is in the range [start, end].
Uses binary search to find the start position, then scans sequentially.
*/ 
void DB::scanSST(const std::string& SSTFileName, uint64_t start, uint64_t end, std::vector<uint8_t>& bitstring) {
    int fd = ::open(SSTFileName.c_str(), O_RDONLY);
    if (fd == -1) return; // File doesn't exist
    
    size_t fileSize = std::filesystem::file_size(SSTFileName);
    size_t numPairs = fileSize / 16; // Each pair is 16 bytes (8+8)
    
    // Binary search for first key >= start
    size_t left = 0, right = numPairs;
    while (left < right) {
        size_t mid = (left + right) / 2;
        uint64_t key;
        pread(fd, &key, 8, mid * 16);
        if (key < start) {
            left = mid + 1;
        } else {
            right = mid;
        }
    }
    
    // Scan from found position until key > end
    for (size_t i = left; i < numPairs; i++) {
        uint64_t key, value;
        pread(fd, &key, 8, i * 16);
        if (key > end) break;
        
        size_t keyIndex = key - start;
        uint64_t existingValue;
        // Only set if not already found (memtable has priority)
        if (!getBitAndValue(bitstring, keyIndex, existingValue)) {
            pread(fd, &value, 8, i * 16 + 8);
            setBitAndValue(bitstring, keyIndex, value);
        }
    }
    ::close(fd);
}

/*
Deprecated ⛔️ method implemented in step 1 of scan() documentation.
Please refer to the documentation above setBitAndValue(), which is the first helper function for scan defined in this file.
*/
std::vector<std::pair<uint64_t, uint64_t>> DB::bitstringScan(uint64_t start, uint64_t end) {
    if (start > end) {
        return {};
    }

    const size_t rangeSize = end - start + 1;
    const size_t bitstringBytes = rangeSize * 9; // 1 byte for existence + 8 bytes for value
    std::vector<uint8_t> bitstring(bitstringBytes, 0);

    // 1. Scan memtable first
    std::vector<std::pair<uint64_t, uint64_t>> memResult;
    this->memTable.scan(start, end, memResult);
    for (const auto& pair : memResult) {
        size_t keyIndex = pair.first - start;
        this->setBitAndValue(bitstring, keyIndex, pair.second);
    }

   
    // 2. Scan all SSTs in all levels, newest to oldest
    for (size_t level = 0; level < sstLevels.size(); ++level) {
        for (int i = sstLevels[level].files.size() - 1; i >= 0; --i) {
            std::string SSTFileName = sstLevels[level].files[i].getSSTFileName();
            this->scanSST(SSTFileName, start, end, bitstring);
        }
    }

    // 3. Convert bitstring back to result vector
    std::vector<std::pair<uint64_t, uint64_t>> result;
    for (size_t i = 0; i < rangeSize; i++) {
        uint64_t value;
        if (this->getBitAndValue(bitstring, i, value)) {
            result.push_back({start + i, value});
        }
    }

    return result;
}