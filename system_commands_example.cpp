#include <iostream>
#include <thread>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <string>
#include <chrono>
#include <atomic>
#include <sstream>
#include <vector>
#include <functional>
#include <memory>
#include <cstdlib>
#include <cstdio>
#include <array>

// Global mutex for thread-safe output
std::mutex output_mutex;

// Thread-safe print function
void safe_print(const std::string& message) {
    std::lock_guard<std::mutex> lock(output_mutex);
    std::cout << message << std::endl;
}

// Command interface - represents a task to be executed
class Command {
public:
    virtual ~Command() = default;
    virtual void execute() = 0;
    virtual std::string getName() const = 0;
};

// System command that executes shell commands
class SystemCommand : public Command {
private:
    std::string fullCommand;
    
    // Helper function to execute command and capture output
    std::pair<std::string, int> executeCommand(const std::string& cmd) {
        std::array<char, 128> buffer;
        std::string result;
        
        // Use popen to execute command and capture output
        std::unique_ptr<FILE, decltype(&pclose)> pipe(popen(cmd.c_str(), "r"), pclose);
        
        if (!pipe) {
            return {"Error: Failed to execute command", -1};
        }
        
        while (fgets(buffer.data(), buffer.size(), pipe.get()) != nullptr) {
            result += buffer.data();
        }
        
        int exitCode = pclose(pipe.release());
        return {result, exitCode};
    }
    
public:
    explicit SystemCommand(const std::string& cmd) : fullCommand(cmd) {}
    
    void execute() override {
        safe_print("Executing: " + fullCommand);
        
        auto start = std::chrono::high_resolution_clock::now();
        auto [output, exitCode] = executeCommand(fullCommand);
        auto end = std::chrono::high_resolution_clock::now();
        
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        
        // Print the output (trim trailing newlines for cleaner display)
        if (!output.empty() && output.back() == '\n') {
            output.pop_back();
        }
        
        if (exitCode == 0) {
            if (!output.empty()) {
                safe_print("Output:\n" + output);
            } else {
                safe_print("Command executed successfully (no output)");
            }
        } else {
            safe_print("Command failed with exit code: " + std::to_string(exitCode));
            if (!output.empty()) {
                safe_print("Error output:\n" + output);
            }
        }
        
        safe_print("Execution time: " + std::to_string(duration.count()) + "ms");
    }
    
    std::string getName() const override {
        return "SystemCommand(" + fullCommand + ")";
    }
};

// Thread-safe command queue shared by all workers
class CommandQueue {
private:
    std::queue<std::shared_ptr<Command>> commands;
    mutable std::mutex mtx;
    std::condition_variable cv;
    std::atomic<bool> shutdown{false};
    
public:
    void enqueue(std::shared_ptr<Command> command) {
        {
            std::lock_guard<std::mutex> lock(mtx);
            commands.push(command);
            safe_print("Enqueued: " + command->getName() + " (Queue size: " + std::to_string(commands.size()) + ")");
        }
        cv.notify_one();
    }
    
    std::shared_ptr<Command> dequeue() {
        std::unique_lock<std::mutex> lock(mtx);
        cv.wait(lock, [this] { return !commands.empty() || shutdown.load(); });
        
        if (shutdown.load() && commands.empty()) {
            return nullptr;
        }
        
        auto command = commands.front();
        commands.pop();
        return command;
    }
    
    void signalShutdown() {
        shutdown.store(true);
        cv.notify_all();
    }
    
    size_t size() const {
        std::lock_guard<std::mutex> lock(mtx);
        return commands.size();
    }
};

// Worker thread function
void workerThread(int workerId, CommandQueue& commandQueue) {
    safe_print("Worker " + std::to_string(workerId) + " started");
    
    while (true) {
        auto command = commandQueue.dequeue();
        if (!command) {
            safe_print("Worker " + std::to_string(workerId) + " shutting down");
            break;
        }
        
        safe_print("Worker " + std::to_string(workerId) + " executing: " + command->getName());
        
        try {
            command->execute();
            safe_print("Worker " + std::to_string(workerId) + " completed: " + command->getName());
        } catch (const std::exception& e) {
            safe_print("Worker " + std::to_string(workerId) + " error: " + e.what());
        }
    }
    
    safe_print("Worker " + std::to_string(workerId) + " finished");
}

// Helper function to create system commands easily
std::shared_ptr<Command> cmd(const std::string& command) {
    return std::make_shared<SystemCommand>(command);
}

// Thread Pool class
class ThreadPool {
private:
    std::vector<std::thread> workers;
    CommandQueue& commandQueue;
    
public:
    ThreadPool(CommandQueue& queue, int numWorkers) : commandQueue(queue) {
        safe_print("Creating thread pool with " + std::to_string(numWorkers) + " workers");
        
        for (int i = 1; i <= numWorkers; ++i) {
            workers.emplace_back(workerThread, i, std::ref(commandQueue));
        }
    }
    
    ~ThreadPool() {
        commandQueue.signalShutdown();
        for (auto& worker : workers) {
            if (worker.joinable()) {
                worker.join();
            }
        }
        safe_print("Thread pool destroyed");
    }
};

int main() {
    std::cout << "=== System Command Execution with Thread Pool ===\n";
    std::cout << "This demo shows how to execute shell commands in parallel using worker threads.\n\n";
    
    CommandQueue commandQueue;
    ThreadPool threadPool(commandQueue, 4); // 4 workers for better parallelism
    
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    safe_print("Enqueuing system commands for parallel execution...\n");
    
    // Basic system information commands
    commandQueue.enqueue(cmd("whoami"));
    commandQueue.enqueue(cmd("hostname"));
    commandQueue.enqueue(cmd("date"));
    commandQueue.enqueue(cmd("uptime"));
    
    // File system commands
    commandQueue.enqueue(cmd("pwd"));
    commandQueue.enqueue(cmd("ls -la"));
    commandQueue.enqueue(cmd("df -h"));
    
    // Process and system monitoring
    commandQueue.enqueue(cmd("ps aux | head -10"));
    commandQueue.enqueue(cmd("free -h"));
    commandQueue.enqueue(cmd("cat /proc/cpuinfo | grep 'model name' | head -1"));
    
    // Network commands (these might take longer)
    commandQueue.enqueue(cmd("netstat -tuln | head -5"));
    
    // Text processing commands
    commandQueue.enqueue(cmd("echo 'Hello from system command!'"));
    commandQueue.enqueue(cmd("ls | wc -l"));
    commandQueue.enqueue(cmd("find . -name '*.cpp' | head -5"));
    
    // Some commands that demonstrate error handling
    commandQueue.enqueue(cmd("ls /nonexistent_directory"));  // This will fail
    commandQueue.enqueue(cmd("echo 'This command will succeed'"));
    
    // Math calculations using shell
    commandQueue.enqueue(cmd("echo $((15 * 7))"));
    commandQueue.enqueue(cmd("expr 100 / 4"));
    
    // Final commands
    commandQueue.enqueue(cmd("echo 'All system commands completed!'"));
    
    // Wait for all commands to be processed
    safe_print("\nWaiting for all commands to complete...");
    
    while (commandQueue.size() > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    
    // Give workers time to finish current tasks
    std::this_thread::sleep_for(std::chrono::seconds(2));
    
    safe_print("\nAll commands processed. Shutting down...");
    
    return 0;
}
