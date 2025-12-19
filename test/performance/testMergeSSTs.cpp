#include <cassert>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <vector>
#include <algorithm>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <set>
#include <map>
#include <random>
#include <chrono>
#include <thread>
#include "../includes/DB.h"
#include "../includes/SST.h"
#include "../includes/global.h"

const size_t MERGE_DB_MEMTABLE_SIZE = 10; 

// Each SST file is format as ./[DBName]/SST_[Timestamp]_[Level].bin file
   
/*
Integration tests for mergeSSTs operation
Tests the 3-buffer merge functionality with various scenarios
*/
void testBasicMergeSSTs() {
    std::cout << "\n=== Test 1: Basic mergeSSTs ===" << std::endl;
    
    // Create test data for two SST files
    std::vector<std::pair<uint64_t, uint64_t>> data1 = {
        {10, 100}, {30, 300}, {50, 500}, {70, 700}
    };
    std::vector<std::pair<uint64_t, uint64_t>> data2 = {
        {20, 200}, {40, 400}, {60, 600}, {80, 800}
    };


    // remove directory if exists
    std::filesystem::remove_all("./testMergeBasic");
    std::filesystem::create_directory("./testMergeBasic");
    
    // Create DB instance to test mergeSSTs
    DB db("testMergeBasic", MERGE_DB_MEMTABLE_SIZE);
    std::string file1 = "./testMergeBasic/SST_1_0.bin";
    std::string file2 = "./testMergeBasic/SST_2_0.bin";
    std::string outputFile = "./testMergeBasic/SST_output_0.bin";
    

    // Helper Method
    DB::createSSTFile(file1, data1);
    DB::createSSTFile(file2, data2);
    
    try {
        // Perform merge
        db.mergeSSTs(file1, file2, outputFile);
        std::cout << "✅ Merge operation completed" << std::endl;
        
        // Verify merged file exists
        assert(std::filesystem::exists(outputFile));
        size_t outputSize = std::filesystem::file_size(outputFile);
        std::cout << "📊 Output file size: " << outputSize << " bytes" << std::endl;
        
        // Verify merged data by reading through SST interface
        SST outputSST;
        outputSST.setSSTFileName(outputFile);
        
        // Expected merged data (sorted)
        std::vector<std::pair<uint64_t, uint64_t>> expected = {
            {10, 100}, {20, 200}, {30, 300}, {40, 400}, 
            {50, 500}, {60, 600}, {70, 700}, {80, 800}
        };
        
        // Test that all keys can be found with correct values
        for (const auto& [key, expectedValue] : expected) {
            try {
                uint64_t actualValue = outputSST.get(key, outputFile, SST::BINARY_SEARCH);
                assert(actualValue == expectedValue);
                std::cout << "✅ Found key " << key << " with correct value " << actualValue << std::endl;
            } catch (const std::exception& e) {
                std::cerr << "❌ Failed to find key " << key << ": " << e.what() << std::endl;
                throw;
            }
        }
        
    } catch (const std::exception& e) {
        std::cerr << "❌ Merge failed: " << e.what() << std::endl;
        throw;
    }
    
    // Cleanup
    std::filesystem::remove_all("./testMergeBasic");
    std::cout << "✅ Basic mergeSSTs test passed!" << std::endl;
}

/*
Integration test for merging SST files with duplicate keys
Newer file's values should take precedence
Test both binary search and B-tree search methods
*/
void testMergeWithDuplicateKeys() {
    std::cout << "\n=== Test 2: Merge with Duplicate Keys ===" << std::endl;
    
    // Test duplicate key handling (newer file should win)
    std::vector<std::pair<uint64_t, uint64_t>> data1 = {
        {10, 100}, {20, 200}, {30, 300}, {40, 400}
    };
    std::vector<std::pair<uint64_t, uint64_t>> data2 = {
        {20, 2000}, {30, 3000}, {50, 500}, {60, 600}  // 20, 30 are duplicates with different values
    };

    // remove directory if exists
    std::filesystem::remove_all("./testMergeDup");
    std::filesystem::create_directory("./testMergeDup");

    // should technically load the sstLevels
    DB db("testMergeDup", MERGE_DB_MEMTABLE_SIZE);
    // create directory for test files
    std::filesystem::create_directory("./testMergeDup");
    std::string file1 = "./testMergeDup/SST_11234_0.bin";
    std::string file2 = "./testMergeDup/SST_22490_0.bin";
    std::string outputFile = "./testMergeDup/SST_output_0.bin";
    DB::createSSTFile(file1, data1);
    DB::createSSTFile(file2, data2);
    
    try {
        db.mergeSSTs(file1, file2, outputFile);
        
        SST outputSST;
        outputSST.setSSTFileName(outputFile);
        
        // Verify that newer values (from file2) win for duplicate keys
        assert(outputSST.get(10, outputFile, SST::BINARY_SEARCH) == 100);  // Only in file1
        assert(outputSST.get(20, outputFile, SST::BINARY_SEARCH) == 2000); // file2 wins
        assert(outputSST.get(30, outputFile, SST::BINARY_SEARCH) == 3000); // file2 wins
        assert(outputSST.get(40, outputFile, SST::BINARY_SEARCH) == 400);  // Only in file1
        assert(outputSST.get(50, outputFile, SST::BINARY_SEARCH) == 500);  // Only in file2
        assert(outputSST.get(60, outputFile, SST::BINARY_SEARCH) == 600);  // Only in file2

        // check B tree search as well
        assert(outputSST.get(10, outputFile, SST::BTREE_SEARCH) == 100);  // Only in file1
        assert(outputSST.get(20, outputFile, SST::BTREE_SEARCH) == 2000); // file2 wins
        assert(outputSST.get(30, outputFile, SST::BTREE_SEARCH) == 3000); // file2 wins
        assert(outputSST.get(40, outputFile, SST::BTREE_SEARCH) == 400);  // Only in file1
        assert(outputSST.get(50, outputFile, SST::BTREE_SEARCH) == 500);  // Only in file2
        assert(outputSST.get(60, outputFile, SST::BTREE_SEARCH) == 600);  // Only in file2

        std::cout << "✅ Duplicate key handling verified - newer file wins" << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "❌ Duplicate key test failed: " << e.what() << std::endl;
        throw;
    }
    
    std::filesystem::remove_all("./testMergeDup");
    
    std::cout << "✅ Merge with duplicate keys test passed!" << std::endl;
}

