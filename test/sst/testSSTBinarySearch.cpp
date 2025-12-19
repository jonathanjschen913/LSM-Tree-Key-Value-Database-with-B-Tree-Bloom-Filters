#include <cassert>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <vector>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include "../includes/DB.h"
#include "../includes/global.h"

/*
Test 1: Basic binary search functionality
*/ 
void testBasicBinarySearch() {
    std::cout << "\n=== Test 1: Basic Binary Search ===" << std::endl;
    
    std::string filename = "./test_basic_sst.bin";
    std::vector<std::pair<uint64_t, uint64_t>> testData = {
        {10, 100}, {20, 200}, {30, 300}, {40, 400}, {50, 500}
    };
    
    DB::createSSTFile(filename, testData);
    
    // Debug: Check if file was created and its size
    if (std::filesystem::exists(filename)) {
        size_t fileSize = std::filesystem::file_size(filename);
        std::cout << "✅ File created successfully: " << filename << " (size: " << fileSize << " bytes)" << std::endl;
        
        // Expected size: 5 records * 16 bytes + metadata + footer
        size_t expectedDataSize = 5 * 16; // 80 bytes for data
        size_t expectedMetadataSize = sizeof(BlockMetadata); // 1 block metadata
        size_t expectedFooterSize = sizeof(SSTFooter);
        size_t expectedTotalSize = expectedDataSize + expectedMetadataSize + expectedFooterSize;
        std::cout << "📊 Expected size: ~" << expectedTotalSize << " bytes (data:" << expectedDataSize 
                  << " + metadata:" << expectedMetadataSize << " + footer:" << expectedFooterSize << ")" << std::endl;
    } else {
        std::cout << "❌ File was not created!" << std::endl;
        return;
    }
    
    SST sst;
    int fd = open(filename.c_str(), O_RDONLY);
    assert(fd >= 0);
    
    // Debug: Read and display footer information
    struct stat st;
    fstat(fd, &st);
    size_t fileSize = st.st_size;
    
    SSTFooter footer;
    size_t footerOffset = fileSize - sizeof(SSTFooter);
    if (pread(fd, &footer, sizeof(SSTFooter), footerOffset) == sizeof(SSTFooter)) {
        std::cout << "📋 Footer info:" << std::endl;
        std::cout << "   numDataPages: " << footer.numDataPages << std::endl;
        std::cout << "   metadataStartOffset: " << footer.metadataStartOffset << std::endl;
        std::cout << "   dataOffset: " << footer.dataOffset << std::endl;
        std::cout << "   globalMinKey: " << footer.globalMinKey << std::endl;
        std::cout << "   globalMaxKey: " << footer.globalMaxKey << std::endl;
        std::cout << "   hasBTree: " << (footer.hasBTree ? "true" : "false") << std::endl;
    } else {
        std::cout << "❌ Failed to read footer" << std::endl;
        close(fd);
        return;
    }
    
    try {
        // Test finding existing keys
        std::cout << "🔍 Searching for key 10..." << std::endl;
        assert(sst.binarySearch(fd, 10) == 100);
        std::cout << "✅ Found key 10 with value 100" << std::endl;
        
        // Reopen file for next search (since binarySearch closes it)
        close(fd);
        fd = open(filename.c_str(), O_RDONLY);
        assert(sst.binarySearch(fd, 30) == 300);
        std::cout << "✅ Found key 30 with value 300" << std::endl;
        
        close(fd);
        fd = open(filename.c_str(), O_RDONLY);
        assert(sst.binarySearch(fd, 50) == 500);
        std::cout << "✅ Found key 50 with value 500" << std::endl;
        
    } catch (const std::runtime_error& e) {
        close(fd);
        std::filesystem::remove(filename);
        throw;
    }
    
    // Clean up
    std::filesystem::remove(filename);
    std::cout << "✅ Basic binary search test passed!" << std::endl;
}

/* 
Test 2: Key not found
*/
void testKeyNotFound() {
    std::cout << "\n=== Test 2: Key Not Found ===" << std::endl;
    
    std::string filename = "./test_notfound_sst.bin";
    std::vector<std::pair<uint64_t, uint64_t>> testData = {
        {10, 100}, {30, 300}, {50, 500}
    };
    
    DB::createSSTFile(filename, testData);
    
    SST sst;
    int fd = open(filename.c_str(), O_RDONLY);
    assert(fd >= 0);
    
    try {
        // Try to find a key that doesn't exist
        sst.binarySearch(fd, 25);  // Should throw exception
        assert(false);  // Should never reach here
    } catch (const std::runtime_error& e) {
        std::cout << "✅ Correctly threw exception for missing key: " << e.what() << std::endl;
    }
    
    std::filesystem::remove(filename);
    std::cout << "✅ Key not found test passed!" << std::endl;
}

