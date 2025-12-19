#include "SST.h"

// B-tree constants
const size_t BTREE_NODE_SIZE = 4096;
const size_t MAX_KEYS_PER_NODE = (BTREE_NODE_SIZE - 32) / 16; // ~254 keys per node

SST::SST() 
   
{
   SSTName="";

}
/*
Perform binary search to find all key-value pairs in the range [start, end] in the SST file.
Use Min and max keys in block metadata to skip irrelevant blocks.
*/
void SST::binaryScan(uint64_t start, uint64_t end, std::vector<std::pair<uint64_t, uint64_t>>& result) {
    int fd = open(SSTName.c_str(), O_RDONLY);
    if (fd < 0) {
        std::cerr << "scan Failed to open SST file:  " << SSTName << std::endl;
        return;
    }
    // Get file size
    struct stat st;
    if (fstat(fd, &st) != 0) {
        std::cerr << "Failed to stat SST file: " << SSTName << std::endl;
        close(fd);
        return;
    }
    size_t fileSize = st.st_size;
    SSTFooter footer;
    size_t footerOffset = fileSize - sizeof(SSTFooter);
    if (pread(fd, &footer, sizeof(SSTFooter), footerOffset) != sizeof(SSTFooter)) {
        std::cerr << "Failed to read SST footer" << std::endl;
        close(fd);
        return;
    }
    // Read metadata
    size_t metadataSize = footer.numDataPages * sizeof(BlockMetadata);
    std::vector<char> metadataBuffer(metadataSize);
    if (pread(fd, metadataBuffer.data(), metadataSize, footer.metadataStartOffset) != static_cast<ssize_t>(metadataSize)) {
        std::cerr << "Failed to read SST metadata" << std::endl;
        close(fd);
        return;
    }
    // Scan through each block using min/max keys to skip irrelevant blocks
    // std::cout << "[DEBUG] Starting block scan for " << footer.numDataPages << " blocks" << std::endl;
    for (size_t blockIdx = 0; blockIdx < footer.numDataPages; blockIdx++) {
        size_t blockMetaOffset = blockIdx * sizeof(BlockMetadata);
        BlockMetadata metadata;
        std::memcpy(&metadata, metadataBuffer.data() + blockMetaOffset, sizeof(BlockMetadata));
        if (metadata.maxKey < start) {
            continue;
        }
        if (metadata.minKey > end) {
            break;
        }
        bool shouldContinue = scanBlockSequentially(fd, metadata.offset, metadata.numRecords, start, end, result);
        if (!shouldContinue) {
            break;
        }
    }
    close(fd);
}

/*
Returns false if we should stop scanning (exceeded end key)
*/ 
bool SST::scanBlockSequentially(int fd, uint64_t offset, uint64_t numRecords, 
                                uint64_t start, uint64_t end, 
                                std::vector<std::pair<uint64_t, uint64_t>>& result) {
    // Try to use buffer pool first (if set)
    keyTuple pageTuple = std::make_tuple(SSTName, offset, (uint64_t)0, (uint64_t)0);

   if (bufferPool != nullptr) {
        // If metadata-driven callers passed real min/max they should have filled pageTuple accordingly
        // but for scan we may have metadata in caller; we will try to find page by exact tuple first
        Page cachedPage(pageTuple, std::vector<std::pair<uint64_t,uint64_t>>(), 0, DATA_PAGE);
        Page outPage = cachedPage;
        if (bufferPool->findPage(pageTuple, outPage)) {
            // Use cached data
            for (const auto &kv : outPage.data) {
                uint64_t key = kv.first;
                uint64_t value = kv.second;
                if (key > end) return false;

               // Already checked the tombstone and scan results in DB.cpp
                if (key >= start && key <= end) {
                    result.emplace_back(key, value);
                }
            }
            return true;
        }
    }

    // where we start reading the block
    size_t block_file_offset = offset;
    char buffer[4096];
    if (pread(fd, buffer, 4096, block_file_offset) <= 0) {
        return false; // Error reading block
    }
    // Build data vector and also append to result
    std::vector<std::pair<uint64_t, uint64_t>> dataVec;
    dataVec.reserve(numRecords);
    uint64_t blockMin = UINT64_MAX;
    uint64_t blockMax = 0;

    for (size_t i = 0; i < numRecords; i++) {
        size_t off = i * 16;
        uint64_t key, value;
        std::memcpy(&key, buffer + off, sizeof(uint64_t));
        std::memcpy(&value, buffer + off + sizeof(uint64_t), sizeof(uint64_t));
        dataVec.emplace_back(key, value);
        if (key < blockMin) blockMin = key;
        if (key > blockMax) blockMax = key;
    }

    // Add to buffer pool
    if (bufferPool != nullptr) {
        keyTuple fullTuple = std::make_tuple(SSTName, offset, (dataVec.empty() ? 0 : dataVec.front().first), (dataVec.empty() ? 0 : dataVec.back().first));
        Page p(fullTuple, dataVec, static_cast<int>(dataVec.size()), DATA_PAGE);
        bufferPool->addPage(std::move(p));
    }

    // Sequential scan through dataVec
    for (const auto &kv : dataVec) {
        uint64_t key = kv.first;
        uint64_t value = kv.second;
        if (key > end) return false;

        // Already checked the tombstone and scan results in DB.cpp
        if (key >= start && key <= end) {
            result.emplace_back(key, value);
        }
    }
    return true;
}

