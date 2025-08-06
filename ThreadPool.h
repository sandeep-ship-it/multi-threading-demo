#pragma once

#include <thread>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <string>
#include <string_view>
#include <chrono>
#include <atomic>
#include <vector>
#include <functional>
#include <memory>
#include <future>
#include <unordered_map>
#include <optional>

namespace ThreadPoolLib {

// Job execution result
struct JobResult {
    std::string command;
    std::string output;
    std::string error;
    int exitCode;
    std::chrono::milliseconds executionTime;
    std::chrono::system_clock::time_point startTime;
    std::chrono::system_clock::time_point endTime;
    size_t workerId;
    
    bool isSuccess() const { return exitCode == 0; }
};

// Job status for monitoring
enum class JobStatus {
    QUEUED,
    RUNNING,
    COMPLETED,
    FAILED
};

// Job information for tracking
struct JobInfo {
    size_t jobId;
    std::string command;
    JobStatus status;
    std::chrono::system_clock::time_point queuedTime;
    std::chrono::system_clock::time_point startTime;
    std::chrono::system_clock::time_point endTime;
    size_t workerId;
    
    JobInfo(size_t id, const std::string& cmd) 
        : jobId(id), command(cmd), status(JobStatus::QUEUED), 
          queuedTime(std::chrono::system_clock::now()), workerId(0) {}
};

// Callback function types
using JobCompletionCallback = std::function<void(const JobResult&)>;
using JobStatusCallback = std::function<void(const JobInfo&)>;

class ThreadPool {
public:
    // Configuration structure
    struct Config {
        size_t minThreads = 2;
        size_t maxThreads = std::thread::hardware_concurrency();
        std::chrono::milliseconds idleTimeout = std::chrono::milliseconds(30000); // 30 seconds
        size_t maxQueueSize = 1000;
        bool captureOutput = true;
        bool captureError = true;
        
        Config() {
            if (maxThreads == 0) maxThreads = 4; // fallback if hardware_concurrency fails
        }
    };

private:
    // Internal job structure
    struct Job {
        size_t id;
        std::string command;
        std::promise<JobResult> resultPromise;
        std::chrono::system_clock::time_point queuedTime;
        
        Job(size_t jobId, std::string_view cmd) 
            : id(jobId), command(cmd), queuedTime(std::chrono::system_clock::now()) {}
    };

    // Thread pool state
    Config config_;
    std::vector<std::thread> workers_;
    std::queue<std::unique_ptr<Job>> jobQueue_;
    mutable std::mutex queueMutex_;
    std::condition_variable queueCondition_;
    std::condition_variable workerCondition_;
    std::atomic<bool> shutdown_{false};
    std::atomic<size_t> activeWorkers_{0};
    std::atomic<size_t> nextJobId_{1};
    
    // Job tracking
    std::unordered_map<size_t, JobInfo> jobTracker_;
    mutable std::mutex trackerMutex_;
    
    // Callbacks
    JobCompletionCallback completionCallback_;
    JobStatusCallback statusCallback_;
    mutable std::mutex callbackMutex_;
    
    // Statistics
    std::atomic<size_t> totalJobsCompleted_{0};
    std::atomic<size_t> totalJobsFailed_{0};
    
    // Private methods
    void workerThreadFunction(size_t workerId);
    JobResult executeCommand(const std::string& command, size_t workerId);
    void updateJobStatus(size_t jobId, JobStatus status, size_t workerId = 0);
    void addWorkerIfNeeded();
    void removeWorkerIfNeeded();
    std::pair<std::string, int> runSystemCommand(const std::string& command);

public:
    // Constructor
    explicit ThreadPool(const Config& config = Config());
    
    // Destructor
    ~ThreadPool();
    
    // Non-copyable, non-movable
    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;
    ThreadPool(ThreadPool&&) = delete;
    ThreadPool& operator=(ThreadPool&&) = delete;
    
    // Job management
    std::future<JobResult> AddJob(std::string_view command);
    size_t AddJobAsync(std::string_view command); // Returns job ID, use callbacks for result
    
    // Thread pool management
    void SetMinThreads(size_t minThreads);
    void SetMaxThreads(size_t maxThreads);
    void ResizePool(size_t minThreads, size_t maxThreads);
    
    // Monitoring and statistics
    size_t GetActiveThreads() const { return activeWorkers_.load(); }
    size_t GetTotalThreads() const;
    size_t GetQueueSize() const;
    size_t GetCompletedJobs() const { return totalJobsCompleted_.load(); }
    size_t GetFailedJobs() const { return totalJobsFailed_.load(); }
    
    // Job tracking
    std::vector<JobInfo> GetActiveJobs() const;
    std::optional<JobInfo> GetJobInfo(size_t jobId) const;
    
    // Callbacks
    void SetCompletionCallback(JobCompletionCallback callback);
    void SetStatusCallback(JobStatusCallback callback);
    
    // Shutdown
    void Shutdown(bool waitForCompletion = true);
    bool IsShutdown() const { return shutdown_.load(); }
    
    // Utility
    void WaitForAllJobs();
    bool WaitForJob(size_t jobId, std::chrono::milliseconds timeout = std::chrono::milliseconds::max());
};

// Utility functions
std::string FormatJobResult(const JobResult& result);
std::string FormatJobInfo(const JobInfo& info);

} // namespace ThreadPoolLib
