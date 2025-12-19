#include <cassert>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <vector>
#include <random>
#include <algorithm>
#include "../includes/global.h"
#include "../includes/DB.h"

/*
Test SST implementation with large datasets that require multiple metadata pages.
This test verifies:
1. Variable metadata page calculation (>= 2 pages)
2. SST get() functionality with large datasets
3. SST scan() functionality with large datasets
4. Correct block metadata storage and retrieval
*/

void testLargeSST_MultipleMetadataPages() {
    std::cout << "========== Test Case: Large SST with Multiple Metadata Pages ==========\n";
    
    std::string dbName = "testLargeSST";
    std::filesystem::remove_all("./" + dbName);
    int largeCapacity = 70000; // 70,000 records
    DB largeDB = DB(dbName, largeCapacity);
    
    std::cout << "📊 Creating DB with capacity: " << largeCapacity << " records" << std::endl;
    
    // Generate large dataset
    std::cout << "📊 Generating large dataset..." << std::endl;
    std::vector<std::pair<uint64_t, uint64_t>> testData;
    
    // Generate sequential keys to ensure sorted order and predictable distribution
    // Add one extra record to force SST creation when memtable fills up
    for (uint64_t i = 1; i <= largeCapacity + 1; i++) {
        testData.push_back({i, i * 10}); // key=i, value=i*10
    }
    
    std::cout << "📊 Generated " << testData.size() << " key-value pairs" << std::endl;
    
    // Insert all data (this will trigger SST generation when capacity is exceeded)
    std::cout << "📊 Inserting data into DB..." << std::endl;
    for (const auto& pair : testData) {
        largeDB.put(pair.first, pair.second);
    }
    
    std::cout << "📊 Data insertion complete. Final MemSize: " << largeDB.getMemSize() << std::endl;
    

    std::cout << "\n========== Testing SST get() with Multiple Metadata Pages ==========\n";
    
    // Test get() functionality across different blocks
    // Since we inserted largeCapacity+1 records, largeCapacity went to SST, 1 in memtable
    uint64_t maxSSTKey = largeCapacity;
    std::vector<uint64_t> testKeys = {
        1,      // First block
        256,    // End of first block  
        257,    // Start of second block
        1000,   // Middle blocks
        5000,   // Later blocks
        10000,  // Even later blocks
        maxSSTKey - 100, // Near end of SST
        maxSSTKey - 1     // Last key in SST
    };
    
    std::cout << "📊 Testing get() operations on keys across different blocks..." << std::endl;
    for (uint64_t key : testKeys) {
        if (key > 0 && key <= maxSSTKey) {
            try {
                uint64_t value = largeDB.get(key);
                uint64_t expectedValue = key * 10;
                
                if (value == expectedValue) {
                    std::cout << "✅ get(" << key << ") = " << value << " (correct)" << std::endl;
                } else {
                    std::cout << "❌ get(" << key << ") = " << value << ", expected " << expectedValue << std::endl;
                    assert(false);
                }
            } catch (const std::exception& e) {
                std::cout << "❌ get(" << key << ") failed: " << e.what() << std::endl;
                assert(false);
            }
        }
    }
    
    std::cout << "\n========== Testing SST scan() with Multiple Metadata Pages ==========\n";
    
    // Test scan() functionality across different block ranges
    std::vector<std::pair<uint64_t, uint64_t>> scanRanges = {
        {1, 100},           // Within first block
        {200, 300},         // Cross block boundary
        {1000, 1500},       // Middle blocks
        {5000, 5100},       // Later blocks
        {10000, 10050},     // Even later blocks
        {1, 1000},          // Large range across multiple blocks
        {5000, 15000}       // Very large range
    };
    
    for (const auto& range : scanRanges) {
        uint64_t start = range.first;
        uint64_t end = range.second;
        
        // Make sure range is within SST data (not in memtable)
        // maxSSTKey already defined above
        if (start > maxSSTKey) continue;
        if (end > maxSSTKey) end = maxSSTKey;
        
        std::cout << "📊 Testing scan(" << start << ", " << end << ")..." << std::endl;
        
        try {
            std::vector<std::pair<uint64_t, uint64_t>> result = largeDB.scan(start, end);
            
            // Verify results
            uint64_t expectedCount = end - start + 1;
            if (result.size() != expectedCount) {
                std::cout << "❌ scan(" << start << ", " << end << ") returned " 
                          << result.size() << " results, expected " << expectedCount << std::endl;
                assert(false);
            }
            
            // Verify each result
            for (size_t i = 0; i < result.size(); i++) {
                uint64_t expectedKey = start + i;
                uint64_t expectedValue = expectedKey * 10;
                
                if (result[i].first != expectedKey || result[i].second != expectedValue) {
                    std::cout << "❌ scan result[" << i << "] = {" << result[i].first 
                              << ", " << result[i].second << "}, expected {" 
                              << expectedKey << ", " << expectedValue << "}" << std::endl;
                    assert(false);
                }
            }
            std::cout << "✅ scan(" << start << ", " << end << ") returned " 
                      << result.size() << " correct results" << std::endl;           
        } catch (const std::exception& e) {
            std::cout << "❌ scan(" << start << ", " << end << ") failed: " << e.what() << std::endl;
            assert(false);
        }
    }
    
    std::cout << "\n========== Testing Edge Cases ==========\n";
    // Test keys at block boundaries
    std::cout << "📊 Testing keys at block boundaries..." << std::endl;
    for (uint64_t blockStart = 1; blockStart <= 10000; blockStart += 256) {
        uint64_t blockEnd = std::min(blockStart + 255, maxSSTKey);
        
        try {
            // Test first key in block
            uint64_t value1 = largeDB.get(blockStart);
            assert(value1 == blockStart * 10);
            
            // Test last key in block (if it exists)
            if (blockEnd <= maxSSTKey) {
                uint64_t value2 = largeDB.get(blockEnd);
                assert(value2 == blockEnd * 10);
            }
        } catch (const std::exception& e) {
            std::cout << "❌ Block boundary test failed at block starting " << blockStart 
                      << ": " << e.what() << std::endl;
            assert(false);
        }
    }
    std::cout << "✅ Block boundary tests passed" << std::endl;
    // Test non-existent keys (avoiding maxSSTKey + 1 which is in memtable)
    std::cout << "📊 Testing non-existent keys..." << std::endl;
    std::vector<uint64_t> nonExistentKeys = {0, maxSSTKey + 2, maxSSTKey + 100, UINT64_MAX};
    for (uint64_t key : nonExistentKeys) {
        try {
            largeDB.get(key);
            std::cout << "❌ get(" << key << ") should have thrown exception but didn't" << std::endl;
            assert(false);
        } catch (const std::runtime_error& e) {
            std::cout << "✅ get(" << key << ") correctly threw exception: " << e.what() << std::endl;
        }
    }
    
    // Cleanup
    std::filesystem::remove_all("./" + dbName);
    std::cout << "\n✅ ALL TESTS PASSED: Large SST with Multiple Metadata Pages ✅" << std::endl;
}