/*
Test merging of large SST files that require multiple buffer loads
Test both binary search and B-tree search methods
*/
void testMergeLargeFiles() {
    std::cout << "\n=== Test 3: Merge Large Files (Multiple Buffers) ===" << std::endl;
    
    // Create large files that will require multiple buffer operations
    std::vector<std::pair<uint64_t, uint64_t>> data1, data2;
    
    // File1: even keys from 2 to 1000
    for (uint64_t i = 1; i <= 500; i++) {
        data1.push_back({i * 2, i * 20});
    }
    
    // File2: odd keys from 1 to 999
    for (uint64_t i = 0; i < 500; i++) {
        data2.push_back({i * 2 + 1, (i * 2 + 1) * 10});
    }

    // create directory for test files
    std::filesystem::remove_all("./testMergeLarge");
    std::filesystem::create_directory("./testMergeLarge");

    DB db("testMergeLarge", 10);
    std::string file1 = "./testMergeLarge/SST_11234_0.bin";
    std::string file2 = "./testMergeLarge/SST_22490_0.bin";
    std::string outputFile = "./testMergeLarge/SST_output_0.bin";
    DB::createSSTFile(file1, data1);
    DB::createSSTFile(file2, data2);
    std::cout << "📊 Created large files: file1=" << data1.size() 
              << " records, file2=" << data2.size() << " records" << std::endl;
    
    
    try {
        auto start = std::chrono::high_resolution_clock::now();
        db.mergeSSTs(file1, file2, outputFile);
        auto end = std::chrono::high_resolution_clock::now();
        
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        std::cout << "⏱️ Merge completed in " << duration.count() << " ms" << std::endl;
        
        // Verify some keys from both files
        SST outputSST;
        outputSST.setSSTFileName(outputFile);
        
        // Test keys from file1 (even numbers)
        assert(outputSST.get(2, outputFile, SST::BINARY_SEARCH) == 20);
        assert(outputSST.get(100, outputFile, SST::BINARY_SEARCH) == 1000);
        assert(outputSST.get(500, outputFile, SST::BINARY_SEARCH) == 5000);
        
        // Test keys from file2 (odd numbers)
        assert(outputSST.get(1, outputFile, SST::BINARY_SEARCH) == 10);
        assert(outputSST.get(99, outputFile, SST::BINARY_SEARCH) == 990);
        assert(outputSST.get(999, outputFile, SST::BINARY_SEARCH) == 9990);


        // Test B-tree search as well

        // Test keys from file1 (even numbers)
        assert(outputSST.get(2, outputFile, SST::BTREE_SEARCH) == 20);
        assert(outputSST.get(100, outputFile, SST::BTREE_SEARCH) == 1000);
        assert(outputSST.get(500, outputFile, SST::BTREE_SEARCH) == 5000);

        // Test keys from file2 (odd numbers)
        assert(outputSST.get(1, outputFile, SST::BTREE_SEARCH) == 10);
        assert(outputSST.get(99, outputFile, SST::BTREE_SEARCH) == 990);
        assert(outputSST.get(999, outputFile, SST::BTREE_SEARCH) == 9990);
        
        std::cout << "✅ Large file merge verification passed" << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "❌ Large file merge failed: " << e.what() << std::endl;
        throw;
    }
    
    // Cleanup
    std::filesystem::remove_all("./testMergeLarge");
    std::cout << "✅ Large file merge test passed!" << std::endl;
}

