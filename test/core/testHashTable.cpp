#include "../includes/PageTable.h"
#include <cassert>
#include <iostream>
#include <unordered_map>
#include <map>

/*
Note: This test focuses on adding pages to the buffer pool and retrieving records.
Perform in step2 testing after implementing BufferPool methods.
*/


/*
Helper for constructing Page
*/
Page createPage(std::string fileName, uint64_t offset, std::vector<std::pair<uint64_t, uint64_t>> d) {
    keyTuple kt = std::make_tuple(fileName, offset, d.front().first, d.back().first);
    Page p(kt, d, d.size());
    return p;
}

/*
Construct vector with 256 records given key range
*/
std::vector<std::pair<uint64_t, uint64_t>> createDataVector(uint64_t startKey, uint64_t endKey) {
    std::vector<std::pair<uint64_t, uint64_t>> data;
    for (uint64_t key = startKey; key <= endKey; ++key) {
        data.emplace_back(key, key + 100); // value is key + 100
    }
    return data;
}
/*
Print the content of the buffer pool's hash table
*/
void printHashtableContent(BufferPool& bufferPool) {
    for (size_t i = 0; i < bufferPool.hashTable.size(); ++i) {
        if (!bufferPool.hashTable[i].empty()) {
            std::cout << "Index " << i << " has pages:" << std::endl;

            for (const Page& page : bufferPool.hashTable[i]) {
                std::cout 
                << "File Name: " << std::get<0>(page.tupleKey)
                << "  Page Offset: " << std::get<1>(page.tupleKey)
                << ", MinKey: " << std::get<2>(page.tupleKey)
                << ", MaxKey: " << std::get<3>(page.tupleKey)
                << ", NumRecords: " << page.numRecords << std::endl;
            }
        }
    }
}


/*
test adding pages to buffer pool and retrieving records ✅
The test:
1. create sample pages with 256 records each
2. add pages to buffer pool
3. verify pages are added correctly by checking size and printing content
4. retrieve specific records from each page and verify correctness
5. Lastly, check LRU order after accesses
*/

void testAddPageGetRecordBufferPool() {

    std::cout << "=== Test Adding Pages and Retrieving Records from Buffer Pool ===" << std::endl;
    BufferPool bufferPool(10);
    
    // Create sample pages, each with 256 records
    std::vector<std::pair<uint64_t, uint64_t>> data1 = createDataVector(1, 256);   
    std::vector<std::pair<uint64_t, uint64_t>> data2 = createDataVector(257, 512);   
    std::vector<std::pair<uint64_t, uint64_t>> data3 = createDataVector(513, 768);   
    Page page1 = createPage("sample_file_0.bin", 0, data1);
    Page page2 = createPage("sample_file_1.bin", 4096, data2);
    Page page3 = createPage("sample_file_2.bin", 8192, data3);
    
    // Add pages to buffer pool
    bufferPool.addPage(page1);
    bufferPool.addPage(page2);
    bufferPool.addPage(page3);

    // see buffer pool content
    assert(bufferPool.size == 3);

    // iterate through hash table and print content
    printHashtableContent(bufferPool);

    // test LRU order -> should be page3, page2, page1
    // create iterator that points to beginning of lruList
    auto it = bufferPool.lruList.begin();
    assert(*it == page3.tupleKey);
    ++it;
    assert(*it == page2.tupleKey);
    ++it;
    assert(*it == page1.tupleKey);

    std::cout << "✅ Pages added to buffer pool successfully." << std::endl;
    

    std::cout << "********Test record retrieval from buffer pool:**********" << std::endl;
    // Test retrieval
    try {
        uint64_t value = bufferPool.getRecordFromPage(page1.tupleKey, 2);

        assert(value == 102); // Expected: 102

        std::cout << "Value for key 2 in page1: " << value << std::endl; // Expected: 102

        value = bufferPool.getRecordFromPage(page2.tupleKey, 258);
        assert(value == 358); // Expected: 358
        std::cout << "Value for key 258 in page2: " << value << std::endl; // Expected: 358
        
        value = bufferPool.getRecordFromPage(page3.tupleKey, 513);
        assert(value == 613); // Expected: 613
        std::cout << "Value for key 513 in page3: " << value << std::endl; // Expected: 613


        // case to test LRU update
        value = bufferPool.getRecordFromPage(page2.tupleKey, 258);
        assert(value == 358); // Expected: 358

    } catch (const std::exception& e) {
        std::cerr << "Error during retrieval: " << e.what() << std::endl;
    }


    // test LRU order after access -> should be page2, page3, page1
    it = bufferPool.lruList.begin();
    assert(*it == page2.tupleKey); // page2 should now be most recently used
    ++it;
    assert(*it == page3.tupleKey);
    ++it;
    assert(*it == page1.tupleKey);

    std::cout << "************** Record retrieval test passed successfully ✅ ****************" << std::endl;


}