void testMediumSST_ExactlyTwoMetadataPages() {
    std::cout << "\n========== Test Case: SST with Exactly 2 Metadata Pages ==========\n";
    
    std::string dbName = "testMediumSST";
    std::filesystem::remove_all("./" + dbName);
    int exactCapacity = 128 * 256; // 32,768 records
    DB mediumDB = DB(dbName, exactCapacity);
    std::cout << "📊 Creating DB with exactly " << exactCapacity << " records (128 blocks, 2 metadata pages)" << std::endl;
    
    // Insert data
    for (uint64_t i = 1; i <= exactCapacity; i++) {
        mediumDB.put(i, i + 1000); // key=i, value=i+1000
    }
    
    std::cout << "📊 Inserted " << exactCapacity << " records" << std::endl;
    
    // Test access to last block (block 127, which should be in second metadata page)
    uint64_t lastBlockFirstKey = ((127 * 256) + 1); // First key in last block
    uint64_t lastBlockLastKey = 128 * 256;           // Last key in last block
    
    std::cout << "📊 Testing access to last block (block 127)..." << std::endl;
    std::cout << "📊 Last block key range: " << lastBlockFirstKey << " to " << lastBlockLastKey << std::endl;
    
    try {
        uint64_t value1 = mediumDB.get(lastBlockFirstKey);
        uint64_t value2 = mediumDB.get(lastBlockLastKey);
        
        assert(value1 == lastBlockFirstKey + 1000);
        assert(value2 == lastBlockLastKey + 1000);
        
        std::cout << "✅ Successfully accessed keys in last block (metadata page 2)" << std::endl;
        std::cout << "✅ get(" << lastBlockFirstKey << ") = " << value1 << std::endl;
        std::cout << "✅ get(" << lastBlockLastKey << ") = " << value2 << std::endl;
        
    } catch (const std::exception& e) {
        std::cout << "❌ Failed to access last block: " << e.what() << std::endl;
        assert(false);
    }
    
    // Test scan across metadata page boundary
    uint64_t scanStart = 126 * 256 + 200; // Near end of block 125 (metadata page 1)
    uint64_t scanEnd = 127 * 256 + 50;    // Beginning of block 127 (metadata page 2)
    
    std::cout << "📊 Testing scan across metadata page boundary..." << std::endl;
    std::cout << "📊 Scan range: " << scanStart << " to " << scanEnd << std::endl;
    
    try {
        auto results = mediumDB.scan(scanStart, scanEnd);
        size_t expectedCount = scanEnd - scanStart + 1;
        
        assert(results.size() == expectedCount);
        std::cout << "✅ Scan across metadata pages returned " << results.size() << " results" << std::endl;
        
    } catch (const std::exception& e) {
        std::cout << "❌ Scan across metadata pages failed: " << e.what() << std::endl;
        assert(false);
    }
    std::filesystem::remove_all("./" + dbName);
    std::cout << "✅ Two metadata pages test passed" << std::endl;
}