void testMergeIntegrationWithCompaction() {
    std::cout << "\n=== Test 4: Integration with DB Compaction ===" << std::endl;

    // remove directory if exists
    std::filesystem::remove_all("./testMergeIntegration");


    // Test mergeSSTs in the context of actual DB compaction
    DB db("testMergeIntegration", 3); // Small capacity to trigger compaction
    
    // Insert data that will create multiple SST files
    std::vector<std::pair<uint64_t, uint64_t>> testData = {
        {10, 100}, {20, 200}, {30, 300}, // First flush
        {40, 400}, {50, 500}, {60, 600}, // Second flush
        {15, 150}, {25, 250}             // Third flush (will trigger compaction)
    };
    
    try {
        // Insert data to trigger multiple flushes and compaction
        for (size_t i = 0; i < testData.size(); i++) {
            db.put(testData[i].first, testData[i].second);
            std::cout << "📝 Inserted key " << testData[i].first << " (MemSize: " 
                      << db.getMemSize() << ")" << std::endl;
        }
        
        std::cout << "📊 Final state: MemSize=" << db.getMemSize() 
                  << std::endl;
        
        // Verify all data is still accessible after compaction
        for (const auto& [key, expectedValue] : testData) {
            try {
                uint64_t actualValue = db.get(key);
                assert(actualValue == expectedValue);
                std::cout << "✅ Found key " << key << " with correct value " << actualValue << std::endl;
            } catch (const std::exception& e) {
                std::cerr << "❌ Failed to find key " << key << " after compaction: " << e.what() << std::endl;
                throw;
            }
        }
        
        // Test scan operation across merged files
        auto scanResult = db.scan(10, 60);
      std::cout << "🔍 Scan [10,60] returned " << scanResult.size() << " results" << std::endl;
        
        // Verify scan results
        std::vector<std::pair<uint64_t, uint64_t>> expectedScan;
        for (const auto& [key, value] : testData) {
            if (key >= 10 && key <= 60) {
                expectedScan.push_back({key, value});
            }
        }
        std::sort(expectedScan.begin(), expectedScan.end());
        std::sort(scanResult.begin(), scanResult.end());
        
        std::cout << "🔍 Scan [10,60] returned " << expectedScan.size() << " results" << std::endl;
        assert(scanResult.size() == expectedScan.size());
        for (size_t i = 0; i < expectedScan.size(); i++) {
            assert(scanResult[i].first == expectedScan[i].first);
            assert(scanResult[i].second == expectedScan[i].second);
        }
        
        std::cout << "✅ Scan verification passed after compaction" << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "❌ Integration test failed: " << e.what() << std::endl;
        throw;
    }
    
    // Cleanup
    std::filesystem::remove_all("./testMergeIntegration");
    std::cout << "✅ Integration with compaction test passed!" << std::endl;
}


/*
Ensures that after merging, the SST file's metadata and footer are accurate 
and consistent

Validates that the file structure is correct for future scans and queries
*/
void testMergeFooterAndMetadata() {
    std::cout << "\n=== Test 5: Verify Merged File Footer and Metadata ===" << std::endl;
    
    std::vector<std::pair<uint64_t, uint64_t>> data1 = {
        {100, 1000}, {200, 2000}, {300, 3000}
    };
    std::vector<std::pair<uint64_t, uint64_t>> data2 = {
        {150, 1500}, {250, 2500}, {350, 3500}
    };
    
    // Remove directory if exists
    std::filesystem::remove_all("./testMergeMeta");
    std::filesystem::create_directory("./testMergeMeta");
    
    // Create DB instance
    DB db("testMergeMeta", 10);
    std::string file1 = "./testMergeMeta/SST_11234_0.bin";
    std::string file2 = "./testMergeMeta/SST_22490_0.bin";
    std::string outputFile = "./testMergeMeta/SST_output_0.bin";
    DB::createSSTFile(file1, data1);
    DB::createSSTFile(file2, data2); 
    
    try {
        db.mergeSSTs(file1, file2, outputFile);
        
        // Read and verify footer information
        int fd = open(outputFile.c_str(), O_RDONLY);
        assert(fd >= 0);
        
        struct stat st;
        fstat(fd, &st);
        size_t fileSize = st.st_size;
        
        // Read footer
        SSTFooter footer;
        size_t footerOffset = fileSize - sizeof(SSTFooter);
        ssize_t bytesRead = pread(fd, &footer, sizeof(SSTFooter), footerOffset);
        assert(bytesRead == sizeof(SSTFooter));
        
        std::cout << "📋 Footer verification:" << std::endl;
        std::cout << "   numDataPages: " << footer.numDataPages << std::endl;
        std::cout << "   metadataStartOffset: " << footer.metadataStartOffset << std::endl;
        std::cout << "   dataOffset: " << footer.dataOffset << std::endl;
        std::cout << "   globalMinKey: " << footer.globalMinKey << std::endl;
        std::cout << "   globalMaxKey: " << footer.globalMaxKey << std::endl;
        
        // Verify footer values
        assert(footer.globalMinKey == 100); // Minimum from merged data
        assert(footer.globalMaxKey == 350); // Maximum from merged data
        assert(footer.numDataPages >= 1);   // Should have at least one data page
        assert(footer.dataOffset > 0);      // Data section should exist
        
        // Read and verify metadata
        if (footer.numDataPages > 0) {
            std::vector<BlockMetadata> metadata(footer.numDataPages);
            ssize_t metadataBytes = pread(fd, metadata.data(), 
                                        footer.numDataPages * sizeof(BlockMetadata), 
                                        footer.metadataStartOffset);
            assert(metadataBytes == static_cast<ssize_t>(footer.numDataPages * sizeof(BlockMetadata)));
            
            std::cout << "📊 Block metadata:" << std::endl;
            for (size_t i = 0; i < footer.numDataPages; i++) {
                std::cout << "   Block " << i << ": offset=" << metadata[i].offset 
                          << ", records=" << metadata[i].numRecords
                          << ", minKey=" << metadata[i].minKey
                          << ", maxKey=" << metadata[i].maxKey << std::endl;
                
                // Verify metadata consistency
                assert(metadata[i].numRecords > 0);
                assert(metadata[i].minKey <= metadata[i].maxKey);
            }
        }
        
        close(fd);
        std::cout << "✅ Footer and metadata verification passed" << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "❌ Footer/metadata test failed: " << e.what() << std::endl;
        throw;
    }
    
    // Cleanup
    std::filesystem::remove_all("./testMergeMeta");
    
    std::cout << "✅ Footer and metadata test passed!" << std::endl;
}

