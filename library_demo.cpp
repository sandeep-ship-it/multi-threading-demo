#include "ThreadPool.h"
#include <iostream>
#include <thread>
#include <chrono>

using namespace ThreadPoolLib;

// Example callback functions
void onJobCompleted(const JobResult& result) {
    std::cout << "=== JOB COMPLETED ===\n";
    std::cout << "Command: " << result.command << "\n";
    std::cout << "Worker: " << result.workerId << "\n";
    std::cout << "Exit Code: " << result.exitCode << "\n";
    std::cout << "Execution Time: " << result.executionTime.count() << "ms\n";
    
    if (result.isSuccess()) {
        if (!result.output.empty()) {
            std::cout << "Output: " << result.output.substr(0, 100);
            if (result.output.length() > 100) std::cout << "...";
            std::cout << "\n";
        }
    } else {
        std::cout << "ERROR: Command failed!\n";
    }
    std::cout << "==================\n\n";
}

void onJobStatusChanged(const JobInfo& info) {
    std::cout << "Job " << info.jobId << " (" << info.command.substr(0, 20) << "...) ";
    
    switch (info.status) {
        case JobStatus::QUEUED:
            std::cout << "queued";
            break;
        case JobStatus::RUNNING:
            std::cout << "started on worker " << info.workerId;
            break;
        case JobStatus::COMPLETED:
            std::cout << "completed";
            break;
        case JobStatus::FAILED:
            std::cout << "failed";
            break;
    }
    std::cout << std::endl;
}

void demonstrateBasicUsage() {
    std::cout << "\n=== BASIC USAGE DEMO ===\n";
    
    // Create thread pool with custom configuration
    ThreadPool::Config config;
    config.minThreads = 2;
    config.maxThreads = 6;
    config.maxQueueSize = 100;
    
    ThreadPool pool(config);
    
    std::cout << "Created thread pool with " << pool.GetActiveThreads() << " threads\n\n";
    
    // Submit some jobs synchronously (with futures)
    std::cout << "Submitting synchronous jobs...\n";
    
    auto future1 = pool.AddJob("whoami");
    auto future2 = pool.AddJob("date");
    auto future3 = pool.AddJob("pwd");
    
    // Wait for results
    auto result1 = future1.get();
    auto result2 = future2.get();
    auto result3 = future3.get();
    
    std::cout << "Results received:\n";
    std::cout << "whoami: " << (result1.isSuccess() ? "SUCCESS" : "FAILED") << "\n";
    std::cout << "date: " << (result2.isSuccess() ? "SUCCESS" : "FAILED") << "\n";
    std::cout << "pwd: " << (result3.isSuccess() ? "SUCCESS" : "FAILED") << "\n\n";
    
    std::cout << "Current pool stats:\n";
    std::cout << "Active threads: " << pool.GetActiveThreads() << "\n";
    std::cout << "Completed jobs: " << pool.GetCompletedJobs() << "\n";
    std::cout << "Failed jobs: " << pool.GetFailedJobs() << "\n\n";
}

void demonstrateAsyncUsage() {
    std::cout << "\n=== ASYNC USAGE WITH CALLBACKS DEMO ===\n";
    
    ThreadPool pool;
    
    // Set up callbacks
    pool.SetCompletionCallback(onJobCompleted);
    pool.SetStatusCallback(onJobStatusChanged);
    
    std::cout << "Submitting asynchronous jobs with callbacks...\n\n";
    
    // Submit jobs asynchronously
    std::vector<size_t> jobIds;
    
    jobIds.push_back(pool.AddJobAsync("ls -la"));
    jobIds.push_back(pool.AddJobAsync("ps aux | head -5"));
    jobIds.push_back(pool.AddJobAsync("df -h"));
    jobIds.push_back(pool.AddJobAsync("free -h"));
    jobIds.push_back(pool.AddJobAsync("uname -a"));
    jobIds.push_back(pool.AddJobAsync("ls /nonexistent")); // This will fail
    
    std::cout << "Submitted " << jobIds.size() << " jobs\n";
    std::cout << "Queue size: " << pool.GetQueueSize() << "\n\n";
    
    // Wait for all jobs to complete
    pool.WaitForAllJobs();
    
    std::cout << "\nFinal stats:\n";
    std::cout << "Total completed: " << pool.GetCompletedJobs() << "\n";
    std::cout << "Total failed: " << pool.GetFailedJobs() << "\n";
}

