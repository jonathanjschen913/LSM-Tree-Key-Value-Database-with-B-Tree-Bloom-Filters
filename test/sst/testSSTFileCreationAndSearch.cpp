// Cleaned-up test: verify SST file creation and search via B-tree and binary modes.
#include <cassert>
#include <iostream>
#include <filesystem>
#include <algorithm>
#include "../includes/DB.h"

/*
Note: test perform in step2 
*/
static void testSSTFileCreationAndSearch() {
    std::string dbName = "testSSTFileCreationAndSearch";
    std::filesystem::remove_all("./" + dbName);

    // Use capacity 50 so flushing occurs and at least one SST is created.
    DB db(dbName, 50);
    db.setBTreeMode(true);

    // Insert sequential data 1..60; first 50 go to SST_0, last 10 stay in memtable.
    std::cout << "Inserting sequential data (1..60)" << std::endl;
    for (uint64_t i = 1; i <= 60; ++i) {
        db.put(i, i * 100);
    }

  
    bool dirExists = std::filesystem::exists("./" + dbName);
    assert(dirExists);


    auto expect = [&](uint64_t key, uint64_t expected) {
        db.setBTreeMode(true);
        uint64_t btreeVal = db.get(key);
        assert(btreeVal == expected);

        db.setBTreeMode(false);
        uint64_t binVal = db.get(key);
        assert(binVal == expected);
        assert(btreeVal == binVal);
        std::cout << "✓ get(" << key << ") = " << expected << " (B-tree == binary)" << std::endl;
    };

    // Check start, middle, and end keys
    expect(1, 100);
    expect(8, 800);
    expect(30, 3000);
    expect(60, 6000);

    // Non-existent key should throw
    bool threw = false;
    try {
        (void)db.get(1000);
    } catch (const std::exception&) {
        threw = true;
    }
    assert(threw);
    std::cout << "✓ Non-existent key correctly throws" << std::endl;

    db.close();
    std::filesystem::remove_all("./" + dbName);
}

int main() {
    try {
        std::cout << "Testing SST file creation and search..." << std::endl;
        testSSTFileCreationAndSearch();
        std::cout << "✅ SST file creation and search test passed" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "❌ Test failed: " << e.what() << std::endl;
        return 1;
    }
}

