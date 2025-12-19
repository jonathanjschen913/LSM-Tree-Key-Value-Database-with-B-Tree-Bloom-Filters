#include "includes/DB.h"
#include <iostream>

void printSSTInfo(const std::string& dbName) {
    std::cout << "\n📁 SST Files in " << dbName << ":" << std::endl;
    std::string dirPath = "./" + dbName;
    
    if (!std::filesystem::exists(dirPath)) {
        std::cout << "No SST directory found" << std::endl;
        return;
    }
    
    for (const auto& entry : std::filesystem::directory_iterator(dirPath)) {
        if (entry.path().extension() == ".bin" && entry.path().filename().string().find("SST_") == 0) {
            std::cout << "\n🗂️ File: " << entry.path().filename() << std::endl;
            readSSTFile(entry.path().string()); 
        }
    }
}

int main() {
    std::cout << "🚀 Complete DB Usage Example" << std::endl;
    
    // 1. CREATE DATABASE
    std::cout << "\n1️⃣ CREATE Database" << std::endl;
    DB db("complete_example_db", 3); // 3 pairs in memtable
    db.setSSTMaxLevels(3);
    db.setBTreeMode(true);
    db.setBloomEnabled(true);
    std::cout << "Created database 'complete_example_db'" << std::endl;
    
    // 2. PUT Operations
    std::cout << "\n2️⃣ PUT Operations" << std::endl;
    for (int i = 1; i <= 10; i++) {
        db.put(i, i * 100);
        std::cout << "PUT key=" << i << ", value=" << (i * 100) << std::endl;
    }
    
    // 3. GET Operations
    std::cout << "\n3️⃣ GET Operations" << std::endl;
    try {
        std::cout << "GET key=3: " << db.get(3) << std::endl;
        std::cout << "GET key=7: " << db.get(7) << std::endl;
        std::cout << "GET key=99 (not found): " << db.get(99) << std::endl;
    } catch (const std::exception& e) {
        std::cout << "GET failed: " << e.what() << std::endl;
    }
    
    // 4. SCAN Operations
    std::cout << "\n4️⃣ SCAN Operations" << std::endl;
    auto results = db.scan(4, 8);
    std::cout << "SCAN [4,8] found " << results.size() << " pairs:" << std::endl;
    for (const auto& pair : results) {
        std::cout << "  Key: " << pair.first << ", Value: " << pair.second << std::endl;
    }
    
    // 5. REMOVE Operations
    std::cout << "\n5️⃣ REMOVE Operations" << std::endl;
    db.remove(5);
    std::cout << "REMOVE key=5 (tombstone created)" << std::endl;
    
    // Verify removal
    try {
        std::cout << "GET key=5 after removal: " << db.get(5) << std::endl;
    } catch (const std::exception& e) {
        std::cout << "GET key=5 failed (expected): " << e.what() << std::endl;
    }
    
    // 6. Show SST Files
    std::cout << "\n6️⃣ SST File Structure" << std::endl;
    printSSTInfo("complete_example_db");
    
    // 7. CLOSE Database
    std::cout << "\n7️⃣ CLOSE Database" << std::endl;
    db.close();
    std::cout << "Database closed and memtable saved to disk" << std::endl;
    
    // 8. OPEN Existing Database
    std::cout << "\n8️⃣ OPEN Existing Database" << std::endl;
    DB db2("complete_example_db", 3);
    db2.open("complete_example_db");
    std::cout << "Reopened existing database" << std::endl;
    
    // Verify data persistence
    try {
        std::cout << "GET key=1 after reopen: " << db2.get(1) << std::endl;
        std::cout << "GET key=9 after reopen: " << db2.get(9) << std::endl;
    } catch (const std::exception& e) {
        std::cout << "GET after reopen failed: " << e.what() << std::endl;
    }
    
    // Final scan to show persistence
    std::cout << "\n9️⃣ Final SCAN after reopen" << std::endl;
    auto final_results = db2.scan(1, 10);
    std::cout << "Final scan found " << final_results.size() << " pairs:" << std::endl;
    for (const auto& pair : final_results) {
        std::cout << "  Key: " << pair.first << ", Value: " << pair.second << std::endl;
    }
    
    std::cout << "\n✅ Complete DB Usage Example Finished!" << std::endl;
    return 0;
}