uint64_t SST::binarySearch(int fd, uint64_t key) {
    // Read footer first
    struct stat st;
    if (fstat(fd, &st) != 0) {
        throw std::runtime_error("Failed to stat SST file");
    }
    size_t fileSize = st.st_size;
    
    // Read footer
    SSTFooter footer;
    size_t footerOffset = fileSize - sizeof(SSTFooter);
    if (pread(fd, &footer, sizeof(SSTFooter), footerOffset) != sizeof(SSTFooter)) {
        throw std::runtime_error("Failed to read footer");
    }

    // Use dataOffset directly since we store it in footer
    size_t numRecords = footer.dataOffset / 16;  // Each record is 16 bytes

    // Binary search in data blocks section only
    size_t left = 0;
    size_t right = numRecords - 1;
    size_t records_per_block = 256; // 4096/16

    while (left <= right) {
        size_t mid = left + (right - left) / 2;
        size_t block_start = (mid / records_per_block) * records_per_block;
        size_t block_offset_bytes = block_start * 16;

        // Try buffer pool first with actual metadata
        // we need to read metadata to get min/max keys for the block to do search if cached
        std::vector<std::pair<uint64_t, uint64_t>> blockData;
        bool foundInCache = false;

        if (bufferPool != nullptr) {
       // 0,0 placeholders; no need min/max to find page in cache
        keyTuple blockTuple = std::make_tuple(SSTName, block_offset_bytes, 0, 0);
        Page outPage(blockTuple, std::vector<std::pair<uint64_t,uint64_t>>(), 0, DATA_PAGE);
        
        if (bufferPool->findPage(blockTuple, outPage)) {
            blockData = outPage.data;
            foundInCache = true;
        }
       }
        // If not in cache, read from disk
        if (!foundInCache) {
            char buffer[4096];
            size_t bytes_to_read = std::min(size_t(4096), (numRecords - block_start) * 16);
            
            if (pread(fd, buffer, bytes_to_read, block_offset_bytes) != static_cast<ssize_t>(bytes_to_read)) {
                throw std::runtime_error("Error reading block");
            }

            size_t num_records_in_block = bytes_to_read / 16;
            blockData.reserve(num_records_in_block);
            
            uint64_t blockMinKey = UINT64_MAX;
            uint64_t blockMaxKey = 0;
            
            for (size_t i = 0; i < num_records_in_block; i++) {
                uint64_t k, v;
                std::memcpy(&k, buffer + i * 16, sizeof(uint64_t));
                std::memcpy(&v, buffer + i * 16 + sizeof(uint64_t), sizeof(uint64_t));
                blockData.emplace_back(k, v);
                
                if (k < blockMinKey) blockMinKey = k;
                if (k > blockMaxKey) blockMaxKey = k;
            }

            // Cache block with actual min/max keys
            if (bufferPool != nullptr) {
                keyTuple blockTuple = std::make_tuple(SSTName, block_offset_bytes, 
                                                    blockMinKey, blockMaxKey);
                Page p(blockTuple, blockData, static_cast<int>(blockData.size()), DATA_PAGE);
                bufferPool->addPage(std::move(p));
            }
        }

        size_t record_index_in_block = mid - block_start;
        if (record_index_in_block < blockData.size()) {
            uint64_t currentKey = blockData[record_index_in_block].first;
            //  Check for tombstone
            if (currentKey == key ) {
                if (blockData[record_index_in_block].second == INVALIDVALUE) {
                    throw std::runtime_error("Key is a tombstone in block");

                }
                return blockData[record_index_in_block].second;
            }
            if (currentKey < key) {
                left = mid + 1;
            } else {
                right = mid - 1;
            }
        }
    }
    
    throw std::runtime_error("Key not found");
}