void demonstrateDynamicScaling() {
    std::cout << "\n=== DYNAMIC SCALING DEMO ===\n";
    
    ThreadPool::Config config;
    config.minThreads = 1;
    config.maxThreads = 8;
    config.idleTimeout = std::chrono::milliseconds(2000); // 2 seconds
    
    ThreadPool pool(config);
    
    std::cout << "Starting with " << pool.GetActiveThreads() << " threads\n";
    
    // Submit many jobs to trigger scaling
    std::cout << "Submitting many jobs to trigger scaling...\n";
    
    std::vector<std::future<JobResult>> futures;
    for (int i = 0; i < 10; ++i) {
        futures.push_back(pool.AddJob("sleep 1 && echo 'Job " + std::to_string(i) + " completed'"));
        std::cout << "Jobs queued: " << (i + 1) << ", Active threads: " << pool.GetActiveThreads() << "\n";
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    
    std::cout << "\nPeak threads during load: " << pool.GetActiveThreads() << "\n";
    
    // Wait for all jobs to complete
    for (auto& future : futures) {
        future.get();
    }
    
    std::cout << "All jobs completed. Waiting for thread scaling down...\n";
    
    // Wait a bit to see threads scale down
    std::this_thread::sleep_for(std::chrono::milliseconds(3000));
    
    std::cout << "Threads after idle timeout: " << pool.GetActiveThreads() << "\n";
}

void demonstrateJobMonitoring() {
    std::cout << "\n=== JOB MONITORING DEMO ===\n";
    
    ThreadPool pool;
    
    std::cout << "Submitting long-running jobs for monitoring...\n\n";
    
    // Submit some long-running jobs
    auto jobId1 = pool.AddJobAsync("sleep 2 && echo 'Long job 1 done'");
    auto jobId2 = pool.AddJobAsync("sleep 3 && echo 'Long job 2 done'");
    auto jobId3 = pool.AddJobAsync("for i in {1..5}; do echo \"Progress $i/5\"; sleep 1; done");
    
    std::cout << "Submitted jobs: " << jobId1 << ", " << jobId2 << ", " << jobId3 << "\n\n";
    
    // Monitor job progress
    for (int i = 0; i < 8; ++i) {
        std::cout << "=== Status Check " << (i + 1) << " ===\n";
        
        auto activeJobs = pool.GetActiveJobs();
        std::cout << "Active jobs: " << activeJobs.size() << "\n";
        
        for (const auto& job : activeJobs) {
            std::cout << "Job " << job.jobId << ": " << job.command.substr(0, 30) << "... ";
            
            switch (job.status) {
                case JobStatus::QUEUED: std::cout << "[QUEUED]"; break;
                case JobStatus::RUNNING: std::cout << "[RUNNING on worker " << job.workerId << "]"; break;
                default: break;
            }
            std::cout << "\n";
        }
        
        std::cout << "Queue size: " << pool.GetQueueSize() << "\n";
        std::cout << "Active threads: " << pool.GetActiveThreads() << "\n\n";
        
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }
    
    pool.WaitForAllJobs();
    std::cout << "All monitoring jobs completed!\n";
}

int main() {
    std::cout << "ThreadPool Library Demo\n";
    std::cout << "======================\n";
    
    try {
        demonstrateBasicUsage();
        //demonstrateAsyncUsage();
        //demonstrateDynamicScaling();
        //demonstrateJobMonitoring();
        
        std::cout << "\n=== ALL DEMOS COMPLETED SUCCESSFULLY ===\n";
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}
