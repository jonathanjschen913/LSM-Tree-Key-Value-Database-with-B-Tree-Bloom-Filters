#include <iostream>
#include <cassert>
#include <string>
#include <vector>
#include <stdexcept>
#include <memory>
#include "../includes/PageTable.h"
#include "../includes/global.h"

class HashKeyToIndexTest {
private:
    static const size_t BUFFER_CAPACITY = 10;  // Test with small capacity
    BufferPool bufferPool;
    
    // Helper function to create a keyTuple
    keyTuple createKeyTuple(const std::string& filename, uint64_t offset, uint64_t minKey, uint64_t maxKey) {
        return std::make_tuple(filename, offset, minKey, maxKey);
    }

public:
    HashKeyToIndexTest() : bufferPool(BUFFER_CAPACITY) {}

public:
    /**
     * Test 1: Basic functionality with valid input
     */
    void testBasicFunctionality() {
        std::cout << "Test 1: Basic Functionality" << std::endl;
        
        keyTuple key = createKeyTuple("SST_0.txt", 4096, 1000, 2000);
        size_t index = bufferPool.hashKeyToIndex(&key);
        
        // Index should be within valid range
        assert(index < BUFFER_CAPACITY);
        
        std::cout << "✓ Index " << index << " is within valid range [0, " << BUFFER_CAPACITY << ")" << std::endl;
    }
    
    /**
     * Test 2: Deterministic behavior - same input should produce same output
     */
    void testDeterministicBehavior() {
        std::cout << "Test 2: Deterministic Behavior" << std::endl;
        
        keyTuple key = createKeyTuple("test_file.sst", 12288, 500, 1500);
        
        size_t index1 = bufferPool.hashKeyToIndex(&key);
        size_t index2 = bufferPool.hashKeyToIndex(&key);
        
        assert(index1 == index2);
        
        std::cout << "✓ Same input produces same output: " << index1 << std::endl;
    }
    
    /**
     * Test 3: Different inputs produce different indices
     */
    void testDifferentInputs() {
        std::cout << "Test 3: Different Inputs" << std::endl;
        
        keyTuple key1 = createKeyTuple("SST_0.txt", 4096, 1000, 2000);
        keyTuple key2 = createKeyTuple("SST_1.txt", 8192, 2001, 3000);
        
        size_t index1 = bufferPool.hashKeyToIndex(&key1);
        size_t index2 = bufferPool.hashKeyToIndex(&key2);
        
        // Different keys should generally produce different indices
        // (though collisions are possible, they should be rare)
        std::cout << "Key1 -> Index: " << index1 << std::endl;
        std::cout << "Key2 -> Index: " << index2 << std::endl;
        
        // Both should be valid
        assert(index1 < BUFFER_CAPACITY);
        assert(index2 < BUFFER_CAPACITY);
        
        std::cout << "✓ Both indices are valid" << std::endl;
    }
    
    /**
     * Test 4: Null pointer handling
     */
    void testNullPointerHandling() {
        std::cout << "Test 4: Null Pointer Handling" << std::endl;
        
        bool caughtException = false;
        try {
            bufferPool.hashKeyToIndex(nullptr);
        } catch (const std::invalid_argument& e) {
            caughtException = true;
        }
        
        assert(caughtException);
        std::cout << "✓ Null pointer correctly throws exception" << std::endl;
    }
    
    /**
     * Test 5: Empty filename handling
     */
    void testEmptyFilenameHandling() {
        std::cout << "Test 5: Empty Filename Handling" << std::endl;
        
        keyTuple emptyFilenameKey = createKeyTuple("", 4096, 1000, 2000);
        
        bool caughtException = false;
        try {
            bufferPool.hashKeyToIndex(&emptyFilenameKey);
        } catch (const std::invalid_argument& e) {
            caughtException = true;
        }
        
        assert(caughtException);
        std::cout << "✓ Empty filename correctly throws exception" << std::endl;
    }
    
    /**
     * Test 6: Dynamic capacity functionality
     */
    void testDynamicCapacity() {
        std::cout << "Test 6: Dynamic Capacity" << std::endl;
        
        // Test with different capacity sizes
        BufferPool smallPool(5);
        BufferPool largePool(100);
        
        keyTuple key = createKeyTuple("test.sst", 4096, 1000, 2000);
        
        size_t smallIndex = smallPool.hashKeyToIndex(&key);
        size_t largeIndex = largePool.hashKeyToIndex(&key);
        
        // Indices should be within their respective ranges
        assert(smallIndex < 5);
        assert(largeIndex < 100);
        
        std::cout << "✓ Small pool (capacity 5) index: " << smallIndex << std::endl;
        std::cout << "✓ Large pool (capacity 100) index: " << largeIndex << std::endl;
        std::cout << "✓ Dynamic capacity works correctly" << std::endl;
    }


    /**
     * Run all basic tests
     */
    void runAllTests() {
        std::cout << "========================================" << std::endl;
        std::cout << "   hashKeyToIndex Basic Unit Tests" << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << "Hash table capacity: " << BUFFER_CAPACITY << std::endl;
        std::cout << std::endl;
        
        try {
            testBasicFunctionality();
            std::cout << std::endl;
            
            testDeterministicBehavior();
            std::cout << std::endl;
            
            testDifferentInputs();
            std::cout << std::endl;
            
            testNullPointerHandling();
            std::cout << std::endl;
            
            testEmptyFilenameHandling();
            std::cout << std::endl;
            
            testDynamicCapacity();
            std::cout << std::endl;
            
            std::cout << "========================================" << std::endl;
            std::cout << "   ✅ ALL TESTS PASSED!" << std::endl;
            std::cout << "========================================" << std::endl;
            
        } catch (const std::exception& e) {
            std::cerr << "❌ TEST FAILED: " << e.what() << std::endl;
            throw;
        }
    }
};

int main() {
    try {
        HashKeyToIndexTest tester;
        tester.runAllTests();
        return 0;
    } catch (...) {
        std::cerr << "Test suite failed!" << std::endl;
        return 1;
    }
}