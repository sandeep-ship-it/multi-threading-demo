#include <iostream>
#include <thread>
#include <mutex>
#include <chrono>
#include <string>

// Global mutex for thread-safe output
std::mutex output_mutex;

// Simple worker function that takes messages directly
void simpleWorker(int workerId, const std::string& message) {
    // Lock for thread-safe output
    {
        std::lock_guard<std::mutex> lock(output_mutex);
        std::cout << "Worker " << workerId << " started with message: " << message << std::endl;
    }
    
    // Simulate some work
    for(int i = 0; i < 5; ++i) {
        {
            std::lock_guard<std::mutex> lock(output_mutex);
            std::cout << "Worker " << workerId << " processing: " << i << std::endl;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    //std::this_thread::sleep_for(std::chrono::milliseconds(10000));
    
    {
        std::lock_guard<std::mutex> lock(output_mutex);
        std::cout << "Worker " << workerId << " finished processing: " << message << std::endl;
    }
}

int main() {
    std::cout << "=== Simple C++ Threading Example ===\n\n";
    
    // Create two worker threads with different messages

    std::thread worker1(simpleWorker, 1, "Hello from Worker 1");
    std::thread worker2(simpleWorker, 2, "Hello from Worker 2");
    
    std::cout << "Master: Created two worker threads\n";
    
    // Master does some work while workers are running
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    std::cout << "Master: Doing some work while workers are running...\n";
    
    // Wait for both workers to complete
    worker1.join();
    worker2.join();
    
    std::cout << "\nMaster: All workers completed!\n";
    
    return 0;
}