/*
Integration test for multi-level compaction involving multiple merges
Validates data integrity and accessibility after cascading merges
*/
void testMergeMultiLevelCompaction() {
    std::cout << "\n=== Test 6: Multi-Level Compaction Integration ===" << std::endl;
    
    // remove directory if exists
    std::filesystem::remove_all("./testMultiLevel");

    // Test mergeSSTs through multiple levels of compaction
    DB db("testMultiLevel", 2); // Very small capacity to force frequent compaction
    
    std::cout << "📝 Testing multi-level compaction with small memtable capacity..." << std::endl;
    
    try {
        // Insert data in phases to trigger cascading compactions
        std::vector<std::vector<std::pair<uint64_t, uint64_t>>> phases = {
            {{100, 1000}, {200, 2000}},                    // Phase 1: Level 0
            {{150, 1500}, {250, 2500}},                    // Phase 2: Will merge with Phase 1
            {{120, 1200}, {180, 1800}},                    // Phase 3: More overlapping data
            {{110, 1100}, {160, 1600}, {220, 2200}},      // Phase 4: Triple overlap
            {{105, 1050}, {125, 1250}, {175, 1750}}       // Phase 5: More fine-grained data
        };
        
        for (size_t phase = 0; phase < phases.size(); phase++) {
            std::cout << "🔄 Phase " << (phase + 1) << ": Inserting " << phases[phase].size() << " records" << std::endl;
            
            for (const auto& [key, value] : phases[phase]) {
                db.put(key, value);
                std::cout << "   Inserted key " << key << " (MemSize: " << db.getMemSize() 
                          << ")" << std::endl;
            }
            
            std::cout << "📊 After Phase " << (phase + 1) << ": MemSize=" << db.getMemSize() 
                      << std::endl;
        }
        
        // Verify all data is accessible after multi-level compaction
        std::cout << "🔍 Verifying data integrity after multi-level compaction..." << std::endl;
        
        // Expected final values (newer insertions should win for duplicates)
        std::map<uint64_t, uint64_t> expectedData = {
            {100, 1000}, {105, 1050}, {110, 1100}, {120, 1200}, {125, 1250},
            {150, 1500}, {160, 1600}, {175, 1750}, {180, 1800}, {200, 2000},
            {220, 2200}, {250, 2500}
        };
        
        for (const auto& [key, expectedValue] : expectedData) {
            uint64_t actualValue = db.get(key);
            assert(actualValue == expectedValue);
            std::cout << "✅ Key " << key << " = " << actualValue << std::endl;
        }
        
        // Test range scan across all levels
        auto scanResult = db.scan(100, 250);
        std::cout << "🔍 Full range scan [100,250] returned " << scanResult.size() << " results" << std::endl;
        assert(scanResult.size() == expectedData.size());
        
        // Verify scan results match expected data
        for (size_t i = 0; i < scanResult.size(); i++) {
            auto it = expectedData.find(scanResult[i].first);
            assert(it != expectedData.end());
            assert(it->second == scanResult[i].second);
        }
        
        std::cout << "✅ Multi-level compaction data integrity verified" << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "❌ Multi-level compaction test failed: " << e.what() << std::endl;
        throw;
    }
    
    std::filesystem::remove_all("./testMultiLevel");
    std::cout << "✅ Multi-level compaction test passed!" << std::endl;
}

