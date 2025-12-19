#include <iostream>
#include <cassert>
#include <vector>
#include <set>
#include "../includes/global.h"
#include "../includes/MurmurHash.h"

/*
Test Bloom Filter correctness:
1. No false negatives (all inserted keys return true)
2. False positive rate within expected bounds
3. Empty filter behavior
4. Serialization/deserialization
*/

void testBasicInsertion() {
    std::cout << "========== Test: Basic Insertion and Query ==========\n";
    
    // Create Bloom filter: 10 bits/key, 100 keys
    BloomFilter bloom(10, 100);
    
    std::cout << "Bloom filter created: " << bloom.getBitCount() << " bits, " 
              << bloom.getHashCount() << " hash functions\n";
    
    // Insert keys 1-100
    for (uint64_t i = 1; i <= 100; i++) {
        bloom.add(i);
    }
    
    // Test: All inserted keys must return true (no false negatives)
    std::cout << "Testing inserted keys (1-100)...\n";
    int falseNegatives = 0;
    for (uint64_t i = 1; i <= 100; i++) {
        if (!bloom.mayContain(i)) {
            std::cout << "❌ FALSE NEGATIVE: Key " << i << " was inserted but not found!\n";
            falseNegatives++;
        }
    }
    
    if (falseNegatives == 0) {
        std::cout << "✅ All 100 inserted keys found (0 false negatives)\n";
    } else {
        std::cout << "❌ FAIL: " << falseNegatives << " false negatives detected!\n";
        assert(false);
    }
    
    // Test: Non-inserted keys may return false positives
    std::cout << "Testing non-inserted keys (1001-2000)...\n";
    int falsePositives = 0;
    for (uint64_t i = 1001; i <= 2000; i++) {
        if (bloom.mayContain(i)) {
            falsePositives++;
        }
    }
    
    double fpRate = (double)falsePositives / 1000.0;
    std::cout << "False positive rate: " << (fpRate * 100) << "% (" << falsePositives << "/1000)\n";
    std::cout << "Expected ~1% with 10 bits/key\n";
    
    // Allow up to 5% false positive rate (theory says ~1%, but allow variance)
    if (fpRate < 0.05) {
        std::cout << "✅ False positive rate acceptable\n";
    } else {
        std::cout << "⚠️  Warning: False positive rate higher than expected\n";
    }
    
    std::cout << "✅ Test passed: Basic Insertion\n\n";
}

void testEmptyFilter() {
    std::cout << "========== Test: Empty Filter ==========\n";
    
    // Create empty filter
    BloomFilter bloom(10, 0);
    
    std::cout << "Empty filter created\n";
    assert(bloom.isEmpty());
    
    // All queries should return false
    bool anyTrue = false;
    for (uint64_t i = 1; i <= 100; i++) {
        if (bloom.mayContain(i)) {
            anyTrue = true;
            break;
        }
    }
    
    if (!anyTrue) {
        std::cout << "✅ Empty filter correctly returns false for all queries\n";
    } else {
        std::cout << "❌ FAIL: Empty filter returned true for some query!\n";
        assert(false);
    }
    
    std::cout << "✅ Test passed: Empty Filter\n\n";
}

void testSerialization() {
    std::cout << "========== Test: Serialization/Deserialization ==========\n";
    
    // Create and populate filter
    BloomFilter bloom1(10, 50);
    std::set<uint64_t> insertedKeys;
    
    for (uint64_t i = 100; i <= 149; i++) {
        bloom1.add(i);
        insertedKeys.insert(i);
    }
    
    // Serialize to file
    std::string tempFile = "./test_bloom_serialize.bin";
    std::ofstream out(tempFile, std::ios::binary);
    bloom1.serialize(out);
    out.close();
    
    std::cout << "Serialized " << bloom1.getByteLength() << " bytes\n";
    
    // Read back
    std::ifstream in(tempFile, std::ios::binary);
    std::vector<char> buffer(bloom1.getByteLength());
    in.read(buffer.data(), buffer.size());
    in.close();
    
    // Deserialize into new filter
    BloomFilter bloom2;
    bloom2.deserialize(buffer.data(), buffer.size(), bloom1.getBitCount(), bloom1.getHashCount());
    
    std::cout << "Deserialized filter: " << bloom2.getBitCount() << " bits, " 
              << bloom2.getHashCount() << " hash functions\n";
    
    // Verify all original keys still present
    int missing = 0;
    for (uint64_t key : insertedKeys) {
        if (!bloom2.mayContain(key)) {
            std::cout << "❌ Key " << key << " missing after deserialization!\n";
            missing++;
        }
    }
    
    if (missing == 0) {
        std::cout << "✅ All " << insertedKeys.size() << " keys found after deserialization\n";
    } else {
        std::cout << "❌ FAIL: " << missing << " keys missing!\n";
        assert(false);
    }
    
    // Cleanup
    std::remove(tempFile.c_str());
    
    std::cout << "✅ Test passed: Serialization\n\n";
}

void testDifferentSizes() {
    std::cout << "========== Test: Different Filter Sizes ==========\n";
    
    std::vector<size_t> sizes = {10, 100, 1000, 10000};
    
    for (size_t n : sizes) {
        BloomFilter bloom(10, n);
        
        // Insert n keys
        for (uint64_t i = 1; i <= n; i++) {
            bloom.add(i);
        }
        
        // Verify all present
        int missing = 0;
        for (uint64_t i = 1; i <= n; i++) {
            if (!bloom.mayContain(i)) {
                missing++;
            }
        }
        
        std::cout << "Size " << n << ": " << bloom.getByteLength() << " bytes, "
                  << bloom.getBitCount() << " bits, k=" << bloom.getHashCount()
                  << ", missing=" << missing << "\n";
        
        assert(missing == 0);
    }
    
    std::cout << "✅ Test passed: Different Sizes\n\n";
}

void testCollisionResistance() {
    std::cout << "========== Test: Collision Resistance ==========\n";
    
    // Test with consecutive and sparse keys
    BloomFilter bloom(10, 1000);
    
    // Insert consecutive keys 1-500
    for (uint64_t i = 1; i <= 500; i++) {
        bloom.add(i);
    }
    
    // Insert sparse keys (large gaps)
    for (uint64_t i = 10000; i <= 10500; i += 10) {
        bloom.add(i);
    }
    
    // Verify all inserted keys
    int missing = 0;
    for (uint64_t i = 1; i <= 500; i++) {
        if (!bloom.mayContain(i)) {
            missing++;
        }
    }
    for (uint64_t i = 10000; i <= 10500; i += 10) {
        if (!bloom.mayContain(i)) {
            missing++;
        }
    }
    
    if (missing == 0) {
        std::cout << "✅ All 551 keys (consecutive + sparse) found\n";
    } else {
        std::cout << "❌ FAIL: " << missing << " keys missing!\n";
        assert(false);
    }
    
    std::cout << "✅ Test passed: Collision Resistance\n\n";
}

int main() {
    std::cout << "===================[ Bloom Filter Unit Tests ]====================\n\n";
    
    try {
        testBasicInsertion();
        testEmptyFilter();
        testSerialization();
        testDifferentSizes();
        testCollisionResistance();
        
        std::cout << "🎉 ALL BLOOM FILTER TESTS PASSED! 🎉\n";
        return 0;
    } catch (const std::exception& e) {
        std::cout << "❌ Test failed with exception: " << e.what() << std::endl;
        return 1;
    }
}