/* 
Perform binary search to find the value for
 a given key in a specific block/page of the SST file.
*/
// (old 4-arg searchInBlock removed; new 6-arg version implemented below)
uint64_t SST::searchInBlock(int fd, uint64_t key, size_t offset, size_t numRecords, uint64_t minKey, uint64_t maxKey) {
    if (numRecords == 0) {
        throw std::runtime_error("No records in block");
    }

    // Early-out using metadata bounds to avoid unnecessary I/O
    if (key < minKey || key > maxKey) {
        throw std::runtime_error("Key not found in block");
    }

    // Try cache lookup first if bufferPool available
    if (bufferPool != nullptr) {
        keyTuple pageTuple = std::make_tuple(SSTName, offset, minKey, maxKey);
        Page outPage(pageTuple, std::vector<std::pair<uint64_t,uint64_t>>(), 0, DATA_PAGE);
        if (bufferPool->findPage(pageTuple, outPage)) {
            // Use cached page
            auto it = std::lower_bound(outPage.data.begin(), outPage.data.end(), std::make_pair(key, uint64_t(0)),
                [](const std::pair<uint64_t, uint64_t>& a, const std::pair<uint64_t, uint64_t>& b) {
                    return a.first < b.first;
                });
            // Make sure check for tombstone
            if (it != outPage.data.end() && it->first == key) {
                if (it -> second == INVALIDVALUE) {
                    throw std::runtime_error("Key is a tombstone in block");
                }
                return it->second;
            } else {
                throw std::runtime_error("Key not found in block (cached)");
            }
        }
    }

    // Read the entire block into memory (it's already 4KB padded)
    size_t block_file_offset = offset; // offset already in bytes
    char buffer[4096];
    if (pread(fd, buffer, 4096, block_file_offset) <= 0) {
        throw std::runtime_error("I/O error reading block");
    }

    // Build data vector
    std::vector<std::pair<uint64_t, uint64_t>> dataVec;
    dataVec.reserve(numRecords);
    for (size_t i = 0; i < numRecords; i++) {
        size_t off = i * 16;
        uint64_t k, v;
        std::memcpy(&k, buffer + off, sizeof(uint64_t));
        std::memcpy(&v, buffer + off + sizeof(uint64_t), sizeof(uint64_t));
        // Note: Key 0 with value 0 is valid data, not padding
        dataVec.emplace_back(k, v);
    }

    // Add to buffer pool
    if (bufferPool != nullptr) {
        keyTuple fullTuple = std::make_tuple(SSTName, offset, (dataVec.empty() ? 0 : dataVec.front().first), (dataVec.empty() ? 0 : dataVec.back().first));
        Page p(fullTuple, dataVec, static_cast<int>(dataVec.size()), DATA_PAGE);
        bufferPool->addPage(std::move(p));
    }

    // Binary search in dataVec
    size_t left = 0, right = (dataVec.empty() ? 0 : dataVec.size() - 1);
    while (left <= right) {
        size_t mid = left + (right - left) / 2;
        if (dataVec[mid].first == key) {
            // Check for tombstone
            if (dataVec[mid].second == INVALIDVALUE) {
                throw std::runtime_error("Key is a tombstone in block");
            }
            return dataVec[mid].second;
        }
        if (dataVec[mid].first < key) left = mid + 1;
        else {
            if (mid == 0) break;
            right = mid - 1;
        }
    }

    throw std::runtime_error("Key not found in block");
}



