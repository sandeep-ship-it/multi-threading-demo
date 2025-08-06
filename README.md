# C++ Multithreading Learning Project

This project demonstrates basic multithreading concepts in C++ with message passing between threads.

## Program Overview

The program creates:
- **1 Master Thread**: The main thread that sends messages to worker threads
- **2 Worker Threads**: Background threads that receive and process messages

## Key Concepts Demonstrated

### 1. Thread Creation
- Uses `std::thread` to create worker threads
- Passes parameters to thread functions using `std::ref()`

### 2. Thread-Safe Communication
- **MessageQueue Class**: A thread-safe queue for message passing
- **Mutex (`std::mutex`)**: Protects shared data from race conditions
- **Condition Variable (`std::condition_variable`)**: Enables efficient thread blocking/waking

### 3. Synchronization
- **Lock Guard (`std::lock_guard`)**: RAII-style automatic mutex locking
- **Unique Lock (`std::unique_lock`)**: More flexible locking for condition variables
- **Atomic Variables (`std::atomic`)**: Lock-free thread-safe variables

### 4. Thread Lifecycle Management
- Proper thread creation and cleanup
- Graceful shutdown mechanism
- `join()` to wait for thread completion

## How It Works

1. **Initialization**: Master thread creates two worker threads, each with its own message queue
2. **Message Sending**: Master sends various messages to workers through thread-safe queues
3. **Message Processing**: Workers receive messages, simulate work, and process them
4. **Termination**: Master sends "TERMINATE" messages, workers shut down gracefully
5. **Cleanup**: Master waits for all workers to finish using `join()`

## Building and Running

### Using Make:
```bash
# Build all programs
make

# Build and run the main program (message passing)
make run

# Build and run the simple example (basic threading)
make run-simple

# Build and run the advanced example (shared task queue)
make run-advanced

# Build and run the thread pool example (command pattern)
make run-threadpool

# Build and run the system commands example (shell command execution)
make run-syscmd

# Build and run the ThreadPool library demo
make run-library

# Build with debug symbols
make debug

# Clean build artifacts
make clean
```

### Manual Compilation:
```bash
g++ -std=c++17 -Wall -Wextra -O2 -pthread -o multithreading_demo main.cpp
./multithreading_demo
```

## Sample Output
```
=== C++ Multithreading Demo ===
Master thread creating worker threads...

Worker 1 started
Worker 2 started
Master sending messages to workers...
Worker 1 received: Hello from master!
Worker 2 received: Greetings from master!
Worker 1 processed: Hello from master!
Worker 2 processed: Greetings from master!
Worker 1 received: Task 1 for worker 1
Worker 2 received: Task 1 for worker 2
...
```

## Learning Points

- **Race Conditions**: Without proper synchronization, multiple threads accessing shared data can cause unpredictable behavior
- **Deadlocks**: Can occur when threads wait for each other indefinitely
- **Thread Safety**: The MessageQueue class demonstrates how to make data structures thread-safe
- **RAII**: Lock guards automatically release mutexes when going out of scope
- **Blocking vs Non-blocking**: The queue uses blocking operations with condition variables for efficiency

## Extensions You Can Try

1. **Priority Messages**: Add priority levels to messages
2. **Multiple Queues**: Create a single queue shared by all workers ✅ **IMPLEMENTED** - See `thread_pool_example.cpp`
3. **Thread Pool**: Create a reusable thread pool pattern ✅ **IMPLEMENTED** - See `thread_pool_example.cpp`
4. **Producer-Consumer**: Implement the classic producer-consumer pattern ✅ **IMPLEMENTED** - See `thread_pool_example.cpp`
5. **Benchmarking**: Measure performance with different numbers of threads

## Thread Pool Example

The project now includes a complete **thread pool implementation** (`thread_pool_example.cpp`) that demonstrates:

### Key Features:
- **Shared Command Queue**: All workers read from a single queue
- **Command Pattern**: Different types of tasks (Print, Calculate, Delay)
- **Persistent Workers**: Workers continuously process commands until shutdown
- **Thread-Safe Operations**: All queue operations are properly synchronized
- **Graceful Shutdown**: Clean termination of all worker threads

### How to Run:
```bash
make run-threadpool
```

### Architecture:
1. **Main Thread**: Acts as producer, enqueues commands
2. **Worker Threads**: Form a thread pool, continuously dequeue and execute commands
3. **Shared Queue**: Thread-safe queue using mutex and condition variables
4. **Command Objects**: Polymorphic commands with different behaviors

This pattern is ideal for:
- **Web Servers**: Processing HTTP requests
- **Task Processing**: Background job queues
- **Parallel Computing**: Distributing work across CPU cores
- **Event Handling**: Processing events in order

## System Commands Example

The project also includes a **system command execution example** (`system_commands_example.cpp`) that demonstrates:

### Key Features:
- **Shell Command Execution**: Execute any shell command (`ls`, `ps`, `grep`, etc.)
- **Output Capture**: Capture and display command output
- **Error Handling**: Handle failed commands and show exit codes
- **Execution Timing**: Measure how long each command takes
- **Parallel Execution**: Multiple commands run simultaneously across workers

### How to Run:
```bash
make run-syscmd
```

### Example Commands Demonstrated:
- **System Info**: `whoami`, `hostname`, `date`, `uptime`
- **File Operations**: `ls -la`, `pwd`, `find`
- **Process Monitoring**: `ps aux`, `free -h`
- **Text Processing**: `grep`, `wc`, `echo`
- **Error Cases**: Commands that fail intentionally

This approach allows you to:
- **Parallelize System Tasks**: Run multiple system commands concurrently
- **Build System Automation**: Create complex workflows with shell commands
- **Monitor Systems**: Execute monitoring commands in parallel
- **Process Data**: Use shell tools for data processing tasks

## ThreadPool Library (Professional Reusable Library)

The project culminates with a **complete ThreadPool library** (`ThreadPool.h`, `ThreadPool.cpp`, `library_demo.cpp`) designed for production use:

### Key Features:
- **Dynamic Thread Scaling**: Automatically adjusts thread count based on workload
- **Job Monitoring**: Track job status, execution time, and results  
- **Error Handling**: Comprehensive error reporting and command failure detection
- **Asynchronous Execution**: Support for both synchronous and asynchronous job submission
- **Callback Support**: Optional callbacks for job completion events
- **Thread Safety**: Fully thread-safe implementation with proper synchronization

### API Highlights:
```cpp
ThreadPool pool(2);  // Create pool with initial threads

// Synchronous execution
auto result = pool.AddJob("ls -la");
if (result.success) {
    std::cout << result.output << std::endl;
}

// Asynchronous execution with callback
pool.AddJobAsync("date", [](const JobResult& result) {
    std::cout << "Job completed: " << result.command << std::endl;
});

// Monitor pool statistics
std::cout << "Active threads: " << pool.GetActiveThreads() << std::endl;
std::cout << "Completed jobs: " << pool.GetCompletedJobs() << std::endl;
```

### How to Run:
```bash
make run-library
```

### Library Benefits:
- **Reusable**: Drop-in library for any C++ project
- **Professional**: Production-ready with proper error handling
- **Scalable**: Handles varying workloads efficiently
- **Monitored**: Built-in job tracking and statistics
- **Flexible**: Both sync and async execution modes

This library is perfect for:
- **System Administration**: Parallel system command execution
- **DevOps Automation**: Build and deployment pipelines
- **Monitoring Tools**: Concurrent system health checks
- **Data Processing**: Parallel data transformation tasks
- **Testing Frameworks**: Concurrent test execution
