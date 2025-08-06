#include "ThreadPool.h"
#include <iostream>

using namespace ThreadPoolLib;

int main() {
    std::cout << "=== Thread Pool Library Demo ===\n";
    
    // Create thread pool with custom configuration
    ThreadPool::Config config;
    config.minThreads = 1;
    config.maxThreads = 1;
    config.maxQueueSize = 100;
    
    ThreadPool pool(config); // This will submit workers to the OS scheduler
    
    std::cout << "Created thread pool with " << pool.GetActiveThreads() << " threads\n\n";
    // Set up job completion callback
    pool.SetCompletionCallback([](const JobResult& result) {
        std::cout << "Job completed: " << result.command << "\n";
        if (result.isSuccess()) {
            std::cout << "Output: " << result.output << "\n";
        } else {
            std::cout << "Error: " << result.error << "\n";
        }
    });
    
    // Submit jobs
    std::cout << "Submitting jobs...\n";
    auto job1 = pool.AddJobAsync("ls -la /tmp | head");
    auto job2 = pool.AddJobAsync("date");
    auto job3 = pool.AddJobAsync("sleep 1 && echo 'Job 3 done'");
    auto job4 = pool.AddJobAsync("sleep 2 && echo 'Job 4 done'");
    auto job5 = pool.AddJobAsync("pwd");

    std::cout << "Submitted jobs with IDs: " << job1 << ", " << job2 << ", " << job3 << ", " << job4 << ", " << job5 << "\n\n";
    
    // Wait for jobs to complete
    std::cout << "Waiting for jobs to complete...\n";
    pool.WaitForAllJobs();
    
    std::cout << "All jobs completed.\n";
    
    return 0;
}