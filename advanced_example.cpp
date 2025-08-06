#include <iostream>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <string>
#include <chrono>
#include <random>

// Shared data structure between master and workers
struct SharedData {
    std::queue<int> tasks;
    std::mutex mtx;
    std::condition_variable cv;
    bool finished = false;
    int totalProcessed = 0;
};

// Worker function that processes tasks from shared queue
void workerFunction(int workerId, SharedData& shared) {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(100, 500);
    
    std::cout << "Worker " << workerId << " started\n";
    
    while (true) {
        std::unique_lock<std::mutex> lock(shared.mtx);
        
        // Wait for tasks or finish signal
        shared.cv.wait(lock, [&shared] { 
            return !shared.tasks.empty() || shared.finished; 
        });
        
        // Check if we should exit
        if (shared.finished && shared.tasks.empty()) {
            std::cout << "Worker " << workerId << " exiting\n";
            break;
        }
        
        // Get a task
        if (!shared.tasks.empty()) {
            int task = shared.tasks.front();
            shared.tasks.pop();
            lock.unlock(); // Release lock while processing
            
            std::cout << "Worker " << workerId << " processing task " << task << std::endl;
            
            // Simulate work with random delay
            std::this_thread::sleep_for(std::chrono::milliseconds(dis(gen)));
            
            // Update shared counter (need to lock again)
            lock.lock();
            shared.totalProcessed++;
            std::cout << "Worker " << workerId << " completed task " << task 
                      << " (Total completed: " << shared.totalProcessed << ")" << std::endl;
        }
    }
}

int main() {
    std::cout << "=== Advanced Threading with Shared Data ===\n\n";
    
    SharedData shared;
    
    // Create two worker threads
    std::thread worker1(workerFunction, 1, std::ref(shared));
    std::thread worker2(workerFunction, 2, std::ref(shared));
    
    // Master thread adds tasks
    std::cout << "Master: Adding tasks to the queue...\n";
    
    {
        std::lock_guard<std::mutex> lock(shared.mtx);
        for (int i = 1; i <= 10; ++i) {
            shared.tasks.push(i);
            std::cout << "Master: Added task " << i << std::endl;
        }
    }
    shared.cv.notify_all(); // Wake up all workers
    
    // Let workers process for a while
    std::this_thread::sleep_for(std::chrono::seconds(3));
    
    // Add more tasks
    std::cout << "\nMaster: Adding more tasks...\n";
    {
        std::lock_guard<std::mutex> lock(shared.mtx);
        for (int i = 11; i <= 15; ++i) {
            shared.tasks.push(i);
            std::cout << "Master: Added task " << i << std::endl;
        }
    }
    shared.cv.notify_all();
    
    // Wait for all tasks to be processed
    while (true) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        std::lock_guard<std::mutex> lock(shared.mtx);
        if (shared.tasks.empty()) {
            break;
        }
    }
    
    std::cout << "\nMaster: All tasks completed. Signaling workers to finish...\n";
    
    // Signal workers to finish
    {
        std::lock_guard<std::mutex> lock(shared.mtx);
        shared.finished = true;
    }
    shared.cv.notify_all();
    
    // Wait for workers to finish
    worker1.join();
    worker2.join();
    
    std::cout << "\nFinal result: " << shared.totalProcessed << " tasks processed\n";
    std::cout << "Program completed successfully!\n";
    
    return 0;
}