/*
Test 3: Large file with multiple buffer chunks
*/
void testLargeFileBinarySearch() {
    std::cout << "\n=== Test 3: Large File Binary Search ===" << std::endl;
    
    std::string filename = "./test_large_sst.bin";
    std::vector<std::pair<uint64_t, uint64_t>> testData;
    
    // Create 1000 records (will span multiple 4KB buffers)
    for (uint64_t i = 1; i <= 1000; i++) {
        testData.push_back({i * 10, i * 100});  // keys: 10, 20, 30, ..., 10000
    }
    
    DB::createSSTFile(filename, testData);
    
    SST sst;
    
    // Test searching for keys in different buffer chunks
    std::vector<uint64_t> testKeys = {10, 500, 2560, 5000, 9990, 10000};  // Spread across file
    std::vector<uint64_t> expectedValues = {100, 5000, 25600, 50000, 99900, 100000};
    
    for (size_t i = 0; i < testKeys.size(); i++) {
        int fd = open(filename.c_str(), O_RDONLY);
        assert(fd >= 0);
        
        try {
            uint64_t result = sst.binarySearch(fd, testKeys[i]);
            assert(result == expectedValues[i]);
            std::cout << "✅ Found key " << testKeys[i] << " with value " << result << std::endl;
        } catch (const std::runtime_error& e) {
            close(fd);
            std::filesystem::remove(filename);
            throw;
        }
    }
    
    std::filesystem::remove(filename);
    std::cout << "✅ Large file binary search test passed!" << std::endl;
}

// Test 4: Edge cases
void testEdgeCases() {
    std::cout << "\n=== Test 4: Edge Cases ===" << std::endl;
    
    // Test single record file
    std::string filename = "./test_single_sst.bin";
    std::vector<std::pair<uint64_t, uint64_t>> testData = {{42, 4200}};
    
    DB::createSSTFile(filename, testData);
    
    SST sst;
    int fd = open(filename.c_str(), O_RDONLY);
    assert(fd >= 0);
    
    try {
        uint64_t result = sst.binarySearch(fd, 42);
        assert(result == 4200);
        std::cout << "✅ Single record file test passed!" << std::endl;
    } catch (const std::runtime_error& e) {
        close(fd);
        std::filesystem::remove(filename);
        throw;
    }
    
    std::filesystem::remove(filename);
    
    // Test empty file
    std::string emptyFilename = "./test_empty_sst.bin";
    std::ofstream emptyFile(emptyFilename, std::ios::binary);
    emptyFile.close();
    
    fd = open(emptyFilename.c_str(), O_RDONLY);
    assert(fd >= 0);
    
    try {
        sst.binarySearch(fd, 1);  // Should throw exception
        assert(false);  // Should never reach here
    } catch (const std::runtime_error& e) {
        std::cout << "✅ Empty file correctly threw exception: " << e.what() << std::endl;
    }
    
    std::filesystem::remove(emptyFilename);
    std::cout << "✅ Edge cases test passed!" << std::endl;
}

/* 
Test 5: Buffer caching efficiency test
*/
void testBufferCaching() {
    std::cout << "\n=== Test 5: Buffer Caching Test ===" << std::endl;
    
    std::string filename = "./test_cache_sst.bin";
    std::vector<std::pair<uint64_t, uint64_t>> testData;
    
    // Create exactly 512 records (2 full 4KB buffers of 256 records each)
    for (uint64_t i = 1; i <= 512; i++) {
        testData.push_back({i, i * 10});
    }
    
    DB::createSSTFile(filename, testData);
    
    SST sst;
    
    // Search for keys that should be in the same buffer chunk to test caching
    // Records 1-256 should be in first buffer, 257-512 in second buffer
    std::vector<uint64_t> firstBufferKeys = {1, 50, 100, 150, 200, 256};
    std::vector<uint64_t> secondBufferKeys = {257, 300, 400, 450, 500, 512};
    
    // Test first buffer keys
    std::cout << "Testing first buffer chunk (records 1-256):" << std::endl;
    for (uint64_t key : firstBufferKeys) {
        int fd = open(filename.c_str(), O_RDONLY);
        assert(fd >= 0);
        
        uint64_t result = sst.binarySearch(fd, key);
        assert(result == key * 10);
        std::cout << "✅ Found key " << key << " with value " << result << std::endl;
    }
    
    // Test second buffer keys
    std::cout << "Testing second buffer chunk (records 257-512):" << std::endl;
    for (uint64_t key : secondBufferKeys) {
        int fd = open(filename.c_str(), O_RDONLY);
        assert(fd >= 0);
        
        uint64_t result = sst.binarySearch(fd, key);
        assert(result == key * 10);
        std::cout << "✅ Found key " << key << " with value " << result << std::endl;
    }
    
    std::filesystem::remove(filename);
    std::cout << "✅ Buffer caching test passed!" << std::endl;
}

