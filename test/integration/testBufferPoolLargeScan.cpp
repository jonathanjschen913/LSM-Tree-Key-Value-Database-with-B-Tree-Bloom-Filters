#include <cassert>
#include <iostream>
#include <filesystem>
#include "../includes/DB.h"

int main() {
    std::string dbName = "filter/testBufferPool";
    std::filesystem::remove_all("./" + dbName);

    DB db(dbName, 100);
    db.setBTreeMode(true);

    // Insert 500 items to create multiple SST files
    std::cout << "Inserting 500 key-value pairs..." << std::endl;
    for (uint64_t i = 1; i <= 500; ++i) {
        db.put(i, i * 10);
    }


    // Buffer pool should be empty before any reads
    int beforeScan = db.getBufferPoolSize();
    std::cout << "BufferPool size before scan: " << beforeScan << std::endl;
    assert(beforeScan == 0);

    // Perform a large scan across multiple pages
    std::cout << "Performing scan from 50 to 250..." << std::endl;
    auto results = db.scan(50, 250);
    
    // Verify scan results
    assert(results.size() == 201); // 50 to 250 inclusive
    for (size_t i = 0; i < results.size(); ++i) {
        assert(results[i].first == 50 + i);
        assert(results[i].second == (50 + i) * 10);
    }
    std::cout << "Scan returned " << results.size() << " records" << std::endl;

    // Buffer pool should have cached pages from the scan
    int afterScan = db.getBufferPoolSize();
    std::cout << "BufferPool size after scan: " << afterScan << std::endl;
    assert(afterScan > 0);

    // Perform another overlapping scan - should reuse cached pages
    std::cout << "Performing overlapping scan from 100 to 200..." << std::endl;
    auto results2 = db.scan(100, 200);
    assert(results2.size() == 101);
    
    int afterSecondScan = db.getBufferPoolSize();
    std::cout << "BufferPool size after second scan: " << afterSecondScan << std::endl;
    // Size should not increase much since we're reusing cached pages
    assert(afterSecondScan >= afterScan);

    // Perform a scan that forces eviction (beyond buffer pool capacity)
    std::cout << "Performing large scan from 1 to 500..." << std::endl;
    auto results3 = db.scan(1, 500);
    std::cout << "Large scan returned " << results3.size() << " records (expected 500)" << std::endl;
    
    // Debug: Check what we got
    if (results3.size() != 500) {
        std::cout << "ERROR: Expected 500 records, got " << results3.size() << std::endl;
        if (!results3.empty()) {
            std::cout << "First record: (" << results3.front().first << ", " << results3.front().second << ")" << std::endl;
            std::cout << "Last record: (" << results3.back().first << ", " << results3.back().second << ")" << std::endl;
        }
    }
    assert(results3.size() == 500);
    
    int afterLargeScan = db.getBufferPoolSize();
    std::cout << "BufferPool size after large scan: " << afterLargeScan << std::endl;
    // Should hit buffer pool capacity limit (128)
    assert(afterLargeScan <= 128);

    db.close();
    std::filesystem::remove_all("./" + dbName);
    std::cout << "✅ testBufferPoolLargeScan passed" << std::endl;
    return 0;
}
