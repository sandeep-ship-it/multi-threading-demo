# ThreadPool Library Documentation

A modern C++17 thread pool library designed for parallel system command execution with dynamic scaling, job monitoring, and comprehensive error handling.

## Table of Contents

1. [Quick Start](#quick-start)
2. [Installation](#installation)
3. [Core Concepts](#core-concepts)
4. [API Reference](#api-reference)
5. [Configuration](#configuration)
6. [Usage Examples](#usage-examples)
7. [Best Practices](#best-practices)
8. [Error Handling](#error-handling)
9. [Performance Considerations](#performance-considerations)
10. [Troubleshooting](#troubleshooting)

## Quick Start

```cpp
#include "ThreadPool.h"
using namespace ThreadPoolLib;

int main() {
    // Create thread pool with default configuration
    ThreadPool pool;
    
    // Execute command synchronously
    auto result = pool.AddJob("ls -la").get();
    if (result.isSuccess()) {
        std::cout << "Output: " << result.output << std::endl;
    }
    
    // Execute command asynchronously
    pool.AddJobAsync("date", [](const JobResult& result) {
        std::cout << "Async result: " << result.output << std::endl;
    });
    
    pool.WaitForAllJobs();
    return 0;
}
```

## Installation

### Requirements
- C++17 compatible compiler
- POSIX-compliant system (Linux, macOS, Unix)
- Standard library with threading support

### Integration
1. Copy `ThreadPool.h` and `ThreadPool.cpp` to your project
2. Include the header: `#include "ThreadPool.h"`
3. Link with pthread: `g++ -pthread your_program.cpp ThreadPool.cpp`

### CMake Integration
```cmake
# Add to your CMakeLists.txt
add_executable(your_program your_program.cpp ThreadPool.cpp)
target_link_libraries(your_program pthread)
target_compile_features(your_program PRIVATE cxx_std_17)
```

## Core Concepts

### Job Lifecycle
```
QUEUED → RUNNING → COMPLETED/FAILED
```

### Execution Modes
- **Synchronous**: Returns `std::future<JobResult>`, blocks on `.get()`
- **Asynchronous**: Returns job ID, uses callbacks for results

### Dynamic Scaling
- Automatically adds workers when queue size exceeds thread count
- Removes idle workers after timeout period
- Respects min/max thread limits

## API Reference

### ThreadPool Class

#### Constructor
```cpp
explicit ThreadPool(const Config& config = Config());
```
Creates a thread pool with the specified configuration.

**Parameters:**
- `config`: Configuration object (optional, uses defaults if not provided)

**Example:**
```cpp
ThreadPool::Config config;
config.minThreads = 2;
config.maxThreads = 8;
config.idleTimeout = std::chrono::seconds(30);

ThreadPool pool(config);
```

#### Destructor
```cpp
~ThreadPool();
```
Gracefully shuts down the thread pool, waiting for all jobs to complete.

---

### Job Submission

#### AddJob (Synchronous)
```cpp
std::future<JobResult> AddJob(std::string_view command);
```
Submits a job for synchronous execution.

**Parameters:**
- `command`: Shell command to execute

**Returns:**
- `std::future<JobResult>`: Future that will contain the job result

**Example:**
```cpp
// Submit and wait for result
auto future = pool.AddJob("whoami");
auto result = future.get();

std::cout << "User: " << result.output << std::endl;
std::cout << "Exit code: " << result.exitCode << std::endl;
std::cout << "Execution time: " << result.executionTime.count() << "ms" << std::endl;
```

#### AddJobAsync (Asynchronous)
```cpp
size_t AddJobAsync(std::string_view command);
```
Submits a job for asynchronous execution.

**Parameters:**
- `command`: Shell command to execute

**Returns:**
- `size_t`: Unique job ID for tracking

**Example:**
```cpp
// Set up completion callback
pool.SetCompletionCallback([](const JobResult& result) {
    std::cout << "Job completed: " << result.command << std::endl;
});

// Submit job asynchronously
size_t jobId = pool.AddJobAsync("ls -la /tmp");
std::cout << "Submitted job " << jobId << std::endl;
```

---

### Configuration Management

#### SetMinThreads
```cpp
void SetMinThreads(size_t minThreads);
```
Sets the minimum number of worker threads.

#### SetMaxThreads
```cpp
void SetMaxThreads(size_t maxThreads);
```
Sets the maximum number of worker threads.

#### ResizePool
```cpp
void ResizePool(size_t minThreads, size_t maxThreads);
```
Resizes the thread pool with new min/max limits.

**Example:**
```cpp
// Start conservative, scale up for heavy workload
pool.ResizePool(1, 16);

// Submit many jobs...
for (int i = 0; i < 100; ++i) {
    pool.AddJobAsync("echo 'Job " + std::to_string(i) + "'");
}
```

---

### Monitoring and Statistics

#### GetActiveThreads
```cpp
size_t GetActiveThreads() const;
```
Returns the current number of active worker threads.

#### GetTotalThreads
```cpp
size_t GetTotalThreads() const;
```
Returns the total number of threads (active + idle).

#### GetQueueSize
```cpp
size_t GetQueueSize() const;
```
Returns the current number of jobs in the queue.

#### GetCompletedJobs
```cpp
size_t GetCompletedJobs() const;
```
Returns the total number of successfully completed jobs.

#### GetFailedJobs
```cpp
size_t GetFailedJobs() const;
```
Returns the total number of failed jobs.

**Example:**
```cpp
void printPoolStats(const ThreadPool& pool) {
    std::cout << "Pool Statistics:\n";
    std::cout << "  Active threads: " << pool.GetActiveThreads() << "\n";
    std::cout << "  Queue size: " << pool.GetQueueSize() << "\n";
    std::cout << "  Completed jobs: " << pool.GetCompletedJobs() << "\n";
    std::cout << "  Failed jobs: " << pool.GetFailedJobs() << "\n";
}
```

---

### Job Tracking

#### GetActiveJobs
```cpp
std::vector<JobInfo> GetActiveJobs() const;
```
Returns information about all currently active (queued or running) jobs.

#### GetJobInfo
```cpp
std::optional<JobInfo> GetJobInfo(size_t jobId) const;
```
Returns information about a specific job.

**Example:**
```cpp
// Submit a job and track its progress
size_t jobId = pool.AddJobAsync("sleep 5 && echo 'Done'");

while (auto jobInfo = pool.GetJobInfo(jobId)) {
    switch (jobInfo->status) {
        case JobStatus::QUEUED:
            std::cout << "Job " << jobId << " is queued\n";
            break;
        case JobStatus::RUNNING:
            std::cout << "Job " << jobId << " is running on worker " << jobInfo->workerId << "\n";
            break;
        case JobStatus::COMPLETED:
            std::cout << "Job " << jobId << " completed\n";
            return;
        case JobStatus::FAILED:
            std::cout << "Job " << jobId << " failed\n";
            return;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
}
```

---

### Callbacks

#### SetCompletionCallback
```cpp
void SetCompletionCallback(JobCompletionCallback callback);
```
Sets a callback function that will be called when jobs complete.

#### SetStatusCallback
```cpp
void SetStatusCallback(JobStatusCallback callback);
```
Sets a callback function that will be called when job status changes.

**Example:**
```cpp
// Set up detailed monitoring
pool.SetCompletionCallback([](const JobResult& result) {
    std::cout << "[COMPLETED] " << result.command 
              << " (Exit: " << result.exitCode 
              << ", Time: " << result.executionTime.count() << "ms)\n";
});

pool.SetStatusCallback([](const JobInfo& info) {
    std::cout << "[STATUS] Job " << info.jobId << " is now ";
    switch (info.status) {
        case JobStatus::QUEUED: std::cout << "QUEUED"; break;
        case JobStatus::RUNNING: std::cout << "RUNNING"; break;
        case JobStatus::COMPLETED: std::cout << "COMPLETED"; break;
        case JobStatus::FAILED: std::cout << "FAILED"; break;
    }
    std::cout << "\n";
});
```

---

### Shutdown and Synchronization

#### Shutdown
```cpp
void Shutdown(bool waitForCompletion = true);
```
Initiates thread pool shutdown.

**Parameters:**
- `waitForCompletion`: If true, waits for all jobs to complete before shutting down

#### IsShutdown
```cpp
bool IsShutdown() const;
```
Returns true if the thread pool is shutting down or has shut down.

#### WaitForAllJobs
```cpp
void WaitForAllJobs();
```
Blocks until all submitted jobs have completed.

#### WaitForJob
```cpp
bool WaitForJob(size_t jobId, std::chrono::milliseconds timeout = std::chrono::milliseconds::max());
```
Waits for a specific job to complete.

**Example:**
```cpp
// Submit multiple jobs
std::vector<size_t> jobIds;
for (int i = 0; i < 5; ++i) {
    jobIds.push_back(pool.AddJobAsync("sleep 1 && echo 'Job " + std::to_string(i) + "'"));
}

// Wait for all jobs with timeout
for (size_t jobId : jobIds) {
    if (pool.WaitForJob(jobId, std::chrono::seconds(10))) {
        std::cout << "Job " << jobId << " completed\n";
    } else {
        std::cout << "Job " << jobId << " timed out\n";
    }
}
```

## Configuration

### Config Structure
```cpp
struct Config {
    size_t minThreads = 2;                                    // Minimum worker threads
    size_t maxThreads = std::thread::hardware_concurrency();  // Maximum worker threads
    std::chrono::milliseconds idleTimeout = std::chrono::milliseconds(30000);  // Thread idle timeout
    size_t maxQueueSize = 1000;                              // Maximum queue size
    bool captureOutput = true;                               // Capture command stdout
    bool captureError = true;                                // Capture command stderr
};
```

### Configuration Examples

#### Lightweight Configuration
```cpp
ThreadPool::Config config;
config.minThreads = 1;
config.maxThreads = 4;
config.idleTimeout = std::chrono::seconds(10);
config.maxQueueSize = 50;

ThreadPool pool(config);
```

#### High-Performance Configuration
```cpp
ThreadPool::Config config;
config.minThreads = 4;
config.maxThreads = 16;
config.idleTimeout = std::chrono::minutes(5);
config.maxQueueSize = 10000;

ThreadPool pool(config);
```

#### Memory-Constrained Configuration
```cpp
ThreadPool::Config config;
config.minThreads = 1;
config.maxThreads = 2;
config.maxQueueSize = 10;
config.captureOutput = false;  // Save memory if output not needed
config.captureError = false;

ThreadPool pool(config);
```

## Usage Examples

### Example 1: Parallel System Monitoring
```cpp
#include "ThreadPool.h"
#include <iostream>
#include <vector>

void systemMonitoring() {
    ThreadPool pool;
    
    std::vector<std::string> commands = {
        "df -h",                    // Disk usage
        "free -h",                  // Memory usage
        "ps aux | head -10",        // Top processes
        "uptime",                   // System uptime
        "who",                      // Logged in users
        "netstat -tuln | head -5"   // Network connections
    };
    
    std::cout << "=== System Monitoring Report ===\n\n";
    
    for (const auto& cmd : commands) {
        auto result = pool.AddJob(cmd).get();
        
        std::cout << "Command: " << cmd << "\n";
        std::cout << "Status: " << (result.isSuccess() ? "SUCCESS" : "FAILED") << "\n";
        if (result.isSuccess()) {
            std::cout << "Output:\n" << result.output << "\n";
        } else {
            std::cout << "Error: " << result.error << "\n";
        }
        std::cout << "Execution time: " << result.executionTime.count() << "ms\n";
        std::cout << "---\n\n";
    }
}
```

### Example 2: Batch File Processing
```cpp
void batchFileProcessing() {
    ThreadPool pool;
    
    // Set up progress tracking
    std::atomic<int> completed{0};
    std::atomic<int> failed{0};
    
    pool.SetCompletionCallback([&](const JobResult& result) {
        if (result.isSuccess()) {
            completed.fetch_add(1);
            std::cout << "[✓] Processed: " << result.command << "\n";
        } else {
            failed.fetch_add(1);
            std::cout << "[✗] Failed: " << result.command << "\n";
        }
    });
    
    // Submit batch jobs
    std::vector<std::string> files = {"file1.txt", "file2.txt", "file3.txt"};
    
    for (const auto& file : files) {
        pool.AddJobAsync("wc -l " + file);
        pool.AddJobAsync("head -5 " + file);
        pool.AddJobAsync("tail -5 " + file);
    }
    
    pool.WaitForAllJobs();
    
    std::cout << "\nBatch processing complete!\n";
    std::cout << "Completed: " << completed.load() << "\n";
    std::cout << "Failed: " << failed.load() << "\n";
}
```

### Example 3: Development Workflow Automation
```cpp
void developmentWorkflow() {
    ThreadPool::Config config;
    config.minThreads = 2;
    config.maxThreads = 6;
    
    ThreadPool pool(config);
    
    std::cout << "Starting development workflow...\n";
    
    // Step 1: Code quality checks (parallel)
    auto lintResult = pool.AddJob("eslint src/");
    auto testResult = pool.AddJob("npm test");
    auto buildResult = pool.AddJob("npm run build");
    
    // Wait for all quality checks
    auto lint = lintResult.get();
    auto test = testResult.get();
    auto build = buildResult.get();
    
    bool qualityPassed = lint.isSuccess() && test.isSuccess() && build.isSuccess();
    
    if (qualityPassed) {
        std::cout << "✓ Quality checks passed\n";
        
        // Step 2: Deployment tasks (sequential)
        auto deployStaging = pool.AddJob("deploy-staging.sh").get();
        if (deployStaging.isSuccess()) {
            std::cout << "✓ Deployed to staging\n";
            
            auto runE2E = pool.AddJob("npm run e2e").get();
            if (runE2E.isSuccess()) {
                std::cout << "✓ E2E tests passed\n";
                pool.AddJobAsync("deploy-production.sh");
            }
        }
    } else {
        std::cout << "✗ Quality checks failed - deployment aborted\n";
    }
}
```

### Example 4: Dynamic Scaling Demonstration
```cpp
void demonstrateDynamicScaling() {
    ThreadPool::Config config;
    config.minThreads = 1;
    config.maxThreads = 8;
    config.idleTimeout = std::chrono::seconds(5);
    
    ThreadPool pool(config);
    
    std::cout << "Initial threads: " << pool.GetActiveThreads() << "\n";
    
    // Gradually increase load
    for (int wave = 1; wave <= 3; ++wave) {
        std::cout << "\n--- Load Wave " << wave << " ---\n";
        
        // Submit increasingly more jobs
        int jobCount = wave * 3;
        for (int i = 0; i < jobCount; ++i) {
            pool.AddJobAsync("sleep 2 && echo 'Wave " + std::to_string(wave) + " Job " + std::to_string(i) + "'");
        }
        
        std::cout << "Submitted " << jobCount << " jobs\n";
        std::cout << "Queue size: " << pool.GetQueueSize() << "\n";
        std::cout << "Active threads: " << pool.GetActiveThreads() << "\n";
        
        // Wait a bit to see scaling
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        std::cout << "Threads after scaling: " << pool.GetActiveThreads() << "\n";
    }
    
    pool.WaitForAllJobs();
    std::cout << "\nFinal threads: " << pool.GetActiveThreads() << "\n";
}
```

## Best Practices

### 1. Resource Management
```cpp
// Use RAII - ThreadPool destructor handles cleanup
{
    ThreadPool pool;
    // Submit jobs...
} // Automatic cleanup when pool goes out of scope
```

### 2. Error Handling
```cpp
// Always check job results
auto result = pool.AddJob("risky-command").get();
if (!result.isSuccess()) {
    std::cerr << "Command failed with exit code " << result.exitCode 
              << ": " << result.error << std::endl;
    // Handle error appropriately
}
```

### 3. Performance Optimization
```cpp
// Configure pool based on workload
ThreadPool::Config config;
if (cpuIntensiveTasks) {
    config.maxThreads = std::thread::hardware_concurrency();
} else if (ioIntensiveTasks) {
    config.maxThreads = std::thread::hardware_concurrency() * 2;
}

// Batch similar operations
std::vector<std::future<JobResult>> futures;
for (const auto& file : files) {
    futures.push_back(pool.AddJob("process " + file));
}
```

### 4. Monitoring and Debugging
```cpp
// Enable comprehensive logging
pool.SetCompletionCallback([](const JobResult& result) {
    logJobCompletion(result);
});

pool.SetStatusCallback([](const JobInfo& info) {
    logJobStatusChange(info);
});

// Periodic health checks
std::thread monitor([&pool]() {
    while (!pool.IsShutdown()) {
        logPoolStats(pool);
        std::this_thread::sleep_for(std::chrono::seconds(30));
    }
});
```

## Error Handling

### Common Error Scenarios

#### Command Not Found
```cpp
auto result = pool.AddJob("nonexistent-command").get();
// result.exitCode will be 127 (command not found)
// result.error will contain error message
```

#### Permission Denied
```cpp
auto result = pool.AddJob("cat /etc/shadow").get();
// result.exitCode will be 1 (permission denied)
// result.error will contain "Permission denied"
```

#### Timeout Handling
```cpp
// For long-running commands, monitor progress
size_t jobId = pool.AddJobAsync("very-long-operation");

if (!pool.WaitForJob(jobId, std::chrono::minutes(5))) {
    std::cout << "Job timed out - may still be running\n";
}
```

### Exception Safety
```cpp
try {
    ThreadPool pool;
    auto result = pool.AddJob("command").get();
    // Process result...
} catch (const std::exception& e) {
    std::cerr << "Thread pool error: " << e.what() << std::endl;
}
```

## Performance Considerations

### Thread Count Guidelines
- **CPU-bound tasks**: `std::thread::hardware_concurrency()`
- **I/O-bound tasks**: `2 * std::thread::hardware_concurrency()`
- **Mixed workload**: Start conservative, let dynamic scaling adjust

### Memory Usage
- Each thread uses ~8MB of stack space
- Job queue memory grows with pending jobs
- Consider `maxQueueSize` for memory-constrained environments

### Command Optimization
```cpp
// Efficient: Single command with pipes
pool.AddJob("ps aux | grep nginx | wc -l");

// Less efficient: Multiple separate commands
auto ps = pool.AddJob("ps aux").get();
auto grep = pool.AddJob("echo '" + ps.output + "' | grep nginx").get();
auto wc = pool.AddJob("echo '" + grep.output + "' | wc -l").get();
```

## Troubleshooting

### Common Issues

#### Deadlock Detection
```cpp
// Monitor for stuck jobs
auto activeJobs = pool.GetActiveJobs();
for (const auto& job : activeJobs) {
    auto runTime = std::chrono::system_clock::now() - job.startTime;
    if (runTime > std::chrono::minutes(10)) {
        std::cout << "Warning: Job " << job.jobId 
                  << " has been running for " 
                  << std::chrono::duration_cast<std::chrono::minutes>(runTime).count() 
                  << " minutes\n";
    }
}
```

#### Memory Leaks
```cpp
// Use valgrind to check for leaks
// The library uses RAII and smart pointers to prevent leaks

// Monitor memory usage
void checkMemoryUsage() {
    std::ifstream status("/proc/self/status");
    std::string line;
    while (std::getline(status, line)) {
        if (line.find("VmRSS:") == 0) {
            std::cout << "Memory usage: " << line << std::endl;
        }
    }
}
```

#### Performance Issues
```cpp
// Profile job execution times
pool.SetCompletionCallback([](const JobResult& result) {
    if (result.executionTime > std::chrono::seconds(1)) {
        std::cout << "Slow job detected: " << result.command 
                  << " took " << result.executionTime.count() << "ms\n";
    }
});
```

---

## API Summary

### Core Classes
- `ThreadPool` - Main thread pool class
- `JobResult` - Job execution result
- `JobInfo` - Job tracking information
- `ThreadPool::Config` - Configuration structure

### Key Methods
- `AddJob()` - Synchronous job submission
- `AddJobAsync()` - Asynchronous job submission
- `SetCompletionCallback()` - Set completion callback
- `SetStatusCallback()` - Set status change callback
- `WaitForAllJobs()` - Wait for all jobs to complete
- `GetActiveThreads()` - Get current thread count
- `GetQueueSize()` - Get current queue size

### Callback Types
- `JobCompletionCallback` - Called when jobs complete
- `JobStatusCallback` - Called when job status changes

For more examples and advanced usage, see the included `library_demo.cpp` file.
