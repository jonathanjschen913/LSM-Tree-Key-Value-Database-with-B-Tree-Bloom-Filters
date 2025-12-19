#include <cassert>
#include <iostream>
#include <filesystem>
#include "../includes/DB.h"

int main() {
    std::string dbName = "testSSTEdgeCases";
    std::filesystem::remove_all("./" + dbName);

    DB db(dbName, 10);
    db.setBTreeMode(true);

    // Insert a few keys
    db.put(100, 1000);
    db.put(200, 2000);

    // Non-existent key should throw when using get()
    bool threw = false;
    try {
        db.get(9999);
    } catch (const std::exception &e) {
        threw = true;
    }
    assert(threw && "get() should throw for missing key");

    // Range scan with empty range
    auto results = db.scan(3000, 4000);
    assert(results.empty());

    // Range scan with existing keys
    auto res2 = db.scan(50, 150);
    assert(res2.size() == 1);
    assert(res2[0].first == 100 && res2[0].second == 1000);

    db.close();
    std::filesystem::remove_all("./" + dbName);

    std::cout << "✅ testSSTEdgeCases passed" << std::endl;
    return 0;
}
