#include <cassert>
#include <iostream>
#include <fstream>
#include <filesystem>
#include "../includes/DB.h"

void testDBCloseEmptyMemtable () {
    DB* db = new DB("testDB", 20);
    db->close();

    // Check if file was generated
    std::string filename = "./testDB/memTable.bin";
    bool fileExists = std::filesystem::exists(filename);
    assert(fileExists);
    std::cout << (fileExists ? "File generated successfully: " : "File NOT generated: ") << filename << std::endl;
    
    delete db;
}

void testDBCloseNonEmptyMemtable () {
    DB* db = new DB("testDB", 20);
    db->put(1, 100);
    db->put(2, 200);
    db->put(3, 300);
    
    db->close();

    // Check if file was generated
    std::string filename = "./testDB/memTable.bin";
    bool fileExists = std::filesystem::exists(filename);
    assert(fileExists);
    std::cout << (fileExists ? "File generated successfully: " : "File NOT generated: ") << filename << std::endl;

    // Expected key-value pairs
    std::vector<std::pair<uint64_t, uint64_t>> expected = {
        {1, 100},
        {2, 200},
        {3, 300}
    };

    // Check file content
    std::ifstream infile(filename, std::ios::binary);
    // skip first page as it is metadata
    infile.seekg(4096, std::ios::beg);
    uint64_t key, value;
    size_t index = 0;

    // NEW: right now add metadata, and we need to fill the page to 4kb
    while ( index < expected.size() && infile.read(reinterpret_cast<char*>(&key), sizeof(key)) &&
           infile.read(reinterpret_cast<char*>(&value), sizeof(value))) {

        // Assert the key and value match the expected
        // right now we fill page by 4kb even if we have less data
        assert(index < expected.size()); // make sure we don't go out of bounds
        std::cout << "Index: " << index << ", Expected size: " << expected.size() << std::endl;
        assert(key == expected[index].first);
        assert(value == expected[index].second);

        std::cout << key << ": " << value << std::endl;
        ++index;
    }
    std::cout << "File content matches expected output" << std::endl;
    delete db;
}


void testDBGet () {
    DB* db = new DB("testDB", 10);
    AVLTree* memTable = db->getMemTable();
    memTable->put(1, 100);
    memTable->put(2, 200);
    memTable->put(3, 300);

    // Test getting values and print results
    struct {
        uint64_t key;
        uint64_t expected;
    } testCases[] = {
        {1, 100},
        {2, 200},
        {3, 300}
    };
    for (const auto& tc : testCases) {
        uint64_t val = db->get(tc.key);
        assert(val == tc.expected);
        std::cout << "get(" << tc.key << ") = " << val << " [PASS]" << std::endl;
    }

    // Test exception for missing key
    bool exceptionThrown = false;
    try {
        db->get(4); // Not found case
        std::cout << "get(4) did NOT throw as expected! [FAIL]" << std::endl;
    } catch (const std::runtime_error& e) {
        exceptionThrown = true;
        std::cout << "get(4) threw exception as expected: " << e.what() << " [PASS]" << std::endl;
    }
    assert(exceptionThrown);

    // Clean up memory
    memTable->resetTree();
    delete db;
}


int main() {
    std::cout << "\n=====================[ CSC443 testDBGetAndClose TESTS ]=====================" << std::endl;
    std::cout << "Running tests...\n" << std::endl;

    std::cout << "---------------------[ testDBCloseEmptyMemtable() ]----------------------" << std::endl;
    testDBCloseEmptyMemtable();
    std::cout << "------------------------------------------------------------\n" << std::endl;

    std::cout << "---------------------[ testDBCloseNonEmptyMemtable() ]----------------------" << std::endl;
    testDBCloseNonEmptyMemtable();
    std::cout << "------------------------------------------------------------\n" << std::endl;

    std::cout << "---------------------[ testDBGet() ]------------------------" << std::endl;
    testDBGet();
    std::cout << "------------------------------------------------------------\n" << std::endl;

    std::cout << "=====================[ SUMMARY ]============================" << std::endl;
    std::cout << "All tests passed! Total: " << 2 << std::endl;
    std::cout << "============================================================\n" << std::endl;
    return 0;
}