/*
Test eviction policy in buffer pool ✅
1. insert 10 pages to fill buffer pool
2. add 11th page to trigger eviction
3. verify LRU page is evicted and new page is added
*/
void testEvictionBufferPool(){

    std::cout << "\n=== Test Eviction in Buffer Pool ===" << std::endl;

     // Create sample pages, each with 256 records, create 10 pages to fill the buffer pool
    BufferPool bufferPool(10);
   
    // create vector list of pages
    for (int i = 1; i <= 10; ++i) {
        std::vector<std::pair<uint64_t, uint64_t>> data = createDataVector((i - 1) * 256 + 1, i * 256);
        Page page = createPage("sample_file_" + std::to_string(i - 1) + ".bin", (i - 1) * 4096, data);
        bufferPool.addPage(page);
    }

    // Before eviction
    std::cout << "********Buffer Pool Content Before Eviction:**********" << std
::endl;
    printHashtableContent(bufferPool);


    // add the 11th page, check if eviction occurs
    std::vector<std::pair<uint64_t, uint64_t>> data11 = createDataVector(2561, 2816);
    Page page11 = createPage("sample_file_10.bin", 40960, data11);
    bufferPool.addPage(page11); // eviction should occur here

    std::cout << "********Buffer Pool Content After Eviction:**********" << std::endl;
    printHashtableContent(bufferPool);

    // check size remains 10
    assert(bufferPool.size == 10);

    // check if LRU evicted the first page
    auto it = bufferPool.lruList.begin();
    assert(*it != std::make_tuple("sample_file_0.bin", 0, 1, 256)); // first page should be evicted

    // check the recently added page is in the buffer pool
    bool foundPage11 = false;
    for (const Page& page : bufferPool.hashTable[bufferPool.hashKeyToIndex(&page11.tupleKey)]) {
         std::cout << "Comparing: " << std::get<0>(page.tupleKey) << " vs " << std::get<0>(page11.tupleKey) << std::endl;
        if (page.tupleKey == page11.tupleKey) {
            foundPage11 = true;
            break;
    }

   
}
 assert(foundPage11);
// print buffer pool content after eviction
printHashtableContent(bufferPool);
    std::cout << "************* Eviction test passed successfully ✅ *************" << std::endl;
}

// test if key not found throws exception
void testKeyNotFoundBufferPool(){
    std::cout << "\n=== Test Key Not Found in Buffer Pool ===" << std::endl;

    BufferPool bufferPool(10);

    // create and add a sample page
    std::vector<std::pair<uint64_t, uint64_t>> data = createDataVector(1, 256);
    Page page = createPage("sample_file.bin", 0, data);
    bufferPool.addPage(page);

    // try to get a key that doesn't exist
    try {
        uint64_t value = bufferPool.getRecordFromPage(page.tupleKey, 300); // key 300 does not exist
        assert(false); // should not reach here
    } catch (const std::exception& e) {
        std::cout << "✅ Correctly threw exception for missing key: " << e.what() << std::endl;
    }

    std::cout << "******** Key not found test passed ✅ ********" << std::endl;
}

