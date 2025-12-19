#include "../includes/DB.h"
#include <vector>
#include <random>
#include <fstream>
#include <filesystem>
#include <chrono>
#include <iostream>

/*
This experiment tests PUT, GET, and SCAN performance in a continuous fashion
Experiment Configurations:
1. 1MB, 4MB memTable sizes
2. Buffer pool size fixed at 10MB (2560 pages), eviction kicks in as data size grows
4. Data sizes inserts continuously from 1MB to 1024MB 
5. For get experiment - runs 10 get operations (half positive, half negative queries) 
to compute average throughput and latency
6. For scan experiment - runs 10 scan positive operations (each scanning 1000 keys), with
uniformly random start key position

3 GROUP Tests:
1. Put (standalone), with different memTable sizes
2. Get (BTree + Bloom filter (point queries have not cached in Buffer Pool) + Btree + Bloom filter (point queries cached in Buffer Pool))
3. Scan (BTree + warm cache with Buffer Pool)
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

struct PerformanceResults {
    double put_throughput;
    double put_latency;
    double get_btree_bloom_cold_throughput;
    double get_btree_bloom_cold_latency;
    double get_btree_bloom_warm_throughput;
    double get_btree_bloom_warm_latency;
    double scan_throughput;
    double scan_latency;
};

PerformanceResults testComprehensiveTest(DB& db, uint64_t currentSize, uint64_t targetSize, int num_queries = 10) {
    PerformanceResults results = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
    
    // Group 1: PUT (standalone)
    std::cout << "📥 Testing PUT performance..." << std::endl;
    double put_total_bytes = (targetSize - currentSize) * 16.0;
    auto put_start = std::chrono::high_resolution_clock::now();
    
    for (uint64_t key = currentSize; key < targetSize; key++) {
        db.put(key, key * 10);
    }
    
    auto put_end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double, std::milli> put_elapsed = put_end - put_start;
    
    results.put_throughput = put_total_bytes / (put_elapsed.count() / 1000.0) / 1e6;
    results.put_latency = put_elapsed.count() / (targetSize - currentSize);
    
    // Generate test queries
    std::uniform_int_distribution<uint64_t> dis(0, targetSize-1);
    std::vector<uint64_t> random_keys_mixed;
    std::vector<std::pair<uint64_t, uint64_t>> scan_ranges;
    
    for (int i = 0; i < num_queries / 2; ++i) {
        random_keys_mixed.push_back(dis(gen));
    }
    std::uniform_int_distribution<uint64_t> dis_neg(targetSize, targetSize * 2 - 1);
    for (int i = num_queries / 2; i < num_queries; ++i) {
        random_keys_mixed.push_back(dis_neg(gen));
    }
    // Shuffle the queries to get mixed access pattern
    std::shuffle(random_keys_mixed.begin(), random_keys_mixed.end(), gen);
    
    // All in range random scan queries, scan 1000 keys each
    for (int i = 0; i < num_queries; i++) {
        uint64_t start = dis(gen);
        uint64_t end = std::min(start + 1000, targetSize-1);
        scan_ranges.push_back({start, end});
    }

    
    // Group 2: GET with Bloom filter before caching random keys
    std::cout << "🔍 Testing GET B-tree with Bloom (before caching random keys)..." << std::endl;
    auto get_btree_bloom_start = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < num_queries; ++i) {
        try {
            db.get(random_keys_mixed[i]);
        } catch (...) {}
    }
    
    auto get_btree_bloom_end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double, std::milli> get_btree_bloom_elapsed = get_btree_bloom_end - get_btree_bloom_start;
    
    results.get_btree_bloom_cold_throughput = (num_queries * 16.0) / (get_btree_bloom_elapsed.count() / 1000.0) / 1e6;
    results.get_btree_bloom_cold_latency = get_btree_bloom_elapsed.count() / num_queries;

    // GET with Bloom filter test after warm up cache, test if Buffer Pool helps with optimize Get performance
    std::cout << "🔍 Testing GET B-tree with Bloom (after caching random keys)..." << std::endl;
    auto get_btree_bloom_warm_cache_start = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < num_queries; ++i) {
        try {
            db.get(random_keys_mixed[i]);
        } catch (...) {}
    }
    auto get_btree_bloom_warm_cache_end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double, std::milli> get_btree_bloom_warm_cache_elapsed = get_btree_bloom_warm_cache_end - get_btree_bloom_warm_cache_start;
    
    results.get_btree_bloom_warm_throughput = (num_queries * 16.0) / (get_btree_bloom_warm_cache_elapsed.count() / 1000.0) / 1e6;
    results.get_btree_bloom_warm_latency = get_btree_bloom_warm_cache_elapsed.count() / num_queries;

    // Group 3: SCAN with Buffer Pool with warm cache
    std::cout << "📊 Testing SCAN performance..." << std::endl;
    double scan_total_bytes = 0;
    auto scan_start = std::chrono::high_resolution_clock::now();
    
    for (int i = 0; i < num_queries; i++) {
        auto scan_result = db.scan(scan_ranges[i].first, scan_ranges[i].second);
        scan_total_bytes += scan_result.size() * 16.0;
    }
    
    auto scan_end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double, std::milli> scan_elapsed = scan_end - scan_start;
    
    results.scan_throughput = scan_total_bytes / (scan_elapsed.count() / 1000.0) / 1e6;
    results.scan_latency = scan_elapsed.count() / num_queries;
    
    return results;
}



int main() {
    std::cout << "🚀 Starting Continuous DB Performance Test" << std::endl;
    
    std::vector<int> memSizes = {1, 4};
    int numQueries = 10;
      // Create output files for PUT and SCAN for memtable size comparisons
    std::ofstream putFile("put_results.csv");
    std::ofstream scanFile("scan_results.csv");
    putFile << "Throughput(MB/s),Latency(ms),Size,MemSize" << std::endl;
    scanFile << "Throughput(MB/s),Latency(ms),Size,MemSize" << std::endl;
    
    for (int memSize : memSizes) {
        std::cout << "\n=== Testing with " << memSize << "MB memory ===" << std::endl;
        std::time_t now = std::time(nullptr);
        std::string DBName = "testComprehensiveDB_" +std::to_string(now) + "_" + std::to_string(memSize) + "MB";
        std::ofstream bloomFile("get_bloom_results_" + std::to_string(memSize) + "MB.csv");
        bloomFile << "Throughput(MB/s),Latency(ms),Size,Type" << std::endl;
        try {
            DB db(DBName, memSize * TOTAL_PAIRS);
            db.setBTreeMode(true);
            db.setBloomEnabled(true);
            uint64_t currentSize = 0;
            for (auto targetSizeMB : sizes) {
                uint64_t targetSize = targetSizeMB * TOTAL_PAIRS;
                std::cout << "\n📏 Testing up to " << targetSizeMB << "MB (" << targetSize << " pairs)" << std::endl;
                PerformanceResults results = testComprehensiveTest(db, currentSize, targetSize, numQueries);

                // Write results
                putFile << results.put_throughput << "," << results.put_latency << "," << targetSizeMB << "," << memSize << std::endl;
                bloomFile << results.get_btree_bloom_cold_throughput << "," << results.get_btree_bloom_cold_latency << "," << targetSizeMB << ",Cold" << std::endl;
                bloomFile << results.get_btree_bloom_warm_throughput << "," << results.get_btree_bloom_warm_latency << "," << targetSizeMB << ",Warm" << std::endl;
                scanFile << results.scan_throughput << "," << results.scan_latency << "," << targetSizeMB << "," << memSize << std::endl;
               
            
                std::cout << "Results for " << targetSizeMB << "MB:" << std::endl;
                std::cout << "Put throughput: " << results.put_throughput << " MB/s, latency: " << results.put_latency << " ms" << std::endl;
                std::cout << "Get (cold cache with bloom) throughput: " << results.get_btree_bloom_cold_throughput << " MB/s, latency: " << results.get_btree_bloom_cold_latency << " ms" << std::endl;
                std::cout << "Get (warm cache with bloom) throughput: " << results.get_btree_bloom_warm_throughput << " MB/s, latency: " << results.get_btree_bloom_warm_latency << " ms" << std::endl;
                std::cout << "Scan (warm cache) throughput: " << results.scan_throughput << " MB/s, latency: " << results.scan_latency << " ms" << std::endl;

                // Flush files
                putFile.flush();
                bloomFile.flush();
                scanFile.flush();
                currentSize = targetSize;
            }
            
        } catch (const std::exception& e) {
            std::cerr << "❌ Test failed: " << e.what() << std::endl;
        }
        // Cleanup
        std::filesystem::remove_all(DBName);
        bloomFile.close();
    }
    putFile.close();
    scanFile.close();
    
    std::cout << "\n🎉 Comprehensive Performance Test completed!" << std::endl;
    return 0;
}
