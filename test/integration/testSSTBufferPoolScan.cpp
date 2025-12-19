#include <cassert>
#include <iostream>
#include <filesystem>
#include "../includes/DB.h"

int main() {
    std::string dbName = "testSSTBufferPoolScan";
    std::filesystem::remove_all("./" + dbName);

    DB db(dbName, 20);
    db.setBTreeMode(true);

    // Insert 100 items to create multiple SST files
    std::cout << "Inserting 100 items..." << std::endl;
    for (uint64_t i = 1; i <= 100; ++i) {
        db.put(i, i * 10);
    }


    // Buffer pool should be empty before any scans
    int before = db.getBufferPoolSize();
    std::cout << "BufferPool size before scan: " << before << std::endl;
    assert(before == 0);

    // Scan a range that spans multiple blocks
    std::cout << "\nPerforming scan(10, 30)..." << std::endl;
    auto result1 = db.scan(10, 30);
    std::cout << "Scan returned " << result1.size() << " results" << std::endl;
    assert(result1.size() == 21); // 10 through 30 inclusive
    
    // Verify scan results
    for (size_t i = 0; i < result1.size(); ++i) {
        uint64_t expectedKey = 10 + i;
        uint64_t expectedValue = expectedKey * 10;
        assert(result1[i].first == expectedKey);
        assert(result1[i].second == expectedValue);
    }
    
    int afterScan1 = db.getBufferPoolSize();
    std::cout << "BufferPool size after first scan: " << afterScan1 << std::endl;
    assert(afterScan1 > 0); // Should have cached some pages

    // Scan overlapping range - should reuse cached pages
    std::cout << "\nPerforming scan(20, 40)..." << std::endl;
    auto result2 = db.scan(20, 40);
    std::cout << "Scan returned " << result2.size() << " results" << std::endl;
    assert(result2.size() == 21); // 20 through 40 inclusive
    
    for (size_t i = 0; i < result2.size(); ++i) {
        uint64_t expectedKey = 20 + i;
        uint64_t expectedValue = expectedKey * 10;
        assert(result2[i].first == expectedKey);
        assert(result2[i].second == expectedValue);
    }
    
    int afterScan2 = db.getBufferPoolSize();
    std::cout << "BufferPool size after second scan: " << afterScan2 << std::endl;
    assert(afterScan2 >= afterScan1); // May have cached more pages

    // Large scan that will exceed buffer pool capacity (128 pages)
    std::cout << "\nPerforming large scan(1, 100)..." << std::endl;
    auto result3 = db.scan(1, 100);
    std::cout << "Scan returned " << result3.size() << " results" << std::endl;
    assert(result3.size() == 100);
    
    for (size_t i = 0; i < result3.size(); ++i) {
        uint64_t expectedKey = 1 + i;
        uint64_t expectedValue = expectedKey * 10;
        assert(result3[i].first == expectedKey);
        assert(result3[i].second == expectedValue);
    }
    
    int afterScan3 = db.getBufferPoolSize();
    std::cout << "BufferPool size after large scan: " << afterScan3 << std::endl;
    // Buffer pool should be at or near capacity (128) with LRU eviction
    assert(afterScan3 <= 128);

    // Scan previously scanned range - should hit cache
    std::cout << "\nRe-scanning range(10, 30)..." << std::endl;
    auto result4 = db.scan(10, 30);
    assert(result4.size() == 21);
    
    int afterScan4 = db.getBufferPoolSize();
    std::cout << "BufferPool size after re-scan: " << afterScan4 << std::endl;

    db.close();
    std::filesystem::remove_all("./" + dbName);
    std::cout << "\n✅ testSSTBufferPoolScan passed" << std::endl;
    return 0;
}
