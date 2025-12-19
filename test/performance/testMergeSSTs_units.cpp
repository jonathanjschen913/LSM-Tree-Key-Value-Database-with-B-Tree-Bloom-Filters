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
#include <chrono>
#include "../includes/DB.h"
#include "../includes/SST.h"
#include "../includes/global.h"

/*
Unit tests for mergeSSTs helper methods
Tests individual helper functions used in the 3-buffer merge operation
*/
// Helper methods are already public in DB class, so we can use DB directly
void testFillInputBufferFromSST() {
    std::cout << "\n=== Unit Test 2: fillInputBufferFromSST ===" << std::endl;
    
    // Create test data larger than buffer size to test streaming
    std::vector<std::pair<uint64_t, uint64_t>> testData;
    for (uint64_t i = 1; i <= 1000; i++) {
        testData.push_back({i, i * 10});
    }

    std::filesystem::remove_all("./testBufferFill");
    std::filesystem::create_directory("./testBufferFill");
    try {
        DB db("testBufferFill", 10);
        std::string testFile = "./testBufferFill/SST_11234_0.bin";
        DB::createSSTFile(testFile, testData);


        int fd = open(testFile.c_str(), O_RDONLY);
        assert(fd >= 0);
        
        std::vector<std::pair<uint64_t, uint64_t>> buffer;
        size_t filePosition = 0;
        size_t totalRecords = testData.size();
        size_t dataStart = 0;
        size_t maxRecords = 100; // Test with smaller buffer
        
        // Test first buffer fill
        bool success = db.fillInputBufferFromSST(fd, buffer, maxRecords, 
                                                filePosition, totalRecords, dataStart);
        
        assert(success);
        assert(buffer.size() == maxRecords);
        assert(filePosition == maxRecords);
        
        // Verify buffer contents
        for (size_t i = 0; i < buffer.size(); i++) {
            assert(buffer[i].first == i + 1);
            assert(buffer[i].second == (i + 1) * 10);
        }
        
        std::cout << "✅ First buffer fill: " << buffer.size() << " records loaded" << std::endl;
        
        // Test second buffer fill
        buffer.clear();
        success = db.fillInputBufferFromSST(fd, buffer, maxRecords, 
                                          filePosition, totalRecords, dataStart);
        
        assert(success);
        assert(buffer.size() == maxRecords);
        assert(filePosition == 2 * maxRecords);
        
        // Verify second buffer starts from correct position
        assert(buffer[0].first == maxRecords + 1);
        assert(buffer[0].second == (maxRecords + 1) * 10);
        
        std::cout << "✅ Second buffer fill: " << buffer.size() << " records loaded" << std::endl;
        
        // Test buffer fill at end of file
        filePosition = totalRecords - 50; // Near end
        buffer.clear();
        success = db.fillInputBufferFromSST(fd, buffer, maxRecords, 
                                          filePosition, totalRecords, dataStart);
        
        assert(success);
        assert(buffer.size() == 50); // Should only get remaining records
        assert(filePosition == totalRecords);
        
        std::cout << "✅ End-of-file buffer fill: " << buffer.size() << " records loaded" << std::endl;
        
        // Test buffer fill beyond end of file
        buffer.clear();
        success = db.fillInputBufferFromSST(fd, buffer, maxRecords, 
                                          filePosition, totalRecords, dataStart);
        
        assert(!success); // Should fail
        assert(buffer.empty());
        
        std::cout << "✅ Beyond-EOF buffer fill correctly failed" << std::endl;
        
        close(fd);
        
    } catch (const std::exception& e) {
        std::cerr << "❌ fillInputBufferFromSST test failed: " << e.what() << std::endl;
        throw;
    }
    
    std::filesystem::remove_all("./testBufferFill");
    
    std::cout << "✅ fillInputBufferFromSST test passed!" << std::endl;
}