/*
DEPRECATED: As we add metadata pages, this test may need adjustments
Test 6: findStartPosition basic functionality

// */
// void testFindStartPositionBasic() {
//     std::cout << "\n=== Test 6: FindStartPosition Basic ===" << std::endl;
    
//     std::string filename = "./test_findstart_basic.bin";
//     std::vector<std::pair<uint64_t, uint64_t>> testData = {
//         {10, 100}, {20, 200}, {30, 300}, {40, 400}, {50, 500}, {60, 600}
//     };
    
//     DB::createSSTFile(filename, testData);
    
//     SST sst;
//     int fd = open(filename.c_str(), O_RDONLY);
//     assert(fd >= 0);
    
//     try {
//         // Test finding exact keys
//         size_t pos = sst.findStartPosition(fd, 30, testData.size());
//         assert(pos == 2); // 30 is at index 2 (0-based)
//         std::cout << "✅ Found start position for key 30: " << pos << std::endl;
        
//         close(fd);
//         fd = open(filename.c_str(), O_RDONLY);
//         pos = sst.findStartPosition(fd, 10, testData.size());
//         assert(pos == 0); // 10 is at index 0
//         std::cout << "✅ Found start position for key 10: " << pos << std::endl;
        
//         close(fd);
//         fd = open(filename.c_str(), O_RDONLY);
//         pos = sst.findStartPosition(fd, 60, testData.size());
//         assert(pos == 5); // 60 is at index 5
//         std::cout << "✅ Found start position for key 60: " << pos << std::endl;
        
//     } catch (const std::runtime_error& e) {
//         close(fd);
//         std::filesystem::remove(filename);
//         throw;
//     }
    
//     close(fd);
//     std::filesystem::remove(filename);
//     std::cout << "✅ FindStartPosition basic test passed!" << std::endl;
// }

/*
DEPRECATED: As we add metadata pages, this test may need adjustments
Test 7: findStartPosition with keys not in file (>= behavior)
Key doesn't necessarily exist, should find first key greater
than or equal to search key
// */
// void testFindStartPositionGreaterEqual() {
//     std::cout << "\n=== Test 7: FindStartPosition >= Behavior ===" << std::endl;
    
//     std::string filename = "./test_findstart_ge.bin";
//     std::vector<std::pair<uint64_t, uint64_t>> testData = {
//         {10, 100}, {30, 300}, {50, 500}, {70, 700}, {90, 900}
//     };
    
//     DB::createSSTFile(filename, testData);
    
//     SST sst;
//     int fd = open(filename.c_str(), O_RDONLY);
//     assert(fd >= 0);
    
//     try {
//         // Test finding first key >= search key when exact key doesn't exist
//         size_t pos = sst.findStartPosition(fd, 25, testData.size());
//         assert(pos == 1); // Should find 30 (index 1) as first key >= 25
//         std::cout << "✅ Found start position for key >= 25: " << pos << " (key 30)" << std::endl;
        
//         close(fd);
//         fd = open(filename.c_str(), O_RDONLY);
//         pos = sst.findStartPosition(fd, 5, testData.size());
//         assert(pos == 0); // Should find 10 (index 0) as first key >= 5
//         std::cout << "✅ Found start position for key >= 5: " << pos << " (key 10)" << std::endl;
        
//         close(fd);
//         fd = open(filename.c_str(), O_RDONLY);
//         pos = sst.findStartPosition(fd, 60, testData.size());
//         assert(pos == 3); // Should find 70 (index 3) as first key >= 60
//         std::cout << "✅ Found start position for key >= 60: " << pos << " (key 70)" << std::endl;
        
//     } catch (const std::runtime_error& e) {
//         close(fd);
//         std::filesystem::remove(filename);
//         throw;
//     }
    
//     close(fd);
//     std::filesystem::remove(filename);
//     std::cout << "✅ FindStartPosition >= behavior test passed!" << std::endl;
// }

/*
DEPRECATED: As we add metadata pages, this test may need adjustments
Test 8: findStartPosition with large file (multiple buffers)
// */
// void testFindStartPositionLargeFile() {
//     std::cout << "\n=== Test 8: FindStartPosition Large File ===" << std::endl;
    
//     std::string filename = "./test_findstart_large.bin";
//     std::vector<std::pair<uint64_t, uint64_t>> testData;
    
//     // Create 1000 records (multiple 4KB buffers)
//     for (uint64_t i = 1; i <= 1000; i++) {
//         testData.push_back({i * 10, i * 100}); // keys: 10, 20, 30, ..., 10000
//     }
    
//     DB::createSSTFile(filename, testData);
    
//     SST sst;
    