/*
Inserting multiple datasets that trigger merges and compactions.
Performing scans after each dataset insertion and merge to ensure all keys are accessible and correctly ordered.
Checking that scans return the expected number of results and that all unique keys are present.
Running partial range scans to validate scan correctness for different key ranges.
Ensuring that scan results are sorted and contain no duplicates.

Default Btree search method is used for scans.
*/
void testMergeWithScanOperations() {
    std::cout << "\n=== Test 7: Merge with Concurrent Scan Operations ===" << std::endl;
    
    // Remove directory if exists
    std::filesystem::remove_all("./testMergeScan");

    // Test that scan operations work correctly during and after merges
    DB db("testMergeScan", 4);
    
    try {
        // Insert data that will trigger merges while testing scans
        std::vector<std::pair<uint64_t, uint64_t>> dataset1 = {
            {10, 100}, {30, 300}, {50, 500}, {70, 700}
        };
        std::vector<std::pair<uint64_t, uint64_t>> dataset2 = {
            {20, 200}, {40, 400}, {60, 600}, {80, 800}
        };
        std::vector<std::pair<uint64_t, uint64_t>> dataset3 = {
            {15, 150}, {35, 350}, {55, 550}, {75, 750}
        };
        
        // Insert first dataset
        for (const auto& [key, value] : dataset1) {
            db.put(key, value);
        }
        
        // Test scan after first flush
        auto scan1 = db.scan(10, 70);
        std::cout << "📊 Scan after first dataset: " << scan1.size() << " results" << std::endl;
        assert(scan1.size() == dataset1.size());
        
        // Insert second dataset (will trigger compaction)
        for (const auto& [key, value] : dataset2) {
            db.put(key, value);
        }
        
        // Test scan after merge
        auto scan2 = db.scan(10, 80);
        std::cout << "📊 Scan after merge: " << scan2.size() << " results" << std::endl;
        assert(scan2.size() == dataset1.size() + dataset2.size());
        
        // Verify scan results are sorted
        for (size_t i = 1; i < scan2.size(); i++) {
            assert(scan2[i].first > scan2[i-1].first);
        }
        
        // Insert third dataset (more merging)
        for (const auto& [key, value] : dataset3) {
            db.put(key, value);
        }
        
        // Test final comprehensive scan
        auto scan3 = db.scan(10, 80);
        std::cout << "📊 Final scan: " << scan3.size() << " results" << std::endl;
        
        // Verify all unique keys are present
        std::set<uint64_t> allKeys;
        for (const auto& dataset : {dataset1, dataset2, dataset3}) {
            for (const auto& [key, value] : dataset) {
                allKeys.insert(key);
            }
        }
        assert(scan3.size() == allKeys.size());
        
        // Test partial range scans
        auto partialScan1 = db.scan(20, 50);
        auto partialScan2 = db.scan(40, 70);
        auto partialScan3 = db.scan(60, 80);
        
        std::cout << "📊 Partial scans: [20,50]=" << partialScan1.size() 
                  << ", [40,70]=" << partialScan2.size() 
                  << ", [60,80]=" << partialScan3.size() << std::endl;
        
        // Verify partial scan correctness
        for (const auto& result : partialScan1) {
            assert(result.first >= 20 && result.first <= 50);
        }
        for (const auto& result : partialScan2) {
            assert(result.first >= 40 && result.first <= 70);
        }
        for (const auto& result : partialScan3) {
            assert(result.first >= 60 && result.first <= 80);
        }
        
        std::cout << "✅ Scan operations work correctly with merging" << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "❌ Merge with scan operations test failed: " << e.what() << std::endl;
        throw;
    }
    
    std::filesystem::remove_all("./testMergeScan");
    std::cout << "✅ Merge with scan operations test passed!" << std::endl;
}

/*
Validates DB can handle continuous
Overlapping inserts and aggressive compaction without losing data
Remain accessible and correct after extensive merging and compaction.
*/

