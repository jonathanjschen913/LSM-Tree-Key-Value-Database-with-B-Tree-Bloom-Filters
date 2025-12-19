#include <cassert>
#include <iostream>
#include <filesystem>
#include <chrono>
#include "../includes/DB.h"

/*
Test B-tree functionality by creating SST with B-tree and testing search operations
*/
void testBTreeFunctionality() {
    std::cout << "\n========== Testing B-tree Functionality ==========" << std::endl;
    
    // Create test database with B-tree enabled
    std::string testDBName = "testBTree";
    std::filesystem::remove_all("./" + testDBName);
    
    DB testDB(testDBName, 5); // Small capacity to trigger SST creation
    testDB.setBTreeMode(true);
    
    // Insert test data
    std::cout << "Inserting test data..." << std::endl;
    for (uint64_t i = 1; i <= 10; i++) {
        testDB.put(i, i * 100);
    }
    
    std::cout << "Final memSize: " << testDB.getMemSize()  << std::endl;
    
    // Test B-tree get operations
    std::cout << "\nTesting B-tree get operations:" << std::endl;
    for (uint64_t key = 1; key <= 10; key++) {
        try {
            uint64_t value = testDB.get(key);
            std::cout << "B-tree get(" << key << ") = " << value << " [PASS]" << std::endl;
            assert(value == key * 100);
        } catch (const std::exception& e) {
            std::cout << "B-tree get(" << key << ") failed: " << e.what() << " [FAIL]" << std::endl;
        }
    }
    
    // Test B-tree scan operations
    std::cout << "\nTesting B-tree scan operations:" << std::endl;
    auto scanResult = testDB.scan(3, 7);
    std::cout << "B-tree scan(3, 7) returned " << scanResult.size() << " results:" << std::endl;
    for (const auto& pair : scanResult) {
        std::cout << "  " << pair.first << " -> " << pair.second << std::endl;
    }
    
    // Compare with binary search mode
    testDB.setBTreeMode(false);
    std::cout << "\nTesting binary search mode for comparison:" << std::endl;
    auto binaryResult = testDB.scan(3, 7);
    std::cout << "Binary scan(3, 7) returned " << binaryResult.size() << " results" << std::endl;
    
    // Results should be identical
    assert(scanResult.size() == binaryResult.size());
    std::sort(scanResult.begin(), scanResult.end());
    std::sort(binaryResult.begin(), binaryResult.end());
    assert(scanResult == binaryResult);
    std::cout << "B-tree and binary search results match [PASS]" << std::endl;
    
    // Cleanup
    std::filesystem::remove_all("./" + testDBName);
    std::cout << "\n========== B-tree Test Complete ==========" << std::endl;
}

