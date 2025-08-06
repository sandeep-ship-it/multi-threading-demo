# Makefile for C++ Multithreading Demo

CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2 -pthread
TARGET = multithreading_demo
SIMPLE_TARGET = simple_example
ADVANCED_TARGET = advanced_example
THREADPOOL_TARGET = thread_pool_example
SYSCMD_TARGET = system_commands_example
LIBRARY_TARGET = library_demo
SOURCE = main.cpp
SIMPLE_SOURCE = simple_example.cpp
ADVANCED_SOURCE = advanced_example.cpp
THREADPOOL_SOURCE = thread_pool_example.cpp
SYSCMD_SOURCE = system_commands_example.cpp
LIBRARY_SOURCE = library_demo.cpp
THREADPOOL_LIB = ThreadPool.cpp

# Default target - build all programs
all: $(TARGET) $(SIMPLE_TARGET) $(ADVANCED_TARGET) $(THREADPOOL_TARGET) $(SYSCMD_TARGET) $(LIBRARY_TARGET)

# Build the main executable
$(TARGET): $(SOURCE)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(SOURCE)

# Build the simple example
$(SIMPLE_TARGET): $(SIMPLE_SOURCE)
	$(CXX) $(CXXFLAGS) -o $(SIMPLE_TARGET) $(SIMPLE_SOURCE)

# Build the advanced example
$(ADVANCED_TARGET): $(ADVANCED_SOURCE)
	$(CXX) $(CXXFLAGS) -o $(ADVANCED_TARGET) $(ADVANCED_SOURCE)

# Build the thread pool example
$(THREADPOOL_TARGET): $(THREADPOOL_SOURCE)
	$(CXX) $(CXXFLAGS) -o $(THREADPOOL_TARGET) $(THREADPOOL_SOURCE)

# Build the system commands example
$(SYSCMD_TARGET): $(SYSCMD_SOURCE)
	$(CXX) $(CXXFLAGS) -o $(SYSCMD_TARGET) $(SYSCMD_SOURCE)

# Build the library demo (requires ThreadPool library)
$(LIBRARY_TARGET): $(LIBRARY_SOURCE) $(THREADPOOL_LIB)
	$(CXX) $(CXXFLAGS) -o $(LIBRARY_TARGET) $(LIBRARY_SOURCE) $(THREADPOOL_LIB)

# Run the main program
run: $(TARGET)
	./$(TARGET)

# Run the simple example
run-simple: $(SIMPLE_TARGET)
	./$(SIMPLE_TARGET)

# Run the advanced example
run-advanced: $(ADVANCED_TARGET)
	./$(ADVANCED_TARGET)

# Run the thread pool example
run-threadpool: $(THREADPOOL_TARGET)
	./$(THREADPOOL_TARGET)

# Run the system commands example
run-syscmd: $(SYSCMD_TARGET)
	./$(SYSCMD_TARGET)

# Run the library demo
run-library: $(LIBRARY_TARGET)
	./$(LIBRARY_TARGET)

# Clean build artifacts
clean:
	rm -f $(TARGET) $(SIMPLE_TARGET) $(ADVANCED_TARGET) $(THREADPOOL_TARGET) $(SYSCMD_TARGET) $(LIBRARY_TARGET)

# Debug build
debug: CXXFLAGS += -g -DDEBUG
debug: $(TARGET) $(SIMPLE_TARGET) $(ADVANCED_TARGET) $(THREADPOOL_TARGET) $(SYSCMD_TARGET) $(LIBRARY_TARGET)

# Show help
help:
	@echo "Available targets:"
	@echo "  all            - Build all programs (default)"
	@echo "  run            - Build and run the main program"
	@echo "  run-simple     - Build and run the simple example"
	@echo "  run-advanced   - Build and run the advanced example"
	@echo "  run-threadpool - Build and run the thread pool example"
	@echo "  run-syscmd     - Build and run the system commands example"
	@echo "  run-library    - Build and run the ThreadPool library demo"
	@echo "  debug          - Build with debug symbols"
	@echo "  clean          - Remove build artifacts"
	@echo "  help           - Show this help message"

.PHONY: all run run-simple run-advanced run-threadpool run-syscmd run-library clean debug help