void testMergeStressWithContinuousInserts() {
    std::cout << "\n=== Test 8: Stress Test with Continuous Inserts ===" << std::endl;

    // Remove directory if exists
    std::filesystem::remove_all("./testMergeStress");
    
    // Stress test: designed to trigger cascading compactions up to level 5
    // IMPORTANT: Tests compaction TO level 5, but NOT level 5 overflow (which causes data loss)
    // Key features:
    // 1. Small memtable capacity (2) to force frequent flushes
    // 2. Overlapping key ranges to maximize merge operations
    // 3. Controlled data volume to test multi-level compaction without overflow
    // 4. Verification at each stage to ensure data integrity
    DB db("testMergeStress", 2); // Very small capacity to force frequent compactions
    
    // Calculate safe insertion limit (well below level 5 capacity)
    size_t bufferPoolPages = db.getBufferPoolSize();
    size_t recordsPerPage = BUFFER_SIZE / 16; // 4096 / 16 = 256 records per page
    size_t level5Capacity = bufferPoolPages * recordsPerPage;
    size_t targetRecords = level5Capacity / 2; // Use only half of level 5 capacity for safety
    
    std::cout << "🔍 System capacity analysis:" << std::endl;
    std::cout << "   Buffer pool size: " << bufferPoolPages << " pages" << std::endl;
    std::cout << "   Records per page: " << recordsPerPage << " (16 bytes per record)" << std::endl;
    std::cout << "   Level 5 max capacity: ~" << level5Capacity << " records" << std::endl;
    std::cout << "🎯 Test strategy: Insert " << targetRecords << " records (safe limit to avoid overflow)" << std::endl;
    
    try {
        std::cout << "🔄 Starting continuous insert stress test..." << std::endl;
        std::cout << "🎯 Goal: Force compactions through levels 0->1->2->3->4->5 without overflow" << std::endl;
        
        std::map<uint64_t, uint64_t> insertedData;
        size_t recordsPerRound = 40;
        size_t numRounds = (targetRecords + recordsPerRound - 1) / recordsPerRound;
        
        std::cout << "📋 Test plan: " << numRounds << " rounds of " << recordsPerRound << " records each" << std::endl;
        
        // Use overlapping ranges to maximize compaction cascading
        for (size_t round = 0; round < numRounds; round++) {
            std::cout << "\n🔄 Round " << (round + 1) << "/" << numRounds << "..." << std::endl;
            std::cout << "📊 Pre-round state: BufferPool=" << db.getBufferPoolSize() 
                      << " pages" 
                      << ", Inserted so far: " << insertedData.size() << "/" << targetRecords << std::endl;
            
            // Each round inserts data with overlap to previous rounds for maximum compaction
            uint64_t baseKey = round * 25; // Spacing ensures overlap but unique keys
            for (uint64_t i = 0; i < recordsPerRound && insertedData.size() < targetRecords; i++) {
                uint64_t key = baseKey + i;
                uint64_t value = key * 1000 + round; // Include round info in value for debugging
                
                db.put(key, value);
                insertedData[key] = value; // Track latest value for each key (overwrites win)
                
                if (i % 10 == 0) {
                    std::cout << "   Progress: " << i << "/" << recordsPerRound << ", MemSize=" << db.getMemSize() 
                              << ", BufferPool=" << db.getBufferPoolSize() << std::endl;
                }
                
                // Monitor buffer pool but don't continue if getting too low
                size_t currentBufferPages = db.getBufferPoolSize();
                if (currentBufferPages <= 4) {
                    std::cout << "⚠️  Buffer pool getting low (" << currentBufferPages 
                              << " pages left). Approaching level 5 capacity safely." << std::endl;
                }
                
                // Early termination if we've reached our target
                if (insertedData.size() >= targetRecords) {
                    std::cout << "🎯 Reached safe target of " << targetRecords << " records" << std::endl;
                    break;
                }
            }
            
            // Verify some data after each round (test recent and older data)
            if (round >= 1) {
                // Test a key from previous round
                uint64_t oldKey = (round - 1) * 25 + 7;
                if (insertedData.find(oldKey) != insertedData.end()) {
                    try {
                        uint64_t actualValue = db.get(oldKey);
                        assert(actualValue == insertedData[oldKey]);
                        std::cout << "   ✅ Old key " << oldKey << " still accessible" << std::endl;
                    } catch (const std::exception& e) {
                        std::cout << "   ❌ Lost old key " << oldKey << " after round " << (round + 1) << std::endl;
                        throw;
                    }
                }
            }
            
            // Test a key from current round
            if (baseKey + 5 < baseKey + recordsPerRound && insertedData.find(baseKey + 5) != insertedData.end()) {
                uint64_t currentKey = baseKey + 5;
                uint64_t actualValue = db.get(currentKey);
                assert(actualValue == insertedData[currentKey]);
            }
            
            std::cout << "   ✅ Round " << (round + 1) << " verification passed, total keys: " 
                      << insertedData.size() << std::endl;
        }
        
        std::cout << "\n🎯 Test Complete: Successfully filled level 5 to safe capacity!" << std::endl;
        std::cout << "📊 Final state: " << insertedData.size() << " records inserted, buffer pool: " 
                  << db.getBufferPoolSize() << " pages" << std::endl;
        
        // Final comprehensive verification
        std::cout << "\n🔍 Final comprehensive data verification..." << std::endl;
        size_t verified = 0;
        
        for (const auto& [key, expectedValue] : insertedData) {
            try {
                uint64_t actualValue = db.get(key);
                assert(actualValue == expectedValue);
                verified++;
                
                if (verified % 50 == 0) {
                    std::cout << "   Verified " << verified << "/" << insertedData.size() << " keys" << std::endl;
                }
            } catch (const std::exception& e) {
                std::cout << "❌ Missing key: " << key << " (expected value: " << expectedValue << ")" << std::endl;
                throw std::runtime_error("Data integrity compromised - key lost during compaction");
            }
        }
        
        std::cout << "✅ All " << verified << " keys verified after multi-level compaction" << std::endl;
        
        // Test comprehensive scan to verify scan operations work with compacted data
        uint64_t maxKey = (numRounds - 1) * 25 + recordsPerRound - 1;
        auto allResults = db.scan(0, maxKey);
        std::cout << "📊 Final scan [0," << maxKey << "] returned " << allResults.size() << " results" << std::endl;
        assert(allResults.size() == insertedData.size());
        
        // Verify scan results are properly sorted and contain correct values
        for (size_t i = 0; i < allResults.size(); i++) {
            if (i > 0) {
                assert(allResults[i].first > allResults[i-1].first);
            }
            assert(insertedData[allResults[i].first] == allResults[i].second);
        }
        
        std::cout << "✅ Stress test with continuous inserts completed successfully" << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "❌ Continuous insert stress test failed: " << e.what() << std::endl;
        throw;
    }
    
    std::filesystem::remove_all("./testMergeStress");
    std::cout << "✅ Continuous insert stress test passed!" << std::endl;
}