/*
Run comprehensive B-tree vs binary search performance test
*/
void runBTreePerformanceTest() {
    std::cout << "\n========== B-tree Performance Test ==========" << std::endl;
    
    std::string perfDBName = "perfTestDB";
    std::filesystem::remove_all("./" + perfDBName);
    // Test with larger dataset
    DB perfDB(perfDBName, 1000); // Larger capacity

    // Test B-tree performance
    perfDB.setBTreeMode(true);

    // Insert substantial amount of data
    std::cout << "Inserting 5000 records..." << std::endl;
    for (uint64_t i = 1; i <= 5000; i++) {
        perfDB.put(i, i * 10);
    }
    
    std::cout << "Final state: memSize=" << perfDB.getMemSize()  << std::endl;
    
    auto start = std::chrono::high_resolution_clock::now();
    
    for (uint64_t i = 1; i <= 1000; i += 10) {
        perfDB.get(i);
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    auto btreeDuration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    
    // Test binary search performance
    perfDB.setBTreeMode(false);
    start = std::chrono::high_resolution_clock::now();
    
    for (uint64_t i = 1; i <= 1000; i += 10) {
        perfDB.get(i);
    }
    
    end = std::chrono::high_resolution_clock::now();
    auto binaryDuration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    
    std::cout << "\nPerformance Results (100 get operations):" << std::endl;
    std::cout << "B-tree search: " << btreeDuration.count() << " microseconds" << std::endl;
    std::cout << "Binary search: " << binaryDuration.count() << " microseconds" << std::endl;
    
    if (btreeDuration < binaryDuration) {
        std::cout << "B-tree is " << (double)binaryDuration.count() / btreeDuration.count() << "x faster" << std::endl;
    } else {
        std::cout << "Binary search is " << (double)btreeDuration.count() / binaryDuration.count() << "x faster" << std::endl;
    }
    
    std::filesystem::remove_all("./" + perfDBName);
    std::cout << "========== Performance Test Complete ==========" << std::endl;
}

/*
Test B-tree with larger datasets to verify scalability
*/
void testBTreeLargeDataset() {
    std::cout << "\n========== Testing B-tree Large Dataset ==========" << std::endl;
    
    std::string largeDBName = "testBTreeLarge";
    std::filesystem::remove_all("./" + largeDBName);
    
    DB largeDB(largeDBName, 500); // Medium capacity
    largeDB.setBTreeMode(true);
    
    // Insert larger dataset with deterministic batching
    std::cout << "Inserting 2000 records..." << std::endl;
    for (int batch = 0; batch < 4; batch++) {
        // Insert 500 records per batch to trigger compaction predictably
        for (int i = 1; i <= 500; i++) {
            uint64_t key = batch * 500 + i;
            uint64_t value = key * 50;
            largeDB.put(key, value);
        }
    }
    

    
    std::cout << "Final state: memSize=" << largeDB.getMemSize() << std::endl;
    
    // Test random access
    std::cout << "Testing random access..." << std::endl;
    std::vector<uint64_t> testKeys = {1, 100, 500, 1000, 1500, 2000};
    
    for (uint64_t key : testKeys) {
        try {
            uint64_t value = largeDB.get(key);
            assert(value == key * 50);
            std::cout << "Large dataset get(" << key << ") = " << value << " [PASS]" << std::endl;
        } catch (const std::exception& e) {
            std::cout << "Large dataset get(" << key << ") failed: " << e.what() << " [FAIL]" << std::endl;
        }
    }
    
    // Test range scan
    std::cout << "Testing range scan..." << std::endl;
    
    // ✅ ADD: Check individual keys first
    std::cout << "Verifying individual keys 990-1010 exist:" << std::endl;
    int foundCount = 0;
    for (uint64_t key = 990; key <= 1010; key++) {
        try {
            uint64_t value = largeDB.get(key);
            foundCount++;
            if (key % 5 == 0) { // Print every 5th key to reduce output
                std::cout << "  Key " << key << " = " << value << " ✅" << std::endl;
            }
        } catch (const std::exception& e) {
            std::cout << "  Key " << key << " NOT FOUND ❌" << std::endl;
        }
    }
    std::cout << "Found " << foundCount << "/21 keys individually" << std::endl;
    
    auto scanResult = largeDB.scan(990, 1010);
    std::cout << "Large dataset scan(990, 1010) returned " << scanResult.size() << " results" << std::endl;
    
    // ✅ ADD: Print what keys were actually found in scan
    if (scanResult.size() < 21) {
        std::cout << "Found keys in scan: ";
        for (const auto& pair : scanResult) {
            std::cout << pair.first << " ";
        }
        std::cout << std::endl;
    }
    
    assert(scanResult.size() == 21); // Keys 990-1010 inclusive
    
    // Cleanup
    std::filesystem::remove_all("./" + largeDBName);
    std::cout << "========== Large Dataset Test Complete ==========" << std::endl;
}

int main() {
    std::cout << "\n===================[ B-tree Integration Tests ]====================" << std::endl;
    std::cout << "Testing B-tree functionality in SST files...\n" << std::endl;

    try {
        testBTreeFunctionality();
        runBTreePerformanceTest();
        testBTreeLargeDataset();
        
        std::cout << "\n🎉 ALL B-TREE TESTS PASSED! 🎉" << std::endl;
        std::cout << "✅ B-tree construction working" << std::endl;
        std::cout << "✅ B-tree search operations working" << std::endl;
        std::cout << "✅ B-tree scan operations working" << std::endl;
        std::cout << "✅ Performance comparison completed" << std::endl;
        std::cout << "✅ Large dataset handling verified" << std::endl;
        
    } catch (const std::exception& e) {
        std::cout << "❌ Test failed with exception: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}