/*
Builds B-tree structure from leaf metadata and writes internal nodes to SST file
1. Start with leaf metadata as bottom level of B-tree
2. Group leaves into parents (MAX_KEYS_PER_NODE children per parent)
3. Create internal nodes with routing keys (min key of each child)
4. Write each level to file with 4KB alignment
5. Continue until single root node remains
6. Return root offset for footer
*/
void SST::buildBTreeFromLeaves(const std::vector<BlockMetadata>& leafMetadata, 
                              std::ofstream& outFile) {
    if (leafMetadata.empty()) return;

    // We'll construct the B-tree level by level, writing each level to disk
    // and recording the file offsets of each written node so parents can
    // reference their children correctly.

    // Helper containers tracking nodes at current level and their file offsets
    std::vector<BTreeNode> currentLevel;
    std::vector<uint64_t> currentLevelOffsets;

    // Starting file position for first B-tree node
    const uint64_t levelStartOffset = static_cast<uint64_t>(outFile.tellp());

    // 1) Build leaf level: one leaf per data block
    currentLevel.reserve(leafMetadata.size());
    for (const auto& leaf : leafMetadata) {
        BTreeNode leafNode;
        leafNode.isLeaf = true;
        leafNode.numKeys = 1;
        leafNode.keys = { leaf.minKey };
        // childOffsets for leaves point to the actual data block byte offsets
        leafNode.childOffsets = { leaf.offset };
        leafNode.nextLeafOffset = 0; // we'll set the linkage below
        currentLevel.push_back(std::move(leafNode));
    }

    // Compute leaf node file offsets ahead of writing (nodes are fixed-size pages)
    currentLevelOffsets.resize(currentLevel.size());
    for (size_t i = 0; i < currentLevel.size(); ++i) {
        currentLevelOffsets[i] = levelStartOffset + static_cast<uint64_t>(i) * BTREE_NODE_SIZE;
    }

    // Set nextLeafOffset for all leaves except the last
    for (size_t i = 0; i + 1 < currentLevel.size(); ++i) {
        currentLevel[i].nextLeafOffset = currentLevelOffsets[i + 1];
    }

    // Write leaf level
    for (const auto& node : currentLevel) {
        writeBTreeNode(node, outFile);
    }

    // Track next write position after leaves
    uint64_t nextWriteOffset = levelStartOffset + static_cast<uint64_t>(currentLevel.size()) * BTREE_NODE_SIZE;

    // 2) Build and write internal levels bottom-up until a single root remains
    while (currentLevel.size() > 1) {
        // Build parent level by grouping children
        std::vector<BTreeNode> parentLevel;
        std::vector<uint64_t> parentOffsets;
        parentLevel.reserve((currentLevel.size() + MAX_KEYS_PER_NODE - 1) / MAX_KEYS_PER_NODE);
        parentOffsets.reserve(parentLevel.capacity());

        for (size_t i = 0; i < currentLevel.size(); i += MAX_KEYS_PER_NODE) {
            BTreeNode parent;
            parent.isLeaf = false;
            parent.numKeys = 0;
            parent.keys.clear();
            parent.childOffsets.clear();
            parent.nextLeafOffset = 0; // unused for internal nodes

            const size_t groupEnd = std::min(i + MAX_KEYS_PER_NODE, currentLevel.size());
            for (size_t j = i; j < groupEnd; ++j) {
                // Routing key is the first key of the child node
                parent.keys.push_back(currentLevel[j].keys[0]);
                // Child pointer is the file offset of that child node
                parent.childOffsets.push_back(currentLevelOffsets[j]);
                parent.numKeys++;
            }

            parentLevel.push_back(std::move(parent));
        }

        // Compute parent nodes' file offsets
        parentOffsets.resize(parentLevel.size());
        for (size_t i = 0; i < parentLevel.size(); ++i) {
            parentOffsets[i] = nextWriteOffset + static_cast<uint64_t>(i) * BTREE_NODE_SIZE;
        }

        // Write parent level
        for (const auto& node : parentLevel) {
            writeBTreeNode(node, outFile);
        }

        // Bump write pointer to after this level
        nextWriteOffset += static_cast<uint64_t>(parentLevel.size()) * BTREE_NODE_SIZE;

        // Promote for next iteration
        currentLevel.swap(parentLevel);
        currentLevelOffsets.swap(parentOffsets);
    }
    // After the loop, currentLevel.size()==1 and its offset is currentLevelOffsets[0].
    // DB::writeMemTableToSSTFile computes root offset from tellp()-4096; that remains valid.
}

/*
Writes a single B-tree node to file with 4KB alignment
1. Serialize node data (isLeaf, numKeys, keys, childOffsets)
2. Write to 4KB buffer with padding
3. Write entire 4KB buffer to file
4. Maintain 4KB alignment for buffer pool compatibility
*/
void SST::writeBTreeNode(const BTreeNode& node, std::ofstream& outFile) {
    char buffer[BTREE_NODE_SIZE];
    std::memset(buffer, 0, BTREE_NODE_SIZE); // Zero-initialize
    
    size_t offset = 0;
    
    // Write node header
    std::memcpy(buffer + offset, &node.isLeaf, sizeof(bool));
    offset += sizeof(bool);
    
    std::memcpy(buffer + offset, &node.numKeys, sizeof(uint64_t));
    offset += sizeof(uint64_t);
    
    // Write keys
    for (size_t i = 0; i < node.numKeys && i < node.keys.size(); i++) {
        std::memcpy(buffer + offset, &node.keys[i], sizeof(uint64_t));
        offset += sizeof(uint64_t);
    }
    
    // Write child offsets
    for (size_t i = 0; i < node.numKeys && i < node.childOffsets.size(); i++) {
        std::memcpy(buffer + offset, &node.childOffsets[i], sizeof(uint64_t));
        offset += sizeof(uint64_t);
    }
    
    // Write nextLeafOffset if leaf
    if (node.isLeaf) {
        std::memcpy(buffer + offset, &node.nextLeafOffset, sizeof(uint64_t));
    }
    
    // Write entire 4KB buffer
    outFile.write(buffer, BTREE_NODE_SIZE);
}