//     // Test finding positions across different buffer chunks
//     struct TestCase {
//         uint64_t searchKey;
//         size_t expectedPos;
//         std::string description;
//     };
    
//     std::vector<TestCase> testCases = {
//         {10, 0, "first record"},
//         {500, 49, "middle of first buffer chunk"},
//         {2560, 255, "start of second buffer chunk"},
//         {5000, 499, "middle of file"},
//         {9990, 998, "near end"},
//         {10000, 999, "last record"}
//     };
    
//     for (const auto& testCase : testCases) {
//         int fd = open(filename.c_str(), O_RDONLY);
//         assert(fd >= 0);
        
//         try {
//             size_t pos = sst.findStartPosition(fd, testCase.searchKey, testData.size());
//             assert(pos == testCase.expectedPos);
//             std::cout << "✅ Found start position for " << testCase.description 
//                       << " (key " << testCase.searchKey << "): " << pos << std::endl;
//         } catch (const std::runtime_error& e) {
//             close(fd);
//             std::filesystem::remove(filename);
//             throw;
//         }
//         close(fd);
//     }
    
//     std::filesystem::remove(filename);
//     std::cout << "✅ FindStartPosition large file test passed!" << std::endl;
// }

/*
DEPRECATED: As we add metadata pages, this test may need adjustments
Test 9: findStartPosition edge cases
Include single record file, empty file, key larger than all records
// */
// void testFindStartPositionEdgeCases() {
//     std::cout << "\n=== Test 9: FindStartPosition Edge Cases ===" << std::endl;
    
//     // Test with single record
//     std::string filename = "./test_findstart_single.bin";
//     std::vector<std::pair<uint64_t, uint64_t>> testData = {{42, 4200}};
    
//     DB::createSSTFile(filename, testData);
    
//     SST sst;
//     int fd = open(filename.c_str(), O_RDONLY);
//     assert(fd >= 0);
    
//     try {
//         // Test finding the single record
//         size_t pos = sst.findStartPosition(fd, 42, testData.size());
//         assert(pos == 0);
//         std::cout << "✅ Single record test: found position " << pos << std::endl;
        
//         close(fd);
//         fd = open(filename.c_str(), O_RDONLY);
        
//         // Test finding key smaller than the single record
//         pos = sst.findStartPosition(fd, 10, testData.size());
//         assert(pos == 0); // Should still return position 0
//         std::cout << "✅ Key smaller than single record: found position " << pos << std::endl;
        
//     } catch (const std::runtime_error& e) {
//         close(fd);
//         std::filesystem::remove(filename);
//         throw;
//     }
    
//     close(fd);
//     std::filesystem::remove(filename);
    
//     // Test with empty file
//     std::string emptyFilename = "./test_findstart_empty.bin";
//     std::ofstream emptyFile(emptyFilename, std::ios::binary);
//     emptyFile.close();
    
//     fd = open(emptyFilename.c_str(), O_RDONLY);
//     assert(fd >= 0);
    
//     try {
//         sst.findStartPosition(fd, 1, 0); // Should throw exception
//         assert(false); // Should never reach here
//     } catch (const std::runtime_error& e) {
//         std::cout << "✅ Empty file correctly threw exception: " << e.what() << std::endl;
//     }
    
//     close(fd);
//     std::filesystem::remove(emptyFilename);
    
//     // Test key larger than all records
//     filename = "./test_findstart_toolarge.bin";
//     testData = {{10, 100}, {20, 200}, {30, 300}};
//     DB::createSSTFile(filename, testData);
    
//     fd = open(filename.c_str(), O_RDONLY);
//     assert(fd >= 0);
    
//     try {
//         sst.findStartPosition(fd, 100, testData.size()); // Key larger than all records
//         assert(false); // Should throw exception since no key >= 100 exists
//     } catch (const std::runtime_error& e) {
//         std::cout << "✅ Key larger than all records correctly threw exception: " << e.what() << std::endl;
//     }
    
//     close(fd);
//     std::filesystem::remove(filename);
//     std::cout << "✅ FindStartPosition edge cases test passed!" << std::endl;
// }


int main() {
    std::cout << "🧪 Starting SST Binary Search Tests..." << std::endl;
    
    try {
        // Binary Search Tests
        testBasicBinarySearch();
        testKeyNotFound();
        testLargeFileBinarySearch();
        testEdgeCases();
        testBufferCaching();

        // DEPRECATED: As we add metadata pages, this test may need adjustments
        // we no longer run these tests because we change to block search and min/max key for scan
        // // FindStartPosition Tests
        // testFindStartPositionBasic();
        // testFindStartPositionGreaterEqual();
        // testFindStartPositionLargeFile();
        // testFindStartPositionEdgeCases();

        
        std::cout << "\n🎉 All SST Binary Search  tests passed successfully!" << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "\n❌ Test failed with exception: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}
