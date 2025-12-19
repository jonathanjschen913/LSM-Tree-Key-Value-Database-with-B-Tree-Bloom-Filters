#include <cassert>
#include <iostream>
#include <filesystem>
#include "../includes/DB.h"

int main() {
    std::string dbName = "testSSTBufferPool";
    std::filesystem::remove_all("./" + dbName);

    DB db(dbName, 10);
    db.setBTreeMode(true);

    // Insert 20 items to force SST creation and multiple pages
    for (uint64_t i = 1; i <= 20; ++i) {
        db.put(i, i * 10);
    }

    // Buffer pool should be empty before any SST reads
    int before = db.getBufferPoolSize();
    std::cout << "BufferPool size before reads: " << before << std::endl;
    assert(before == 0);

    // Read several keys to populate buffer pool
    for (uint64_t i = 1; i <= 5; ++i) {
        uint64_t val = db.get(i);
        assert(val == i * 10);
    }
    int afterReads = db.getBufferPoolSize();
    std::cout << "BufferPool size after 5 gets: " << afterReads << std::endl;
    assert(afterReads > 0);

    // Clear buffer pool and check size
    db.getBufferPool()->clear();
    int afterClear = db.getBufferPoolSize();
    std::cout << "BufferPool size after clear: " << afterClear << std::endl;
    assert(afterClear == 0);

    // Read again to repopulate buffer pool
    for (uint64_t i = 10; i <= 15; ++i) {
        uint64_t val = db.get(i);
        assert(val == i * 10);
    }
    int afterRepopulate = db.getBufferPoolSize();
    std::cout << "BufferPool size after repopulate: " << afterRepopulate << std::endl;
    assert(afterRepopulate > 0);

    db.close();
    std::filesystem::remove_all("./" + dbName);
    std::cout << "✅ testSSTBufferPool passed" << std::endl;
    return 0;
}