/*
Reads a B-tree node from file at specified offset
1. Read 4KB buffer from file at given offset
2. Deserialize node header (isLeaf, numKeys)
3. Read keys array based on numKeys
4. Read childOffsets array
5. Read nextLeafOffset if leaf node
6. Return constructed BTreeNode
*/
BTreeNode SST::readBTreeNode(int fd, uint64_t offset) {
    // Try to find cached node in buffer pool first
    if (bufferPool != nullptr) {
        keyTuple nodeTuple = std::make_tuple(SSTName, offset, (uint64_t)0, (uint64_t)UINT64_MAX);
        Page outPage(nodeTuple, std::vector<std::pair<uint64_t,uint64_t>>(), 0, BTREE_NODE);
        if (bufferPool->findPage(nodeTuple, outPage)) {
            if (outPage.btreeNode.has_value()) {
                return outPage.btreeNode.value();
            }
        }
    }

    // Not cached - read from disk and deserialize
    char buffer[BTREE_NODE_SIZE];
    if (pread(fd, buffer, BTREE_NODE_SIZE, offset) != BTREE_NODE_SIZE) {
        throw std::runtime_error("Failed to read B-tree node");
    }

    BTreeNode node;
    size_t pos = 0;
    std::memcpy(&node.isLeaf, buffer + pos, sizeof(bool));
    pos += sizeof(bool);
    std::memcpy(&node.numKeys, buffer + pos, sizeof(uint64_t));
    pos += sizeof(uint64_t);
    node.keys.resize(node.numKeys);
    for (size_t i = 0; i < node.numKeys; i++) {
        std::memcpy(&node.keys[i], buffer + pos, sizeof(uint64_t));
        pos += sizeof(uint64_t);
    }
    node.childOffsets.resize(node.numKeys);
    for (size_t i = 0; i < node.numKeys; i++) {
        std::memcpy(&node.childOffsets[i], buffer + pos, sizeof(uint64_t));
        pos += sizeof(uint64_t);
    }
    if (node.isLeaf) {
        std::memcpy(&node.nextLeafOffset, buffer + pos, sizeof(uint64_t));
    }

    // Add deserialized node to buffer pool as BTREE_NODE
    if (bufferPool != nullptr) {
        keyTuple nodeTuple = std::make_tuple(SSTName, offset, (uint64_t)0, (uint64_t)UINT64_MAX);
        Page p(nodeTuple, node, 0, BTREE_NODE);
        bufferPool->addPage(std::move(p));
    }

    return node;
}