void testAnotherBufferPoolSize() {
    std::cout << "\n=== Test Buffer Pool Size Function ===" << std::endl;

    BufferPool bufferPool(3);

    // Initially size should be 0
    assert(bufferPool.getSize() == 0);
    std::cout << "Initial size correct: " << bufferPool.getSize() << std::endl;

    // Add pages and check size
    for (int i = 0; i < 3; ++i) {
        std::cout << "\nAdding page " << i + 1 << std::endl;
        std::vector<std::pair<uint64_t, uint64_t>> data = createDataVector(i * 256 + 1, (i + 1) * 256);
        std::cout << "Data vector created for page " << i + 1 << std::endl;
        Page page = createPage("file_" + std::to_string(i) + ".bin", i * 4096, data);
        bufferPool.addPage(page);
        std::cout << "Page " << i + 1 << " added to buffer pool." << std::endl;
        assert(bufferPool.getSize() == i + 1);
        std::cout << "Size after adding page " << i + 1 << ": " << bufferPool.getSize() << std::endl;
    }
 
    // Add more pages to exceed capacity and trigger eviction
    for (int i = 3; i < 7; ++i) {
        std::vector<std::pair<uint64_t, uint64_t>> data = createDataVector(i * 256 + 1, (i + 1) * 256);
        Page page = createPage("file_" + std::to_string(i) + ".bin", i * 4096, data);
        bufferPool.addPage(page);
        // Size should not exceed capacity
        assert(bufferPool.getSize() == 3);
        std::cout << "Size after adding page " << i + 1 << ": " << bufferPool.getSize() << std::endl;

        // keep check if least recently used page is evicted
        if (i == 3) {
            // after adding 4th page, first page should be evicted
            auto it = bufferPool.lruList.begin();
            assert(*it != std::make_tuple("file_0.bin", 0, 1, 256)); // first page should be evicted
        }
        // after adding 5th page, second page should be evicted
        if (i == 4) {
            auto it = bufferPool.lruList.begin();
            assert(*it != std::make_tuple("file_1.bin", 4096,
                257, 512)); // second page should be evicted
        }

        // after adding 6th page, third page should be evicted
        if (i == 5) {
            auto it = bufferPool.lruList.begin();
            assert(*it != std::make_tuple("file_2.bin", 8192,
                513, 768)); // third page should be evicted
            }
        

        // after adding 7th page, fourth page should be evicted
        if (i == 6) {
            auto it = bufferPool.lruList.begin();
            assert(*it != std::make_tuple("file_3.bin", 12288,
                769, 1024)); // fourth page should be evicted
        }

    
    }

    printHashtableContent(bufferPool);
    std::cout << "******** Buffer pool size function test passed ✅ ********" << std::endl;

    
}




/*
Handle error if empty buffer pool on getRecordFromPage
*/

void testEmptyBufferPoolGetRecord(){
    std::cout << "\n=== Test Get Record from Empty Buffer Pool ===" << std::endl;

    BufferPool bufferPool(10);

    // try to get a key from empty buffer pool
    try {
        uint64_t value = bufferPool.getRecordFromPage(std::make_tuple("non_existent_file.bin", 0, 1, 256), 50); // buffer pool is empty
        assert(false); // should not reach here
    } catch (const std::exception& e) {
        std::cout << "✅ Correctly threw exception for empty buffer pool: " << e.what() << std::endl;
    }

    std::cout << "******** Empty buffer pool get record test passed ✅ ********" << std::endl;
}

// Print histogram: bucket size -> number of buckets with that size
void printBucketSizeHistogram(const BufferPool& bufferPool) {
    std::map<size_t, size_t> bucketSizeCount; // bucket size -> count

    for (const auto& bucket : bufferPool.hashTable) {
        size_t sz = bucket.size();
        bucketSizeCount[sz]++;
    }

    std::cout << "=== Bucket Size Histogram ===" << std::endl;
    for (const auto& [bucketSize, count] : bucketSizeCount) {
        std::cout << "Buckets with size " << bucketSize << ": " << count << std::endl;
    }
}

/*

*/
void testLargeBufferPoolAndSeeIfNotMuchChaining(){
    std::cout << "\n=== Test Large Buffer Pool to Minimize Chaining ===" << std::endl;

    BufferPool bufferPool(5000); // larger buffer pool

    for (int i = 0; i < 100000; ++i) {
        std::vector<std::pair<uint64_t, uint64_t>> data = createDataVector(i * 256 + 1, (i + 1) * 256);
        Page page = createPage("./DBNAME/SST_" + std::to_string(i) + ".bin", i * 4096, data);
        bufferPool.addPage(page);
    }

    // Check chaining
    int chainedPagesCount = 0;
    for (const auto& bucket : bufferPool.hashTable) {
        if (bucket.size() > 1) {
            chainedPagesCount += bucket.size() - 1; // count extra pages in chain
        }
    }

    printBucketSizeHistogram(bufferPool);

    std::cout << "Total chained pages in large buffer pool: " << chainedPagesCount << std::endl;
    assert(chainedPagesCount < 2000); // expect less than 2000 chained pages

    std::cout << "******** Large buffer pool chaining test passed ✅ ********" << std::endl;
}




int main() {
    testAddPageGetRecordBufferPool();
    testEvictionBufferPool();
    testKeyNotFoundBufferPool();
    testEmptyBufferPoolGetRecord();
    testAnotherBufferPoolSize();
    testLargeBufferPoolAndSeeIfNotMuchChaining();
    return 0;

}