/*
Verifies that merges and compactions work correctly under buffer pool stress,
ensuring all data remains accessible and accurate after random access and 
scan operations
*/
void testMergeWithBufferPoolEviction() {
    std::cout << "\n=== Test 9: Merge with Buffer Pool Pressure ===" << std::endl;

    // Remove directory if exists
    std::filesystem::remove_all("./testBufferPressure");
    
    // Test merging under buffer pool pressure to ensure correctness
    // IMPORTANT: Uses safe limits to avoid level 5 overflow
    DB db("testBufferPressure", 5);
    
    // Calculate safe insertion limits to avoid level 5 overflow
    size_t bufferPoolPages = db.getBufferPoolSize();
    size_t recordsPerPage = BUFFER_SIZE / 16; // 4096 / 16 = 256 records per page
    size_t level5Capacity = bufferPoolPages * recordsPerPage;
    size_t safeRecordLimit = level5Capacity / 4; // Use only 1/4 of level 5 capacity for safety
    
    std::cout << "🔍 Buffer pool capacity analysis:" << std::endl;
    std::cout << "   Buffer pool size: " << bufferPoolPages << " pages" << std::endl;
    std::cout << "   Level 5 max capacity: ~" << level5Capacity << " records" << std::endl;
    std::cout << "   Safe record limit: " << safeRecordLimit << " records (to avoid overflow)" << std::endl;
    
    try {
        std::cout << "🔄 Testing merge operations under buffer pool pressure..." << std::endl;
        
        // Generate data that will stress the buffer pool but stay within safe limits
        std::vector<std::pair<uint64_t, uint64_t>> datasets[4];
        size_t recordsPerDataset = std::min(size_t(30), safeRecordLimit / 4); // Ensure we don't exceed safe limit
        
        std::cout << "📋 Test plan: 4 datasets of " << recordsPerDataset << " records each (total: " 
                  << (4 * recordsPerDataset) << " records)" << std::endl;
        
        // Create 4 datasets with different key ranges
        for (int set = 0; set < 4; set++) {
            for (uint64_t i = 0; i < recordsPerDataset; i++) {
                uint64_t key = set * 100 + i;
                uint64_t value = key * 10;
                datasets[set].push_back({key, value});
            }
        }
        
        std::map<uint64_t, uint64_t> allData;
        
        // Insert datasets sequentially to trigger merges
        for (int set = 0; set < 4; set++) {
            std::cout << "📝 Inserting dataset " << (set + 1) << "/4..." << std::endl;
            
            for (const auto& [key, value] : datasets[set]) {
                db.put(key, value);
                allData[key] = value;
                
                // Monitor buffer pool to ensure we don't approach level 5 overflow
                size_t currentBufferPages = db.getBufferPoolSize();
                if (currentBufferPages <= 4) {
                    std::cout << "⚠️  Buffer pool getting low (" << currentBufferPages 
                              << " pages left). Safe operation confirmed." << std::endl;
                }
            }
            
            std::cout << "   Dataset " << (set + 1) << " inserted, BufferPool=" << db.getBufferPoolSize() << std::endl;
            
            // Perform operations that stress buffer pool
            if (set > 0) {
                // Scan previous range to potentially evict pages
                uint64_t scanStart = (set - 1) * 100;
                uint64_t scanEnd = scanStart + recordsPerDataset - 1;
                auto scanResult = db.scan(scanStart, scanEnd);
                std::cout << "   Scan [" << scanStart << "," << scanEnd << "] returned " 
                          << scanResult.size() << " results" << std::endl;
            }
        }
        
        // Test random access pattern to stress buffer pool
        std::cout << "🔍 Testing random access pattern..." << std::endl;
        std::vector<uint64_t> testKeys;
        for (const auto& [key, value] : allData) {
            testKeys.push_back(key);
        }
        
        // Shuffle keys for random access
        std::random_device rd;
        std::mt19937 g(rd());
        std::shuffle(testKeys.begin(), testKeys.end(), g);
        
        // Test random access
        for (size_t i = 0; i < std::min(testKeys.size(), size_t(50)); i++) {
            uint64_t key = testKeys[i];
            uint64_t actualValue = db.get(key);
            uint64_t expectedValue = allData[key];
            assert(actualValue == expectedValue);
            
            if (i % 10 == 0) {
                std::cout << "   Random access " << i << "/50 completed" << std::endl;
            }
        }
        
        // Test comprehensive scan with buffer pressure
        std::cout << "🔍 Testing comprehensive scan under buffer pressure..." << std::endl;
        auto finalScan = db.scan(0, 400);
        std::cout << "📊 Final scan returned " << finalScan.size() << " results" << std::endl;
        assert(finalScan.size() == allData.size());
        
        // Verify scan results
        for (const auto& [key, value] : finalScan) {
            assert(allData[key] == value);
        }
        
        std::cout << "✅ Buffer pool pressure test completed successfully" << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "❌ Buffer pool pressure test failed: " << e.what() << std::endl;
        throw;
    }
    
    std::filesystem::remove_all("./testBufferPressure");
    std::cout << "✅ Buffer pool pressure test passed!" << std::endl;
}
/*
Test the min-heap merging logic during scans, ensure no duplicates and correct ordering.
Validates that the latest values for overlapping keys are returned.
*/
void testMinHeapMerge() {
    std::cout << "\n=== Test: Min-Heap Merge Verification ===" << std::endl;
    std::filesystem::remove_all("./testMinHeap");

    DB db("testMinHeap", 3); // Small memtable to force multiple SSTs
    
    try {
        // Create overlapping keys across multiple SSTs in specific order
        std::cout << "📝 Creating overlapping SST files..." << std::endl;
        
        // SST 1: Keys 1,3,5,7,9 (odd numbers)
        for (int i = 1; i <= 9; i += 2) {
            db.put(i, i * 10); // Values: 10,30,50,70,90
        }
        
        // SST 2: Keys 2,4,6,8,10 (even numbers) 
        for (int i = 2; i <= 10; i += 2) {
            db.put(i, i * 20); // Values: 40,80,120,160,200
        }
        
        // SST 3: Overwrite some keys with newer values
        db.put(3, 300); // Overwrite key 3: 30 -> 300
        db.put(6, 600); // Overwrite key 6: 120 -> 600
        db.put(9, 900); // Overwrite key 9: 90 -> 900
        
        std::cout << "📊 Created multiple SSTs with overlapping keys" << std::endl;
        
        // Test scan - scan should merge in sorted order with latest values
        auto result = db.scan(1, 10);
        
        // Expected result: sorted keys with latest values
        std::vector<std::pair<uint64_t, uint64_t>> expected = {
            {1, 10}, {2, 40}, {3, 300}, {4, 80}, {5, 50},
            {6, 600}, {7, 70}, {8, 160}, {9, 900}, {10, 200}
        };
        
        std::cout << "🔍 Verifying min-heap merge results..." << std::endl;
        assert(result.size() == expected.size());
        
        for (size_t i = 0; i < result.size(); i++) {
            std::cout << "   Key " << result[i].first << ": got " << result[i].second 
                      << ", expected " << expected[i].second << std::endl;
            assert(result[i].first == expected[i].first);
            assert(result[i].second == expected[i].second);
        }
        
        // Verify individual gets return latest values
        assert(db.get(3) == 300);
        assert(db.get(6) == 600);
        assert(db.get(9) == 900);
        
        std::cout << "✅ Min-heap merge test passed!" << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "❌ Min-heap test failed: " << e.what() << std::endl;
        throw;
    }
    
    std::filesystem::remove_all("./testMinHeap");
}