/*
Performs B-tree search to find value for given key
1. Read footer to get root offset and verify B-tree exists
2. Start at root node and traverse down
3. For each internal node, find correct child using binary search on keys
4. Follow child pointer to next level
5. At leaf level, search actual data block
6. Return value if found, throw exception if not found
*/
uint64_t SST::btreeSearch(int fd, uint64_t key) {
    // Get file size and read footer
    struct stat st;
    if (fstat(fd, &st) != 0) {
        throw std::runtime_error("Failed to stat SST file");
    }
    size_t fileSize = st.st_size;
    
    SSTFooter footer;
    if (pread(fd, &footer, sizeof(SSTFooter), fileSize - sizeof(SSTFooter)) != sizeof(SSTFooter)) {
        throw std::runtime_error("Failed to read footer");
    }
    
    if (!footer.hasBTree) {
        throw std::runtime_error("SST file does not have B-tree");
    }

    // Start at root and traverse down
    uint64_t currentOffset = footer.rootOffset;

    while (true) {
        BTreeNode node = readBTreeNode(fd, currentOffset);
        if (node.isLeaf) {
            // At leaf level - search the actual data block
            if (node.numKeys > 0 && node.childOffsets.size() > 0) {
                // Find appropriate child/data block within this leaf
                size_t blockIdx = 0;
                for (size_t i = 0; i < node.numKeys; i++) {
                    if (key >= node.keys[i]) {
                        blockIdx = i;
                    } else {
                        break;
                    }
                }

                const uint64_t dataOffset = node.childOffsets[blockIdx];
                // Calculate which metadata entry corresponds to this block
                // Data blocks are at sequential offsets, metadata entries are sequential too
                // Block index = dataOffset / 4096
                size_t blockIndex = dataOffset / 4096;
                
                // Read just the single metadata entry we need
                BlockMetadata metadata;
                size_t metadataOffset = footer.metadataStartOffset + (blockIndex * sizeof(BlockMetadata));
                if (pread(fd, &metadata, sizeof(BlockMetadata), metadataOffset) != sizeof(BlockMetadata)) {
                    // Fallback to defaults if read fails
                    metadata.offset = dataOffset;
                    metadata.numRecords = 256;
                    metadata.minKey = 0;
                    metadata.maxKey = UINT64_MAX;
                }
                
                // Search in the data block with correct bounds
                return searchInBlock(fd, key, dataOffset, metadata.numRecords, metadata.minKey, metadata.maxKey);
            }
            throw std::runtime_error("Key not found in B-tree leaf");
        } else {
            // Internal node - find correct child
            size_t childIdx = 0;
            for (size_t i = 0; i < node.numKeys; i++) {
                if (key >= node.keys[i]) {
                    childIdx = i;
                } else {
                    break;
                }
            }
            
            if (childIdx < node.childOffsets.size()) {
                currentOffset = node.childOffsets[childIdx];
            } else {
                throw std::runtime_error("Invalid B-tree structure");
            }
        }
    }
}

/*
Performs B-tree scan to find all key-value pairs in range [start, end]
1. Read footer to get root offset and verify B-tree exists
2. Traverse B-tree to find starting leaf node
3. Scan sequentially through leaf nodes
4. For each leaf, scan corresponding data blocks
5. Continue until end key is exceeded
6. Add matching key-value pairs to result vector
*/
void SST::btreeScan(int fd, uint64_t start, uint64_t end, 
                   std::vector<std::pair<uint64_t, uint64_t>>& result) {
    // Get file size and read footer
    struct stat st;
    if (fstat(fd, &st) != 0) {
        throw std::runtime_error("Failed to stat SST file");
    }
    size_t fileSize = st.st_size;
    
    SSTFooter footer;
    if (pread(fd, &footer, sizeof(SSTFooter), fileSize - sizeof(SSTFooter)) != sizeof(SSTFooter)) {
        throw std::runtime_error("Failed to read footer");
    }
    
    if (!footer.hasBTree) {
        throw std::runtime_error("SST file does not have B-tree");
    }
    // Read all metadata for block sizes and ranges
    const size_t metadataSize = footer.numDataPages * sizeof(BlockMetadata);
    std::vector<BlockMetadata> metadataList(footer.numDataPages);
    if (pread(fd, metadataList.data(), metadataSize, footer.metadataStartOffset) != static_cast<ssize_t>(metadataSize)) {
        throw std::runtime_error("Failed to read metadata");
    }

    // Find starting leaf node
    uint64_t currentOffset = footer.rootOffset;
    
    // Traverse to leaf level
    while (true) {
        BTreeNode node = readBTreeNode(fd, currentOffset);
        if (node.isLeaf) {
            // At leaf level - scan this and subsequent leaf nodes
            while (true) {
                // Scan current leaf node's data blocks
                for (size_t i = 0; i < node.numKeys && i < node.childOffsets.size(); i++) {
                    // Find metadata for this block via offset
                    const uint64_t dataOffset = node.childOffsets[i];
                    size_t numRecords = 256; // default
                    uint64_t minKey = 0, maxKey = UINT64_MAX;
                    for (const auto& m : metadataList) {
                        if (m.offset == dataOffset) {
                            numRecords = static_cast<size_t>(m.numRecords);
                            minKey = m.minKey;
                            maxKey = m.maxKey;
                            break;
                        }
                    }
                    // Skip blocks definitely out of range by metadata
                    if (maxKey < start) {
                        continue;
                    }
                    if (minKey > end) {
                        return; // we've passed the range
                    }

                    bool shouldContinue = scanBlockSequentially(fd, dataOffset, numRecords, start, end, result);
                    if (!shouldContinue) {
                         return; // Exceeded end range
                    }
                }
                // Move to next leaf node if present
                if (node.nextLeafOffset == 0) {
                    return; // No more leaf nodes
                }
                currentOffset = node.nextLeafOffset;
                node = readBTreeNode(fd, currentOffset);
            }
        } else {
            // Internal node - find starting child
            size_t childIdx = 0;
            for (size_t i = 0; i < node.numKeys; i++) {
                if (start >= node.keys[i]) {
                    childIdx = i;
                } else {
                    break;
                }
            }
            if (childIdx < node.childOffsets.size()) {
                currentOffset = node.childOffsets[childIdx];
            } else {
                return; // No valid child
            }
        }
    }
}

