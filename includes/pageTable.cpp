#include "PageTable.h"
#include "MurmurHash.h"

/*
Hash Key to index 
keyTuple - Tuple(file name, offset, min_key, max_key)
*/
size_t BufferPool::hashKeyToIndex(const keyTuple* keyTuplePtr) {
    // Input validation
    if (!keyTuplePtr) {
        throw std::invalid_argument("keyTuplePtr cannot be null");
    }
    
    uint64_t hash[2];
    
    const std::string& fileName = std::get<0>(*keyTuplePtr);
    uint64_t offset = std::get<1>(*keyTuplePtr);
    uint64_t minKey = std::get<2>(*keyTuplePtr);
    uint64_t maxKey = std::get<3>(*keyTuplePtr);
    
    // Validate fileName is not empty
    if (fileName.empty()) {
        throw std::invalid_argument("fileName cannot be empty");
    }
    
    // Calculate total size needed
    size_t totalSize = fileName.size() + sizeof(offset) + sizeof(minKey) + sizeof(maxKey);
    
    // Use stack buffer for small sizes, heap for large
    // unique_ptr automatically free memory, no need to manually delete
    std::unique_ptr<uint8_t[]> heapBuffer;
    uint8_t stackBuffer[256];
    uint8_t* buffer;
    
    if (totalSize <= sizeof(stackBuffer)) {
        buffer = stackBuffer;
    } else {
        heapBuffer = std::make_unique<uint8_t[]>(totalSize);
        if (!heapBuffer) {
            throw std::bad_alloc();
        }
        // setting the buffer pointer to heap memory
        buffer = heapBuffer.get();
    }
    
    // Copy data into buffer with bounds checking
    size_t pos = 0;
    
    // Copy filename
    memcpy(buffer + pos, fileName.data(), fileName.size());
    pos += fileName.size();
    
    // Copy integers in consistent byte order (little-endian)
    memcpy(buffer + pos, &offset, sizeof(offset));
    pos += sizeof(offset);
    
    memcpy(buffer + pos, &minKey, sizeof(minKey));
    pos += sizeof(minKey);
    
    memcpy(buffer + pos, &maxKey, sizeof(maxKey));
    
    // Hash the entire buffer
    // 42 is an arbitrary seed value
    MurmurHash3_x64_128(buffer, totalSize, 42, hash);
    
    // Use both hash values for better distribution
    return (hash[0] ^ (hash[1] >> 32)) % this->capacity;
}

/*
Add a new page to the buffer pool
*/
void BufferPool::addPage(Page&& page) {
    // Evict page if needed
    evictPageIfNeeded();
    
    int64_t index = hashKeyToIndex(&page.tupleKey);
    
    if (index < 0 || static_cast<size_t>(index) >= hashTable.size()) {
        std::cerr << "ERROR: Index out of bounds!" << std::endl;
        return;
    }
    
    // Avoid adding duplicate pages with same file and offset
    const std::string &fileName = std::get<0>(page.tupleKey);
    uint64_t offset = std::get<1>(page.tupleKey);
    bool existed = false;
    for (Page &p : hashTable[index]) {
        const keyTuple &tk = p.tupleKey;
        if (std::get<0>(tk) == fileName && std::get<1>(tk) == offset) {
            // Update existing page (replace contents)
            p = std::move(page);
            // Remove any existing LRU entries that match file+offset (tuple may have changed)
            for (auto it = lruList.begin(); it != lruList.end(); ) {
                if (std::get<0>(*it) == fileName && std::get<1>(*it) == offset) {
                    it = lruList.erase(it);
                } else {
                    ++it;
                }
            }
            // Push new tuple to front
            lruList.push_front(p.tupleKey);
            existed = true;
            break;
        }
    }
    if (!existed) {
        // Add page to hash table at computed index
        hashTable[index].push_back(std::move(page));
        // LRU
        lruList.push_front(hashTable[index].back().tupleKey);
        size++; // increment size
    }
   
}

/*
Clear all pages from the buffer pool (empties cache and LRU list).
*/
void BufferPool::clear() {
    for (auto& bucket : hashTable) {
        bucket.clear();
    }
    lruList.clear();
    size = 0;
}

// Overload to accept lvalue Page by making a local copy and moving into the main implementation
void BufferPool::addPage(const Page& page) {
    Page copy = page; // copy (small in tests; production paths use rvalue to avoid copies)
    addPage(std::move(copy));
}

/*
Move page to front of LRU list when accessed
*/
void BufferPool::movePageToFrontLRU(keyTuple targetKey) {
    // find keyTuple in lruList
    auto it = std::find(lruList.begin(), lruList.end(), targetKey);
    if (it != lruList.end()) {
        lruList.erase(it);
        lruList.push_front(targetKey);
    }
}

