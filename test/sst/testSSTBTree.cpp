#include <cassert>
#include <iostream>
#include <filesystem>
#include "../includes/DB.h"

#include <cassert>
#include <iostream>
#include <filesystem>
#include <algorithm>
#include "../includes/DB.h"

void testBTreeConstruction() {
    std::string dbName = "testBTreeSST";
    std::filesystem::remove_all("./" + dbName);

    // Create DB with memtable capacity 50 and enable B-tree mode
    DB db(dbName, 50);
    db.setBTreeMode(true);

    // Insert 1..50
    for (uint64_t i = 1; i <= 50; ++i) {
        db.put(i, i * 10);
    }

    // Basic lookups
    uint64_t v25 = db.get(25);
    assert(v25 == 250);

    uint64_t v1 = db.get(1);
    assert(v1 == 10);

    uint64_t v50 = db.get(50);
    assert(v50 == 500);

    // Non-existent key should throw (DB::get is specified to throw when not found)
    bool threw = false;
    try {
        db.get(1000);
    } catch (const std::exception &e) {
        threw = true;
    }
    assert(threw && "Expected get(1000) to throw for non-existent key");

    db.close();
    std::filesystem::remove_all("./" + dbName);
    std::cout << "✅ testBTreeConstruction passed" << std::endl;
}

void testBTreeScan() {
    std::string dbName = "testBTreeScan";
    std::filesystem::remove_all("./" + dbName);

    DB db(dbName, 50);
    db.setBTreeMode(true);

    for (uint64_t i = 10; i <= 100; i += 10) {
        db.put(i, i * 2);
    }

    auto btreeResults = db.scan(30, 70);
    db.setBTreeMode(false);
    auto binaryResults = db.scan(30, 70);

    std::sort(btreeResults.begin(), btreeResults.end());
    std::sort(binaryResults.begin(), binaryResults.end());
    assert(btreeResults == binaryResults);

    db.close();
    std::filesystem::remove_all("./" + dbName);
    std::cout << "✅ testBTreeScan passed" << std::endl;
}

int main() {
    try {
        std::cout << "Running SST B-tree tests..." << std::endl;
        testBTreeConstruction();
        testBTreeScan();
        std::cout << "🎉 All B-tree tests passed" << std::endl;
        return 0;
    } catch (const std::exception &e) {
        std::cerr << "❌ Test failed: " << e.what() << std::endl;
        return 1;
    }
}