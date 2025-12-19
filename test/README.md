# Test Suite Organization

This test suite is organized into logical categories for better maintainability and clarity.

## Directory Structure

```
test/
├── core/                 # Foundation & Core Data Structure Tests
├── filter/               # Bloom Filter Tests
├── sst/                  # SST File Operations Tests
├── integration/          # Database & System Integration Tests
├── performance/          # Performance & Benchmarking Tests
└── makefile             # Organized build system
```

## Test Categories

### 📁 **core/** - Foundation Tests

Core data structure and memory management tests:

- `testAVLTreeRotate.cpp` - AVL tree rotation operations
- `testResetTree.cpp` - Memory cleanup and tree reset
- `memTable-pt2.cpp` - MemTable functionality tests

**Purpose:** Validate fundamental data structures before higher-level testing.

### 📁 **filter/** - Bloom Filter & Buffer Pool Tests

Tests in this directory focus on Bloom filter functionality and its integration with the buffer pool and SST files:

- `testBloomFilter.cpp` - Unit tests for Bloom filter correctness and false positive rate.
- `testBloomE2E.cpp` - End-to-end tests for Bloom filter integration in database operations.
- `testBloomBufferPool.cpp` - Tests Bloom filter interaction with buffer pool caching.
- `testBloomMerge.cpp` - Validates Bloom filter behavior during SST file merges.
- `testSSTBloomWrite.cpp` - Tests writing and reading Bloom filters in SST files.

**Purpose:**  
Ensure Bloom filters are correctly implemented, efficiently integrated with buffer pool and SST files, and maintain expected performance and accuracy during merges and database operations.

### 📁 **sst/** - SST File Tests

SST (Sorted String Table) file operations and search methods:

- `testSSTScan.cpp` - SST file scanning operations
- `testSSTPutAndGet.cpp` - Basic SST read/write operations
- `testSSTBTree.cpp` - B-tree search implementation
- `testSSTBinarySearch.cpp` - Binary search implementation
- `testSSTFileCreationAndSearch.cpp` - File creation and search
- `testSSTEdgeCases.cpp` - Edge case handling
- `testSSTLargeMetadata.cpp` - Large dataset handling

**Purpose:** Test SST file format, indexing, and search algorithms.

### 📁 **integration/** - Integration Tests

Database operations and system component integration:

- `testDBScan.cpp` - Database scan operations (LSM scan algorithm)
- `testDBGetAndClose.cpp` - Database lifecycle management
- `testDBGetMethod.cpp` - Database get operations
- `testDBCompaction.cpp` - LSM compaction processes
- `testBTreeIntegration.cpp` - B-tree integration with database
- `testBufferPoolLargeScan.cpp` - Buffer pool with large scans
- `testSSTBufferPool.cpp` - SST + Buffer pool integration
- `testSSTBufferPoolScan.cpp` - Buffer pool scan operations

**Purpose:** Test how different components work together in realistic scenarios.

### 📁 **performance/** - Performance Tests

Benchmarking and performance validation:

- `testMergeSSTs.cpp` - SST merge integration tests
- `testMergeSSTs_units.cpp` - Unit tests for merge helpers
- `testMergeSSTs_performance.cpp` - Merge performance benchmarks

**Purpose:** Validate performance characteristics and identify bottlenecks.

## Build Targets

### Category-Specific Targets

- `make run-core` - Run all core foundation tests
- `make run-filter` - Runn all Bloom Filter tests
- `make run-sst` - Run all SST file operation tests
- `make run-integration` - Run all integration tests
- `make run-performance` - Run all performance tests

### General Targets

- `make all` - Build all test executables
- `make run-all` - Build and run all tests
- `make valgrind-all` - Run all tests with Valgrind memory checking
- `make clean` - Remove compiled executables and object files

## Usage Examples

```bash
# Run only SST-related tests
make run-sst

# Run integration tests to validate system behavior
make run-integration

# Run performance benchmarks
make run-performance

# Run everything with memory leak detection
make valgrind-all

# Clean and rebuild everything
make clean && make all
```

## Test Dependencies

All tests use common dependencies:

- `../includes/MemTable.cpp` - AVL tree implementation
- `../includes/DB.cpp` - Main database class
- `../includes/SST.cpp` - SST file operations
- `../includes/pageTable.cpp` - Buffer pool implementation
- `../includes/murmurhash.cpp` - Hash function for buffer pool

# Note 📝

- Valgrind takes to long to run. Therefore, we omit the valgrind portion in the `Makefile`

- Please reference [CSC443_Report.pdf]() more detailed information regarding test cases
