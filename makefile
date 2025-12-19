# Compiler and flags
CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2

# Directories
INCLUDES_DIR = includes
SRC_DIR = includes

# Source files
SOURCES = $(SRC_DIR)/DB.cpp $(SRC_DIR)/MemTable.cpp $(SRC_DIR)/SST.cpp $(SRC_DIR)/pageTable.cpp $(SRC_DIR)/MurmurHash.cpp
HEADERS = $(INCLUDES_DIR)/DB.h 

# Target executable
TARGET = sample
SOURCE_FILE = sample.cpp

# Default target
all: $(TARGET)

# Build target
$(TARGET): $(SOURCE_FILE) $(SOURCES) $(HEADERS)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(SOURCE_FILE) $(SOURCES)

# Run the sample
run: $(TARGET)
	./$(TARGET)

# Clean build files
clean:
	rm -f $(TARGET)
	rm -rf complete_example_db

# Clean everything including generated databases
clean-all: clean
	rm -rf *.bin

.PHONY: all run clean clean-all