/*
Evict least recently used page if buffer pool is full
*/
void BufferPool::evictPageIfNeeded() {
    if (size >= capacity) {
        // evict least recently used page
        keyTuple lruPageKey = lruList.back();
        lruList.pop_back();
        // find the correct hash table bucket and remove the page with matching tuple key
        hashTable[hashKeyToIndex(&lruPageKey)].remove_if(
            [&](const Page& page) {
                return page.tupleKey == lruPageKey;
            }
        );
        size--;
    }
}

/*
Find record from pages in buffer pool by recent use (LRU)
*/
uint64_t BufferPool::findRecordFromPageByRecentUse(uint64_t key){
    // Iterate through LRU (since LRU tracks recency, we check most recent first)
    for (const keyTuple& pageKey : lruList) {
        // first check if key is within min and max key range
        uint64_t minKey = std::get<2>(pageKey);
        uint64_t maxKey = std::get<3>(pageKey);
        if (key < minKey || key > maxKey) {
            // key not in this page range, skip
            continue;
        }
        // else key in range
        size_t index = hashKeyToIndex(&pageKey);
        // found in buffer pool
        for (const Page& page : hashTable[index]) {
            keyTuple hashKey = page.tupleKey;

            // check min and max key again of the page
            uint64_t pMinKey = std::get<2>(hashKey);
            uint64_t pMaxKey = std::get<3>(hashKey);
            if (key < pMinKey || key > pMaxKey) {
                // key not in this page range, skip
                continue;
            }
            // search inner page, if key equal then return the value
            auto it = std::lower_bound(page.data.begin(), page.data.end(), std::make_pair(key, uint64_t(0)), // compare only by key, uint64_t(0
                [](const std::pair<uint64_t, uint64_t>& a, const std::pair<uint64_t, uint64_t>& b) {
                    return a.first < b.first; // ensure we compare only the key part
                });
            if (it != page.data.end() && it->first == key) {
                // found key
                uint64_t value = it->second;
                movePageToFrontLRU(hashKey); // update LRU
                return value; // find the value
            } 
            // else, continue searching
            continue;

        }
    
    }
    // Key not found in any page
    throw std::runtime_error("Key not found in buffer pool");
}

/*
Get record from specific page in buffer pool
More as a testing method
*/
uint64_t BufferPool::getRecordFromPage(keyTuple pageTuple, uint64_t key) {
    // hash to find index in hash table
    // pageTable(murmurHash(fileName) % HASH_TABLE_CAPACITY)
    size_t index = hashKeyToIndex(&pageTuple);
  
    // since we may have chaining, iterate through list at index
    for (const Page& page : hashTable[index]) {
        keyTuple hashKey = page.tupleKey;
        uint64_t minKey = std::get<2>(hashKey);
        uint64_t maxKey = std::get<3>(hashKey);
            // Need to check if this is the correct page
            if (key >= minKey && key <= maxKey) {
                // search inner page, if key equal then return the value
                // lower_bound find the find position in the vector where key <= target key
                
                auto it = std::lower_bound(page.data.begin(), page.data.end(), std::make_pair(key, uint64_t(0)), // compare only by key, uint64_t(0) is dummy value
                    [](const std::pair<uint64_t, uint64_t>& a, const std::pair<uint64_t, uint64_t>& b) {
                        return a.first < b.first; // ensure we compare only the key part
                    });
                if (it != page.data.end() && it->first == key) {
                    // found key
                    uint64_t value = it->second;
                    movePageToFrontLRU(hashKey); // update LRU
                    // return or print value
                    return value; // find the value
                } 
                // else, continue searching
                break; // exit loop after checking the relevant page
            }else{
                // not the correct page, continue searching
                std::cout << "Key not in this page range, trying next page..." << std::endl;
                // print keyTuple
                std::cout << "Page Tuple: ("
                          << std::get<0>(hashKey) << ", "
                          << std::get<1>(hashKey) << ", "
                          << std::get<2>(hashKey) << ", "
                          << std::get<3>(hashKey) << ")" << std::endl;
                continue;
            }

    }
    // Key not found in any page
    throw std::runtime_error("Key not found in buffer pool");
}

int BufferPool::getSize() {
    return size;
}

/*
 Find a page by exact tuple key. If found, copy into outPage and return true.
*/
bool BufferPool::findPage(const keyTuple& pageTuple, Page &outPage) {
    try {
        // Search within the hashed bucket for efficiency and safety
        size_t index = hashKeyToIndex(&pageTuple);
        const std::string &fileName = std::get<0>(pageTuple);
        uint64_t offset = std::get<1>(pageTuple);
        for (const Page &page : hashTable[index]) {
            const keyTuple &tk = page.tupleKey;
            if (std::get<0>(tk) == fileName && std::get<1>(tk) == offset) {
                outPage = page; // copy
                movePageToFrontLRU(tk);
                return true;
            }
        }
        return false;
    } catch (...) {
        return false;
    }
}
