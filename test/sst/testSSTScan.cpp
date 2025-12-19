#include <cassert>
#include <iostream>
#include <vector>
#include <cstdio>
#include <fstream>
#include "../includes/DB.h"
#include "../includes/global.h"
/*
Note: We did not test tombstone in this test
since this is our previous implementation (step 2) without tombstone support.
We add tombstone tests for later iterations.

- Test tombstone in testDBCompaction.cpp
*/
void verifySSTFileContent(const std::string& filename) {
    std::cout << "\n🔍 Verifying SST file: " << filename << std::endl;
    
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        std::cout << "❌ Failed to open file for verification" << std::endl;
        return;
    }
    
    // Get file size
    file.seekg(0, std::ios::end);
    size_t fileSize = file.tellg();
    file.seekg(0, std::ios::beg);
    
    std::cout << "📄 File size: " << fileSize << " bytes" << std::endl;
    
    // Read numBlocks
    uint64_t numBlocks;
    file.read(reinterpret_cast<char*>(&numBlocks), sizeof(uint64_t));
    std::cout << "📊 Number of blocks: " << numBlocks << std::endl;
    
    // Read block metadata
    std::cout << "\n📋 Block Metadata:" << std::endl;
    for (size_t i = 0; i < numBlocks; i++) {
        uint64_t offset, minKey, maxKey, numRecords;
        file.read(reinterpret_cast<char*>(&offset), sizeof(uint64_t));
        file.read(reinterpret_cast<char*>(&minKey), sizeof(uint64_t));
        file.read(reinterpret_cast<char*>(&maxKey), sizeof(uint64_t));
        file.read(reinterpret_cast<char*>(&numRecords), sizeof(uint64_t));
        
        std::cout << "  Block " << i << ": offset=" << offset 
                  << ", minKey=" << minKey << ", maxKey=" << maxKey 
                  << ", numRecords=" << numRecords << std::endl;
    }
    
    // Calculate metadata pages
    size_t metaDataHeaderSize = sizeof(uint64_t);
    size_t perBlockMetaSize = 32;
    size_t totalMetadataSize = metaDataHeaderSize + (numBlocks * perBlockMetaSize);
    size_t metadataPages = (totalMetadataSize + 4095) / 4096;
    
    std::cout << "\n📏 Calculated metadata pages: " << metadataPages << std::endl;
    
    // Skip to data section (after metadata pages)
    file.seekg(metadataPages * 4096, std::ios::beg);
    
    // Read and display actual data records
    std::cout << "\n📝 Data Records:" << std::endl;
    uint64_t key, value;
    size_t recordCount = 0;
    
    while (file.read(reinterpret_cast<char*>(&key), sizeof(uint64_t)) &&
           file.read(reinterpret_cast<char*>(&value), sizeof(uint64_t))) {
        
        // Stop if we hit padding (key=0, value=0)
        if (key == 0 && value == 0) {
            std::cout << "  [Padding detected, stopping read]" << std::endl;
            break;
        }
        
        std::cout << "  Record " << recordCount << ": " << key << " -> " << value << std::endl;
        recordCount++;
        
        // Safety check to prevent infinite loop
        if (recordCount > 1000) {
            std::cout << "  [Too many records, truncating display...]" << std::endl;
            break;
        }
    }
    
    std::cout << "✅ Total records read: " << recordCount << std::endl;
    file.close();
}

std::string setupSSTFile() {
    std::string filename = "./test_sst_scan.bin";
    std::vector<std::pair<uint64_t, uint64_t>> data = {
        {1, 10}, {2, 20}, {3, 30}, {5, 50}, {7, 70}, {10, 100}, {15, 150}
    };
    DB::createSSTFile(filename, data); // block size = 4 records
    return filename;
}

std::vector<std::pair<uint64_t, uint64_t>> testScanSomeKeys(const std::string& filename) {
    SST sst;
    sst.setSSTFileName(filename);
    std::vector<std::pair<uint64_t, uint64_t>> result;
    sst.scan(3, 10, result);

    // print result
    for (const auto& [k, v] : result) {
        std::cout << "result[" << k << "]: " << v << std::endl;
    }
    std::vector<std::pair<uint64_t, uint64_t>> expected = {
        {3, 30}, {5, 50}, {7, 70}, {10, 100}
    };
    assert(result == expected);
    std::cout << "scan(3, 10) [PASS]" << std::endl;
    return result;
}