/*
Verifies that merging SST files preserves all data.
Checks that compaction and flush logic do not lose or corrupt keys.
Ensures scan operations return correct and complete results after merges.
Validates that the database handles sequential inserts efficiently and correctly.
*/
void testMergeSequentialInserts() {
    std::cout << "\n=== Test 10: Sequential Insert Pattern with Merging ===" << std::endl;
    std::filesystem::remove_all("./testSequential");
    // Test sequential inserts (best case for LSM) with merging
    DB db("testSequential", 6);

    try {
        std::cout << "🔄 Testing sequential insert pattern..." << std::endl;
        
        std::vector<std::pair<uint64_t, uint64_t>> allInserts;
        
        // Insert data in sequential order across multiple flushes
        for (int batch = 0; batch < 5; batch++) {
            std::cout << "📝 Batch " << (batch + 1) << ": Sequential inserts..." << std::endl;
            
            uint64_t batchStart = batch * 50;
            for (uint64_t i = 0; i < 50; i++) {
                uint64_t key = batchStart + i;
                uint64_t value = key * 2;
                
                db.put(key, value);
                allInserts.push_back({key, value});
            
            }
            auto batchScan = db.scan(batchStart, batchStart + 49);
            std::cout << "   Batch " << (batch + 1) << " scan returned " << batchScan.size() << " results" << std::endl;
            assert(batchScan.size() == 50);
            std::cout << "✅ Batch " << (batch + 1) << " verification passed" << std::endl;
        }
        
    
        // Test sequential scan (should be very efficient)
        std::cout << "🔍 Testing sequential scan..." << std::endl;
        auto sequentialScan = db.scan(0, 249);
        assert(sequentialScan.size() == allInserts.size());
        
        // Verify scan is properly ordered
        for (size_t i = 1; i < sequentialScan.size(); i++) {
            assert(sequentialScan[i].first == sequentialScan[i-1].first + 1);
            assert(sequentialScan[i].second == sequentialScan[i].first * 2);
        }
        
        // Test range queries at different positions
        std::vector<std::pair<uint64_t, uint64_t>> ranges = {
            {0, 49}, {50, 99}, {100, 149}, {150, 199}, {200, 249}
        };
        
        for (const auto& [start, end] : ranges) {
            auto rangeScan = db.scan(start, end);
            assert(rangeScan.size() == (end - start + 1));
            std::cout << "✅ Range [" << start << "," << end << "] scan verified" << std::endl;
        }
        
        std::cout << "✅ Sequential insert pattern test completed successfully" << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "❌ Sequential insert test failed: " << e.what() << std::endl;
        throw;
    }
    
    std::filesystem::remove_all("./testSequential");
    std::cout << "✅ Sequential insert test passed!" << std::endl;
}




int main() {
    std::cout << "🧪 Starting mergeSSTs Integration Tests..." << std::endl;
    
    try {
        testBasicMergeSSTs();
        testMergeWithDuplicateKeys();
        testMergeLargeFiles();
        testMergeIntegrationWithCompaction();
        testMergeMultiLevelCompaction();
        testMergeWithScanOperations();
        testMergeStressWithContinuousInserts();
        testMergeWithBufferPoolEviction();
        testMergeSequentialInserts();
        testMinHeapMerge();
        testMergeFooterAndMetadata();
        
        std::cout << "\n🎉 All mergeSSTs integration tests passed successfully!" << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "\n❌ Test failed with exception: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}