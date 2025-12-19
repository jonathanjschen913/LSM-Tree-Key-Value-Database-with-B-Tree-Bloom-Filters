#include "../includes/DB.h"
#include <vector>
#include <random>
#include <fstream>
#include <filesystem>
#include <chrono>
#include <iostream>
/*
This experiment tests GET performance in a continuous fashion
Experiment Set up:
1. Separately Test for Binary Search and B-tree Search methods.
2. Buffer pool size fixed at 10MB (2560 pages), eviction kicks in as data size grows
3. 10 queries per data size to compute average throughput and latency
4. Use memtable size of 1MB, default buffer pool size (10MB)
5. Data insert continuously from 1MB to 1024MB
*/

uint64_t TOTAL_PAIRS = 65536; // 1MB = 65536 pairs
std::mt19937 gen(42); // fixed seed for reproducibility
std::vector<uint64_t> sizes = []() {
    std::vector<uint64_t> v;
    for (uint64_t s = 1; s <= 1024; s *= 2) {
        v.push_back(s); 
    }
    return v;
}();

double testSearchMethod(DB& db, uint64_t currentSize, uint64_t targetSize, bool useBTree, int num_queries = 20) {
    // Insert new data
    for (uint64_t key = currentSize; key < targetSize; key++) {
        db.put(key, key * 10);
    }
    
    // Generate test queries based on key ranges
    std::uniform_int_distribution<uint64_t> dis(0, targetSize-1);
    std::vector<uint64_t> random_keys_mixed;

    // Generate half positive queries, half negative queries
    for (int i = 0; i < num_queries / 2; ++i) {
        random_keys_mixed.push_back(dis(gen));
    }
    std::uniform_int_distribution<uint64_t> dis_neg(targetSize, targetSize * 2 - 1);
    for (int i = num_queries / 2; i < num_queries; ++i) {
        random_keys_mixed.push_back(dis_neg(gen));
    }
    std::shuffle(random_keys_mixed.begin(), random_keys_mixed.end(), gen);
    
    // Configure search method
    db.setBTreeMode(useBTree);
    // Disable Bloom filter for this test as we did this test for step 2
    db.setBloomEnabled(false);
    
    // Run queries (no buffer clear - continuous state)
    auto start = std::chrono::high_resolution_clock::now();
    
    for (int i = 0; i < num_queries; ++i) {
        try {
            db.get(random_keys_mixed[i]);
        } catch (...) {}
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double, std::milli> elapsed = end - start;
    
    return (num_queries * 16.0) / (elapsed.count() / 1000.0) / 1e6; // MB/s
}

int main() {
    std::cout << "🚀 Starting GET Combined Performance Test (Separate Runs)" << std::endl;
    
    std::vector<int> memSizes = {1};
    int numQueries = 10; 
    
    for (int memSize : memSizes) {
        std::cout << "\n=== Testing with " << memSize << "MB memory ===" << std::endl;
        
        std::ofstream getFile("get_combined_results_single_" + std::to_string(memSize) + "MB.csv");
        getFile << "Type,Throughput(MB/s),Latency(ms),Size" << std::endl;
        
        // Test Binary Search (separate run)
        std::cout << "\n🔍 Running Binary Search Tests..." << std::endl;
        // timestamp
        std::time_t binaryStartTime = std::time(nullptr);
        std::string binaryDBName = "combined_get_DB_" +   std::to_string(binaryStartTime) + "_" + std::to_string(memSize) + "MB";
        DB binaryDB(binaryDBName, memSize * TOTAL_PAIRS);
        
        uint64_t currentSize = 0;
        for (auto targetSizeMB : sizes) {
            uint64_t targetSize = targetSizeMB * TOTAL_PAIRS;
            std::cout << "📏 Binary Search: " << targetSizeMB << "MB..." << std::endl;
            
            double binaryThroughput = testSearchMethod(binaryDB, currentSize, targetSize, false, numQueries);
            double binaryLatency = numQueries/ (binaryThroughput / 16.0 * 1e6) * 1000.0; // Calculate latency
            std::cout << "Binary Search Throughput: " << binaryThroughput << " MB/s" << std::endl;
            std::cout << "Binary Search Latency: " << binaryLatency << " ms" << std::endl;
            
            getFile << "Binary," << binaryThroughput << "," << binaryLatency << "," << targetSizeMB << std::endl;
            currentSize = targetSize;
        }
        
        // Test B-tree Search (separate run)
        std::cout << "\n🌲 Running B-tree Tests..." << std::endl;
        // Timestamp 
        std::time_t btreeStartTime = std::time(nullptr);
        std::string btreeDBName = "btreeDB_" + std::to_string(btreeStartTime) + "_" + std::to_string(memSize) + "MB";
        DB btreeDB(btreeDBName, memSize * TOTAL_PAIRS);
        
        currentSize = 0;
        for (auto targetSizeMB : sizes) {
            uint64_t targetSize = targetSizeMB * TOTAL_PAIRS;
            std::cout << "📏 B-tree: " << targetSizeMB << "MB..." << std::endl;
            
            double btreeThroughput = testSearchMethod(btreeDB, currentSize, targetSize, true, numQueries);
            double btreeLatency = numQueries / (btreeThroughput / 16.0 * 1e6) * 1000.0; // Calculate latency
            std::cout << "B-tree Throughput: " << btreeThroughput << " MB/s" << std::endl;
            std::cout << "B-tree Latency: " << btreeLatency << " ms" << std::endl;
            
            getFile << "BTree," << btreeThroughput << "," << btreeLatency << "," << targetSizeMB << std::endl;
            currentSize = targetSize;
        }
        // Cleanup
        std::filesystem::remove_all(binaryDBName);
        std::filesystem::remove_all(btreeDBName);
        getFile.close();
        std::cout << "✅ Results written to: get_combined_results_" << memSize << "MB.csv" << std::endl;
    }
    
    std::cout << "\n🎉 GET Combined Performance Test completed!" << std::endl;
    return 0;
}
