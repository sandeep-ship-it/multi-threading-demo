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

// Concrete command implementations
class PrintCommand : public Command {
private:
    std::string message;
    
public:
    PrintCommand(const std::string& msg) : message(msg) {}
    
    void execute() override {
        safe_print("Executing PrintCommand: " + message);
        std::this_thread::sleep_for(std::chrono::milliseconds(200)); // Simulate work
    }
    
    std::string getName() const override {
        return "PrintCommand(" + message + ")";
    }
};

class CalculationCommand : public Command {
private:
    int a, b;
    std::string operation;
    
public:
    CalculationCommand(int x, int y, const std::string& op) : a(x), b(y), operation(op) {}
    
    void execute() override {
        int result = 0;
        if (operation == "add") {
            result = a + b;
        } else if (operation == "multiply") {
            result = a * b;
        }
        
        safe_print("Executing CalculationCommand: " + std::to_string(a) + " " + 
                  operation + " " + std::to_string(b) + " = " + std::to_string(result));
        std::this_thread::sleep_for(std::chrono::milliseconds(300)); // Simulate work
    }
    
    std::string getName() const override {
        return "CalculationCommand(" + std::to_string(a) + " " + operation + " " + std::to_string(b) + ")";
    }
};

class DelayCommand : public Command {
private:
    int delay_ms;
    
public:
    DelayCommand(int delay) : delay_ms(delay) {}
    
    void execute() override {
        safe_print("Executing DelayCommand: waiting " + std::to_string(delay_ms) + "ms");
        std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms));
        safe_print("DelayCommand completed");
    }
    
    std::string getName() const override {
        return "DelayCommand(" + std::to_string(delay_ms) + "ms)";
    }
};

class SystemCommand : public Command {
private:
    std::string command;
    std::vector<std::string> arguments;
    
    // Helper function to execute command and capture output
    std::string executeCommand(const std::string& cmd) {
        std::array<char, 128> buffer;
        std::string result;
        
        // Use popen to execute command and capture output
        std::unique_ptr<FILE, decltype(&pclose)> pipe(popen(cmd.c_str(), "r"), pclose);
        
        if (!pipe) {
            return "Error: Failed to execute command";
        }
        
        while (fgets(buffer.data(), buffer.size(), pipe.get()) != nullptr) {
            result += buffer.data();
        }
        
        return result;
    }
    
public:
    // Constructor for command with arguments
    SystemCommand(const std::string& cmd, const std::vector<std::string>& args) 
        : command(cmd), arguments(args) {}
    
    // Constructor for simple command string (e.g., "ls -l")
    explicit SystemCommand(const std::string& fullCommand) : command(fullCommand) {}
    
    void execute() override {
        std::string fullCommand;
        
        if (arguments.empty()) {
            // Simple command string
            fullCommand = command;
        } else {
            // Build command with arguments
            fullCommand = command;
            for (const auto& arg : arguments) {
                fullCommand += " " + arg;
            }
        }
        
        safe_print("Executing SystemCommand: " + fullCommand);
        
        // Execute the command
        std::string output = executeCommand(fullCommand);
        
        // Print the output (trim trailing newlines for cleaner display)
        if (!output.empty() && output.back() == '\n') {
            output.pop_back();
        }
        
        if (!output.empty()) {
            safe_print("Command output:\n" + output);
        } else {
            safe_print("Command executed successfully (no output)");
        }
    }
    
    std::string getName() const override {
        if (arguments.empty()) {
            return "SystemCommand(" + command + ")";
        } else {
            std::string fullCmd = command;
            for (const auto& arg : arguments) {
                fullCmd += " " + arg;
            }
            return "SystemCommand(" + fullCmd + ")";
        }
    }
};

// Thread-safe command queue shared by all workers
class CommandQueue {
private:
    std::queue<std::shared_ptr<Command>> commands;
    mutable std::mutex mtx;  // mutable allows locking in const methods
    std::condition_variable cv;
    std::atomic<bool> shutdown{false};
    
public:
    // Add a command to the queue
    void enqueue(std::shared_ptr<Command> command) {
        {
            std::lock_guard<std::mutex> lock(mtx);
            commands.push(command);
            safe_print("Enqueued: " + command->getName() + " (Queue size: " + std::to_string(commands.size()) + ")");
        }
        cv.notify_one(); // Wake up one worker
    }
    
    // Get next command from queue (blocking)
    std::shared_ptr<Command> dequeue() {
        std::unique_lock<std::mutex> lock(mtx);
        
        // Wait until there's a command or shutdown is signaled
        cv.wait(lock, [this] { return !commands.empty() || shutdown.load(); });
        
        if (shutdown.load() && commands.empty()) {
            return nullptr; // Shutdown and no more commands
        }
        
        auto command = commands.front();
        commands.pop();
        return command;
    }
    