/*
Overloaded get method with SearchMode parameter
1. Check SearchMode parameter
2. If BTREE_SEARCH, use btreeSearch method
3. If BINARY_SEARCH, use existing binarySearch method
4. Return result from chosen search method
Note we use BTREE_SEARCH by default
*/
uint64_t SST::get(uint64_t key, std::string SSTFileName, SearchMode mode) {
    int fd = open(SSTFileName.c_str(), O_RDONLY);
    if (fd < 0) {
        throw std::runtime_error("File not found");
    }
    
    try {
        uint64_t value;
        if (mode == BTREE_SEARCH) {
            value = btreeSearch(fd, key);
        } else {
            value = binarySearch(fd, key);
        }
        close(fd);
        return value;
    } catch (const std::runtime_error& e) {
        close(fd);
        throw std::runtime_error("Key not found in SST file");
    }
}

/*
Overloaded scan method with SearchMode parameter
1. Check SearchMode parameter
2. If BTREE_SEARCH, use btreeScan method
3. If BINARY_SEARCH, use existing scan method
4. Populate result vector with found key-value pairs
Default SearchMode is BTREE_SEARCH, see db.h
*/
 void SST::scan(uint64_t start, uint64_t end, std::vector<std::pair<uint64_t, uint64_t> > &result,   SearchMode mode ){
    // std::cout << "[DEBUG] SST::scan called for file " << SSTName << " with mode " << mode << std::endl;
    if (mode == BTREE_SEARCH) {
        int fd = open(SSTName.c_str(), O_RDONLY);
        if (fd < 0) {
            std::cerr << "Scan Failed to open SST file: " << SSTName << std::endl;
            return;
        }
        
        try {
            btreeScan(fd, start, end, result);
        } catch (const std::exception& e) {
            std::cerr << "B-tree scan failed: " << e.what() << std::endl;
        }
        
        close(fd);
    } else {
        // Use existing binary search scan
        binaryScan(start, end, result);
    }
}

/*
Get number of key and values in the SST file
*/
size_t SST::getRecordCount() const {
    return getRecordCount(SSTName);
}

/*
Get number of key and values in the SST file by filename
*/
size_t SST::getRecordCount(const std::string& filename) const {
    int fd = open(filename.c_str(), O_RDONLY);
    if (fd < 0) {
        throw std::runtime_error("Failed to open SST file: " + filename);
    }
    
    try {
        // Get file size
        struct stat st;
        if (fstat(fd, &st) != 0) {
            close(fd);
            throw std::runtime_error("Failed to stat SST file");
        }
        size_t fileSize = st.st_size;
        
        if (fileSize < sizeof(SSTFooter)) {
            close(fd);
            throw std::runtime_error("SST file too small to contain footer");
        }
        
        // Read footer
        SSTFooter footer;
        size_t footerOffset = fileSize - sizeof(SSTFooter);
        if (pread(fd, &footer, sizeof(SSTFooter), footerOffset) != sizeof(SSTFooter)) {
            close(fd);
            throw std::runtime_error("Failed to read footer");
        }
        
        // Method 1: Use dataOffset from footer (most efficient)
        if (footer.dataOffset > 0) {
            size_t totalRecords = footer.dataOffset / 16; // Each record is 16 bytes (8+8)
            close(fd);
            return totalRecords;
        }
        
        // Fallback: If dataOffset is 0, return 0 (empty file)
        close(fd);
        return 0;
        
    } catch (const std::exception& e) {
        close(fd);
        throw;
    }

}