void testSelectNextRecord() {
    std::cout << "\n=== Unit Test 3: selectNextRecord ===" << std::endl;
    
    DB db("testSelectRecord", 10);
    
    // Test case 1: Normal merge selection
    std::vector<std::pair<uint64_t, uint64_t>> buffer1 = {{10, 100}, {30, 300}, {50, 500}};
    std::vector<std::pair<uint64_t, uint64_t>> buffer2 = {{20, 200}, {40, 400}, {60, 600}};
    
    size_t idx1 = 0, idx2 = 0;
    
    // Should select 10 from buffer1
    auto [key1, value1] = db.selectNextRecord(buffer1, buffer2, idx1, idx2);
    assert(key1 == 10 && value1 == 100);
    assert(idx1 == 1 && idx2 == 0);
    
    // Should select 20 from buffer2
    auto [key2, value2] = db.selectNextRecord(buffer1, buffer2, idx1, idx2);
    assert(key2 == 20 && value2 == 200);
    assert(idx1 == 1 && idx2 == 1);
    
    std::cout << "✅ Normal merge selection works" << std::endl;
    
    // Test case 2: Duplicate key handling (buffer2 should win)
    std::vector<std::pair<uint64_t, uint64_t>> buffer3 = {{25, 250}};
    std::vector<std::pair<uint64_t, uint64_t>> buffer4 = {{25, 2500}}; // Same key, different value
    
    idx1 = 0; idx2 = 0;
    auto [key3, value3] = db.selectNextRecord(buffer3, buffer4, idx1, idx2);
    assert(key3 == 25 && value3 == 2500); // buffer4 (newer) should win
    assert(idx1 == 1 && idx2 == 1); // Both indices advanced
    
    std::cout << "✅ Duplicate key handling: newer file wins" << std::endl;
    
    // Test case 3: Buffer1 exhausted
    std::vector<std::pair<uint64_t, uint64_t>> buffer5 = {};
    std::vector<std::pair<uint64_t, uint64_t>> buffer6 = {{70, 700}};
    
    idx1 = 0; idx2 = 0;
    auto [key4, value4] = db.selectNextRecord(buffer5, buffer6, idx1, idx2);
    assert(key4 == 70 && value4 == 700);
    assert(idx1 == 0 && idx2 == 1);
    
    std::cout << "✅ Buffer1 exhausted: selects from buffer2" << std::endl;
    
    // Test case 4: Buffer2 exhausted
    std::vector<std::pair<uint64_t, uint64_t>> buffer7 = {{80, 800}};
    std::vector<std::pair<uint64_t, uint64_t>> buffer8 = {};
    
    idx1 = 0; idx2 = 0;
    auto [key5, value5] = db.selectNextRecord(buffer7, buffer8, idx1, idx2);
    assert(key5 == 80 && value5 == 800);
    assert(idx1 == 1 && idx2 == 0);
    
    std::cout << "✅ Buffer2 exhausted: selects from buffer1" << std::endl;
    
    std::filesystem::remove_all("./testSelectRecord");
    std::cout << "✅ selectNextRecord test passed!" << std::endl;
}

void testFlushOutputBuffer() {
    std::cout << "\n=== Unit Test 4: flushOutputBuffer ===" << std::endl;
    
    DB db("testFlushBuffer", 10);
    
    std::string testFile = "./test_flush_output.bin";
    std::ofstream outFile(testFile, std::ios::binary);
    
    // Create output buffer with test data
    std::vector<std::pair<uint64_t, uint64_t>> outputBuffer = {
        {10, 100}, {20, 200}, {30, 300}, {40, 400}
    };
    
    std::vector<BlockMetadata> metadataList;
    size_t currentOffset = 0;
    size_t recordSize = 16;
    
    try {
        // Test flushing the buffer
        db.flushOutputBuffer(outFile, outputBuffer, metadataList, currentOffset, recordSize);
        
        outFile.close();
        
        // Verify metadata was created
        assert(metadataList.size() == 1);
        BlockMetadata& metadata = metadataList[0];
        
        assert(metadata.offset == 0);
        assert(metadata.numRecords == outputBuffer.size());
        assert(metadata.minKey == 10);
        assert(metadata.maxKey == 40);
        assert(currentOffset == outputBuffer.size() * recordSize);
        
        std::cout << "✅ Metadata created correctly:" << std::endl;
        std::cout << "   offset: " << metadata.offset << std::endl;
        std::cout << "   numRecords: " << metadata.numRecords << std::endl;
        std::cout << "   minKey: " << metadata.minKey << std::endl;
        std::cout << "   maxKey: " << metadata.maxKey << std::endl;
        std::cout << "   currentOffset updated to: " << currentOffset << std::endl;
        
        // Verify file contents by reading back
        int fd = open(testFile.c_str(), O_RDONLY);
        assert(fd >= 0);
        
        for (size_t i = 0; i < outputBuffer.size(); i++) {
            uint64_t key, value;
            ssize_t keyBytes = pread(fd, &key, sizeof(uint64_t), i * 16);
            ssize_t valueBytes = pread(fd, &value, sizeof(uint64_t), i * 16 + 8);
            
            assert(keyBytes == sizeof(uint64_t));
            assert(valueBytes == sizeof(uint64_t));
            assert(key == outputBuffer[i].first);
            assert(value == outputBuffer[i].second);
        }
        
        close(fd);
        std::cout << "✅ File contents verified correctly" << std::endl;
        
    } catch (const std::exception& e) {
        outFile.close();
        std::cerr << "❌ flushOutputBuffer test failed: " << e.what() << std::endl;
        throw;
    }
    
    std::filesystem::remove(testFile);
    std::filesystem::remove_all("./testFlushBuffer");
    
    std::cout << "✅ flushOutputBuffer test passed!" << std::endl;
}


int main() {
    std::cout << "🧪 Starting mergeSSTs Unit Tests..." << std::endl;
    
    try {

        testFillInputBufferFromSST();
        testSelectNextRecord();
        testFlushOutputBuffer();
        
        std::cout << "\n🎉 All mergeSSTs unit tests passed successfully!" << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "\n❌ Unit test failed with exception: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}