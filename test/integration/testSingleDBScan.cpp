#include <cassert>
#include <iostream>
#include <algorithm>
#include <filesystem>
#include "../includes/DB.h"

/*
Test DB scan with SST files created by capacity-triggered flush.
*/
void testDBScanWithSST() {
    std::filesystem::create_directory("./testDBScanSST");
    
    // Small capacity (3 nodes) to trigger SST creation
    DB* db = new DB("testDBScanSST", 3);
    
    // Add data that will trigger SST flush
    db->put(10LL, 1000LL);
    db->put(20LL, 2000LL);
    db->put(30LL, 3000LL);  // Fill to capacity
    
    std::cout << "Before flush: memTable has " << db->getMemSize() << " nodes, " << std::endl;
    
    db->put(40LL, 4000LL);  // This should trigger SST flush
    
    std::cout << "After flush: memTable has " << db->getMemSize() << " node, " << std::endl;
    // Add more data to current memTable
    db->put(15LL, 1500LL);
    db->put(25LL, 2500LL);
    
    // Scan should find data from both SST and memTable
    std::vector<std::pair<uint64_t, uint64_t>> result = db->scan(10, 40);
    std::cout << "SST + memTable scan [10,40]: " << result.size() << " results" << std::endl;
    
    db->getMemTable()->resetTree();
    delete db;
    std::filesystem::remove_all("./testDBScanSST");
}

int main() {
    testDBScanWithSST();
    return 0;
}