    // Signal shutdown to all waiting workers
    void signalShutdown() {
        shutdown.store(true);
        cv.notify_all(); // Wake up ALL workers
    }
    
    // Get current queue size (for monitoring)
    size_t size() const {
        std::lock_guard<std::mutex> lock(mtx);
        return commands.size();
    }
    
    bool isShutdown() const {
        return shutdown.load();
    }
};

// Worker thread function - part of the thread pool
void workerThread(int workerId, CommandQueue& commandQueue) {
    safe_print("Worker " + std::to_string(workerId) + " started and waiting for commands");
    
    while (true) {
        auto command = commandQueue.dequeue();
        
        if (!command) {
            // Shutdown signal received
            safe_print("Worker " + std::to_string(workerId) + " shutting down");
            break;
        }
        
        safe_print("Worker " + std::to_string(workerId) + " received: " + command->getName());
        
        // Execute the command
        try {
            command->execute();
            safe_print("Worker " + std::to_string(workerId) + " completed: " + command->getName());
        } catch (const std::exception& e) {
            safe_print("Worker " + std::to_string(workerId) + " error executing " + 
                      command->getName() + ": " + e.what());
        }
    }
    
    safe_print("Worker " + std::to_string(workerId) + " finished");
}

// Thread Pool class to manage workers
class ThreadPool {
private:
    std::vector<std::thread> workers;
    CommandQueue& commandQueue;
    
public:
    ThreadPool(CommandQueue& queue, int numWorkers) : commandQueue(queue) {
        safe_print("Creating thread pool with " + std::to_string(numWorkers) + " workers");
        
        // Create worker threads
        for (int i = 1; i <= numWorkers; ++i) {
            workers.emplace_back(workerThread, i, std::ref(commandQueue));
        }
    }
    
    ~ThreadPool() {
        // Shutdown and wait for all workers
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
    std::cout << "=== C++ Thread Pool with Command Queue Demo ===\n";
    std::cout << "Creating shared command queue and thread pool...\n\n";
    
    // Create shared command queue
    CommandQueue commandQueue;
    
    // Create thread pool with 3 workers
    ThreadPool threadPool(commandQueue, 3);
    
    // Give workers time to start
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    
    // Main thread acts as command producer
    safe_print("Main thread starting to enqueue commands...");
    
    // Enqueue various types of commands including system commands
    commandQueue.enqueue(std::make_shared<PrintCommand>("Hello from main thread!"));
    commandQueue.enqueue(std::make_shared<SystemCommand>("ls", std::vector<std::string>{"-l", "/home"}));
    commandQueue.enqueue(std::make_shared<CalculationCommand>(10, 5, "add"));
    commandQueue.enqueue(std::make_shared<SystemCommand>("date"));
    commandQueue.enqueue(std::make_shared<DelayCommand>(400));
    commandQueue.enqueue(std::make_shared<PrintCommand>("Processing batch 1"));
    commandQueue.enqueue(std::make_shared<SystemCommand>("ps aux | head -5"));
    commandQueue.enqueue(std::make_shared<CalculationCommand>(8, 3, "multiply"));
    
    // Wait a bit and add more commands
    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    safe_print("Main thread adding more commands...");
    commandQueue.enqueue(std::make_shared<PrintCommand>("Batch 2 starting"));
    commandQueue.enqueue(std::make_shared<SystemCommand>("whoami"));
    commandQueue.enqueue(std::make_shared<DelayCommand>(200));
    commandQueue.enqueue(std::make_shared<SystemCommand>("uname -a"));
    commandQueue.enqueue(std::make_shared<CalculationCommand>(15, 7, "add"));
    commandQueue.enqueue(std::make_shared<SystemCommand>("pwd"));
    commandQueue.enqueue(std::make_shared<PrintCommand>("Almost done"));
    
    // Add final batch
    std::this_thread::sleep_for(std::chrono::milliseconds(800));
    safe_print("Main thread adding final commands...");
    
    for (int i = 1; i <= 3; ++i) {
        commandQueue.enqueue(std::make_shared<PrintCommand>("Final task " + std::to_string(i)));
    }
    
    // Add some final system commands
    commandQueue.enqueue(std::make_shared<SystemCommand>("echo 'Thread pool demo completed!'"));
    commandQueue.enqueue(std::make_shared<SystemCommand>("ls -1 | wc -l"));
    
    // Wait for all commands to be processed
    safe_print("Main thread waiting for all commands to be processed...");
    
    while (commandQueue.size() > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    
    // Give workers time to finish current tasks
    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    safe_print("Main thread signaling shutdown...");
    
    // ThreadPool destructor will handle shutdown and joining
    return 0;
}