/*
Load Bloom filter from SST file (lazy loading with buffer pool caching)
Bloom filters are page-aligned (4KB boundaries) and cached as METADATA_PAGE type.
Multiple pages may be needed for large Bloom filters.
*/
void SST::loadBloomFilter() const {
    if (bloomLoadAttempted) {
        return; // Already tried to load (successfully or not)
    }
    
    bloomLoadAttempted = true;
    
    // Open SST file
    int fd = open(SSTName.c_str(), O_RDONLY);
    if (fd < 0) {
        return; // Can't open file
    }
    
    // Read footer to check if Bloom exists
    size_t fileSize = lseek(fd, 0, SEEK_END);
    if (fileSize < sizeof(SSTFooter)) {
        close(fd);
        return;
    }
    
    SSTFooter footer;
    size_t footerOffset = fileSize - sizeof(SSTFooter);
    if (pread(fd, &footer, sizeof(SSTFooter), footerOffset) != sizeof(SSTFooter)) {
        close(fd);
        return;
    }
    
    // Check if Bloom filter exists
    if (!footer.hasBloom || footer.bloomByteLength == 0) {
        close(fd);
        return;
    }
    
    // Read Bloom filter data (may span multiple 4KB pages)
    // Store as raw bytes, properly handling buffer pool caching
    std::vector<uint8_t> bloomData(footer.bloomByteLength);
    size_t bytesRead = 0;
    const size_t PAGE_SIZE = 4096;
    
    // Read page by page, checking buffer pool first
    while (bytesRead < footer.bloomByteLength) {
        uint64_t pageOffset = footer.bloomOffset + bytesRead;
        size_t bytesToRead = std::min(PAGE_SIZE, footer.bloomByteLength - bytesRead);
        
        bool foundInCache = false;
        
        // Try buffer pool first (if available)
        if (bufferPool != nullptr) {
            keyTuple bloomTuple = std::make_tuple(SSTName, pageOffset, (uint64_t)0, (uint64_t)UINT64_MAX);
            Page outPage(bloomTuple, std::vector<std::pair<uint64_t,uint64_t>>(), 0, METADATA_PAGE);
            
            if (bufferPool->findPage(bloomTuple, outPage)) {
                // Found in buffer pool - extract raw bytes from pairs
                if (!outPage.data.empty()) {
                    // Data is stored as pairs - cast back to bytes
                    const uint8_t* pairBytes = reinterpret_cast<const uint8_t*>(outPage.data.data());
                    size_t availableBytes = outPage.data.size() * sizeof(std::pair<uint64_t, uint64_t>);
                    size_t copySize = std::min(bytesToRead, availableBytes);
                    std::memcpy(bloomData.data() + bytesRead, pairBytes, copySize);
                    foundInCache = true;
                }
            }
        }
        
        // If not in cache, read from disk
        if (!foundInCache) {
            if (pread(fd, bloomData.data() + bytesRead, bytesToRead, pageOffset) 
                != static_cast<ssize_t>(bytesToRead)) {
                close(fd);
                return;
            }
            
            // Add to buffer pool for future access
            if (bufferPool != nullptr) {
                keyTuple bloomTuple = std::make_tuple(SSTName, pageOffset, (uint64_t)0, (uint64_t)UINT64_MAX);
                
                // Store raw bytes as pairs - properly convert bytes to pair storage
                size_t numPairs = (bytesToRead + sizeof(std::pair<uint64_t, uint64_t>) - 1) / sizeof(std::pair<uint64_t, uint64_t>);
                std::vector<std::pair<uint64_t, uint64_t>> pageData(numPairs);
                
                // Copy bytes into pair storage (reinterpreting memory)
                std::memcpy(pageData.data(), bloomData.data() + bytesRead, bytesToRead);
                
                Page bloomPage(bloomTuple, std::move(pageData), numPairs, METADATA_PAGE);
                bufferPool->addPage(std::move(bloomPage));
            }
        }
        
        bytesRead += bytesToRead;
    }
    
    close(fd);
    
    // Deserialize Bloom filter
    cachedBloom = new BloomFilter();
    cachedBloom->deserialize(reinterpret_cast<const char*>(bloomData.data()), footer.bloomByteLength, 
                             footer.bloomBitCount, footer.bloomHashCount);
}

/*
Check if key may be present in SST using Bloom filter
Returns false if key is definitely not present, true if possibly present
*/
bool SST::mayContain(uint64_t key) const {
    // Lazy load Bloom filter on first access
    if (!bloomLoadAttempted) {
        loadBloomFilter();
    }
    
    // If no Bloom filter, assume key may be present
    if (!cachedBloom) {
        return true;
    }
    
    return cachedBloom->mayContain(key);
}

/*
Check if SST has a Bloom filter
*/
bool SST::hasBloomFilter() const {
    if (!bloomLoadAttempted) {
        loadBloomFilter();
    }
    return cachedBloom != nullptr;
}