std::vector<std::pair<uint64_t, uint64_t>> testScanEndLessThanStart(const std::string& filename) {
    SST sst;
    sst.setSSTFileName(filename);
    std::vector<std::pair<uint64_t, uint64_t>> result;
    sst.scan(10, 3, result); // end < start
    assert(result.empty());
    std::cout << "scan(10, 3) [PASS]" << std::endl;
    return result;
}

std::vector<std::pair<uint64_t, uint64_t>> testScanNoKeys(const std::string& filename) {
    SST sst;
    sst.setSSTFileName(filename);
    std::vector<std::pair<uint64_t, uint64_t>> result;
    sst.scan(20, 25, result); // no keys in this range
    assert(result.empty());
    std::cout << "scan(20, 25) [PASS]" << std::endl;
    return result;
}

std::vector<std::pair<uint64_t, uint64_t>> testScanAllKeys(const std::string& filename) {
    SST sst;
    sst.setSSTFileName(filename);
    std::vector<std::pair<uint64_t, uint64_t>> result;
    std::vector<std::pair<uint64_t, uint64_t>> data = {
        {1, 10}, {2, 20}, {3, 30}, {5, 50}, {7, 70}, {10, 100}, {15, 150}
    };
    sst.scan(1, 15, result);
    assert(result == data);
    std::cout << "scan(1, 15) [PASS]" << std::endl;
    return result;
}

std::vector<std::pair<uint64_t, uint64_t>> testScanNonBorderedKeys(const std::string& filename) {
    SST sst;
    sst.setSSTFileName(filename);
    std::vector<std::pair<uint64_t, uint64_t>> result;
    
    // Test with non-exact start and end keys
    // start=4 (doesn't exist, should find first key >= 4, which is 5)
    // end=12 (doesn't exist, should include all keys <= 12, which stops at 10)
    // Data: {1, 10}, {2, 20}, {3, 30}, {5, 50}, {7, 70}, {10, 100}, {15, 150}
    // Expected: {5, 50}, {7, 70}, {10, 100}
    // pass in empty tombstone set
    sst.scan(4, 12, result);
    
    std::vector<std::pair<uint64_t, uint64_t>> expected = {
        {5, 50}, {7, 70}, {10, 100}
    };
    
    assert(result == expected);
    std::cout << "scan(4, 12) non-bordered [PASS]" << std::endl;
    return result;
}



int main() {
    std::cout << "\n=====================[ CSC443 testSSTScan TESTS ]=====================" << std::endl;
    std::cout << "Running tests...\n" << std::endl;

    std::string filename = setupSSTFile();

    std::cout << "---------------------[ testScanSomeKeys() ]----------------------" << std::endl;
    auto resultSome = testScanSomeKeys(filename);
    for (const auto& [k, v] : resultSome) {
        std::cout << k << ": " << v << std::endl;
    }
    std::cout << "------------------------------------------------------------" << std::endl << std::endl;

    std::cout << "---------------------[ testScanNoKeys() ]----------------------" << std::endl;
    auto resultNone = testScanNoKeys(filename);
    // No output for empty result
    std::cout << "------------------------------------------------------------" << std::endl << std::endl;

    std::cout << "---------------------[ testScanAllKeys() ]----------------------" << std::endl;
    auto resultAll = testScanAllKeys(filename);
    for (const auto& [k, v] : resultAll) {
        std::cout << k << ": " << v << std::endl;
    }
    std::cout << "------------------------------------------------------------" << std::endl << std::endl;

    std::cout << "---------------------[ testScanEndLessThanStart() ]----------------------" << std::endl;
    auto resultInvalid = testScanEndLessThanStart(filename);
    // No output for empty result
    std::cout << "------------------------------------------------------------" << std::endl << std::endl;

    std::cout << "---------------------[ testScanNonBorderedKeys() ]----------------------" << std::endl;
    auto resultNonBordered = testScanNonBorderedKeys(filename);
    for (const auto& [k, v] : resultNonBordered) {
        std::cout << k << ": " << v << std::endl;
    }
    std::cout << "------------------------------------------------------------" << std::endl << std::endl;

    std::remove(filename.c_str());

    std::cout << "=====================[ SUMMARY ]============================" << std::endl;
    std::cout << "All tests passed! Total: " << 5 << std::endl;
    std::cout << "============================================================\n" << std::endl;
    return 0;
}
