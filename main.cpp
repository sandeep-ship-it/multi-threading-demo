#include <iostream>
#include <thread>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <string>
#include <chrono>
#include <atomic>
#include <sstream>

// Global mutex for thread-safe output
std::mutex output_mutex;

// Thread-safe print function
void safe_print(const std::string& message) {
    std::lock_guard<std::mutex> lock(output_mutex);
    std::cout << message << std::endl;
}

// Helper function to create formatted messages easily
std::string format_worker_msg(int workerId, const std::string& action, const std::string& details = "") {
    std::ostringstream oss;
    oss << "Worker " << workerId << " " << action;
    if (!details.empty()) {
        oss << ": " << details;
    }
    return oss.str();
}
class MessageQueue {
private:
    std::queue<std::string> messages;
    std::mutex mtx;
    std::condition_variable cv;
    std::atomic<bool> shutdown{false};

public:
    // Send a message to the queue
    void send(const std::string& message) {
        std::lock_guard<std::mutex> lock(mtx);
        messages.push(message);
        cv.notify_one();
    }

    // Receive a message from the queue (blocking)
    bool receive(std::string& message) {
        std::unique_lock<std::mutex> lock(mtx);
        
        // Wait until there's a message or shutdown is signaled
        cv.wait(lock, [this] { return !messages.empty() || shutdown.load(); });
        
        if (shutdown.load() && messages.empty()) {
            return false; // No more messages and shutdown signaled
        }
        
        message = messages.front();
        messages.pop();
        return true;
    }

    // Signal shutdown to all waiting threads
    void signalShutdown() {
        shutdown.store(true);
        cv.notify_all();
    }
};

// Worker thread function
void workerThread(int workerId, MessageQueue& messageQueue) {
    safe_print(format_worker_msg(workerId, "started"));
    
    std::string message;
    while (messageQueue.receive(message)) {
        safe_print(format_worker_msg(workerId, "received", message));
        
        // Simulate some work
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        
        // Check for special termination message
        if (message == "TERMINATE") {
            safe_print(format_worker_msg(workerId, "terminating"));
            break;
        }
        
        safe_print(format_worker_msg(workerId, "processed", message));
    }
    
    safe_print(format_worker_msg(workerId, "finished"));
}

int main() {
    std::cout << "=== C++ Multithreading Demo ===\n";
    std::cout << "Master thread creating worker threads...\n\n";
    
    // Create message queues for each worker
    MessageQueue queue1, queue2;
    
    // Create worker threads
    std::thread worker1(workerThread, 1, std::ref(queue1));
    std::thread worker2(workerThread, 2, std::ref(queue2));
    
    // Give threads time to start
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    // Master thread sends messages to workers
    safe_print("Master sending messages to workers...");
    
    // Send some messages to worker 1
    queue1.send("Hello from master!");
    queue1.send("Task 1 for worker 1");
    queue1.send("Task 2 for worker 1");
    
    // Send some messages to worker 2
    queue2.send("Greetings from master!");
    queue2.send("Task 1 for worker 2");
    queue2.send("Task 2 for worker 2");
    
    // Wait a bit to see processing
    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    // Send more messages
    queue1.send("Additional task for worker 1");
    queue2.send("Additional task for worker 2");
    
    // Wait for processing
    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    safe_print("\nMaster signaling workers to terminate...");
    
    // Send termination messages
    queue1.send("TERMINATE");
    queue2.send("TERMINATE");
    
    // Wait for workers to finish
    worker1.join();
    worker2.join();
    
    std::cout << "\nAll threads completed. Program finished.\n";
    
    return 0;
}