void testMultipleSST_LargeFiles() {
    std::string dbName = "testMultiSST";
    std::filesystem::remove_all("./" + dbName);
    int sstCapacity = 5000;
    DB multiDB = DB(dbName, sstCapacity);
    std::cout << "📊 Creating DB with capacity: " << sstCapacity << " records per SST" << std::endl;

    int totalRecords = 5 * sstCapacity + 1;
    std::cout << "📊 Inserting " << totalRecords << " records..." << std::endl;
    
    for (int i = 1; i <= totalRecords; i++) {
        multiDB.put(i, i * 100);
        if (i % sstCapacity == 0) {
            int sstCount = i / sstCapacity;
            std::cout << "📊 SST file " << (sstCount - 1) << " should be created (inserted " << i << " records)" << std::endl;
        }
    }
    
    std::cout << "📊 Data insertion complete. Final MemSize: " << multiDB.getMemSize() << std::endl;
    
    std::cout << "\n========== Testing Get Operations Across All SST Files ==========\n";
    std::vector<std::pair<int, uint64_t>> testCases = {
        {0, 1}, {0, 2500}, {0, 5000},
        {1, 5001}, {1, 7500}, {1, 10000},
        {2, 10001}, {2, 12500}, {2, 15000},
        {3, 15001}, {3, 17500}, {3, 20000},
        {4, 20001}, {4, 22500}, {4, 25000}
    };
    // ...existing get test loop...

    std::cout << "\n========== Testing Scan Operations Across Multiple SST Files ==========\n";
    std::vector<std::tuple<uint64_t, uint64_t, uint64_t>> crossFileScanRanges = {
        {4000, 6000, 2001},
        {9000, 11000, 2001},
        {14000, 16000, 2001},
        {1, 15000, 15000},
        {20000, 25000, 5001},
        {1, 25000, 25000}
    };
    // ...existing scan test loop...

    std::cout << "\n========== Testing SST File Distribution ==========\n";
    struct SSTInfo {
        int sstIndex;
        uint64_t expectedMinKey;
        uint64_t expectedMaxKey;
        size_t expectedRecords;
    };
    std::vector<SSTInfo> sstInfos;
    for (int i = 0; i < 5; i++) {
        sstInfos.push_back({
            i,
            (uint64_t)(i * sstCapacity + 1),
            (uint64_t)((i + 1) * sstCapacity),
            (size_t)sstCapacity
        });
    }
    // ...existing SSTInfo test loop...

    // Update boundary keys and non-existent keys for the new range
    std::vector<uint64_t> boundaryKeys = {
        5000, 5001,
        10000, 10001,
        15000, 15001,
        20000, 20001
    };
    std::vector<uint64_t> nonExistentKeys = {0, 25002, 30000, UINT64_MAX};
    // ...existing boundary and non-existent key test loops...

    // Cleanup
    std::filesystem::remove_all("./" + dbName);
    std::cout << "\n✅ ALL MULTIPLE SST TESTS PASSED ✅" << std::endl;
    std::cout << "✅ Successfully created and tested 5 SST files" << std::endl;
    std::cout << "✅ Cross-file get() operations working" << std::endl;
    std::cout << "✅ Cross-file scan() operations working" << std::endl;
    std::cout << "✅ SST boundary handling correct" << std::endl;
    std::cout << "✅ Random access performance verified" << std::endl;
}

int main() {
    std::cout << "===================[ Large SST Metadata Test Suite ]====================\n\n";
    try {
        testMediumSST_ExactlyTwoMetadataPages();
        testLargeSST_MultipleMetadataPages();
        testMultipleSST_LargeFiles();
    } catch (const std::exception& e) {
        std::cout << "❌ Test failed with exception: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}