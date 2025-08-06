#include "ThreadPool.h"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <cstdio>
#include <array>
#include <unordered_map>
#include <optional>

namespace ThreadPoolLib {

ThreadPool::ThreadPool(const Config& config) : config_(config) {
    if (config_.minThreads > config_.maxThreads) {
        throw std::invalid_argument("minThreads cannot be greater than maxThreads");
    }
    
    // Start with minimum number of threads
    for (size_t i = 0; i < config_.minThreads; ++i) {
        workers_.emplace_back(&ThreadPool::workerThreadFunction, this, i + 1);
        ++activeWorkers_;
    }
}

ThreadPool::~ThreadPool() {
    Shutdown(true);
}

std::future<JobResult> ThreadPool::AddJob(std::string_view command) {
    if (shutdown_.load()) {
        throw std::runtime_error("Cannot add job to shutdown thread pool");
    }
    
    auto job = std::make_unique<Job>(nextJobId_++, command);
    auto future = job->resultPromise.get_future();
    size_t jobId = job->id;
    
    // Add to job tracker
    {
        std::lock_guard<std::mutex> lock(trackerMutex_);
        jobTracker_.emplace(jobId, JobInfo(jobId, std::string(command)));
    }
    
    // Add to queue
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        if (jobQueue_.size() >= config_.maxQueueSize) {
            throw std::runtime_error("Job queue is full");
        }
        jobQueue_.push(std::move(job));
    }
    
    updateJobStatus(jobId, JobStatus::QUEUED);
    queueCondition_.notify_one();
    addWorkerIfNeeded();
    
    return future;
}

size_t ThreadPool::AddJobAsync(std::string_view command) {
    if (shutdown_.load()) {
        throw std::runtime_error("Cannot add job to shutdown thread pool");
    }
    
    auto job = std::make_unique<Job>(nextJobId_++, command);
    size_t jobId = job->id;
    
    // Add to job tracker
    {
        std::lock_guard<std::mutex> lock(trackerMutex_);
        jobTracker_.emplace(jobId, JobInfo(jobId, std::string(command)));
    }
    
    // Add to queue
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        if (jobQueue_.size() >= config_.maxQueueSize) {
            throw std::runtime_error("Job queue is full");
        }
        jobQueue_.push(std::move(job));
    }
    
    updateJobStatus(jobId, JobStatus::QUEUED);
    queueCondition_.notify_one();
    addWorkerIfNeeded();
    
    return jobId;
}

void ThreadPool::workerThreadFunction(size_t workerId) {
    while (!shutdown_.load()) {
        std::unique_ptr<Job> job;
        
        // Get job from queue
        {
            std::unique_lock<std::mutex> lock(queueMutex_);
            queueCondition_.wait_for(lock, config_.idleTimeout, 
                [this] { return !jobQueue_.empty() || shutdown_.load(); });
            
            if (shutdown_.load() && jobQueue_.empty()) {
                break;
            }
            
            if (jobQueue_.empty()) {
                // Idle timeout - consider removing this worker if we have more than minimum
                if (activeWorkers_.load() > config_.minThreads) {
                    --activeWorkers_;
                    return; // Exit this worker thread
                }
                continue;
            }
            
            job = std::move(jobQueue_.front());
            jobQueue_.pop();
        }
        
        if (job) {
            updateJobStatus(job->id, JobStatus::RUNNING, workerId);
            
            // Execute the job
            auto result = executeCommand(job->command, workerId);
            result.command = job->command;
            
            // Update job tracker
            updateJobStatus(job->id, result.isSuccess() ? JobStatus::COMPLETED : JobStatus::FAILED, workerId);
            
            // Update statistics
            if (result.isSuccess()) {
                ++totalJobsCompleted_;
            } else {
                ++totalJobsFailed_;
            }
            
            // Set the result
            job->resultPromise.set_value(result);
            
            // Call completion callback if set
            {
                std::lock_guard<std::mutex> lock(callbackMutex_);
                if (completionCallback_) {
                    try {
                        completionCallback_(result);
                    } catch (...) {
                        // Ignore callback exceptions
                    }
                }
            }
        }
    }
    
    --activeWorkers_;
}

JobResult ThreadPool::executeCommand(const std::string& command, size_t workerId) {
    JobResult result;
    result.workerId = workerId;
    result.startTime = std::chrono::system_clock::now();
    
    auto start = std::chrono::high_resolution_clock::now();
    auto [output, exitCode] = runSystemCommand(command);
    auto end = std::chrono::high_resolution_clock::now();
    
    result.endTime = std::chrono::system_clock::now();
    result.executionTime = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    result.exitCode = exitCode;
    
    // Separate stdout and stderr if needed
    // For now, we'll put everything in output
    result.output = output;
    result.error = ""; // Would need separate stderr capture for this
    
    return result;
}

std::pair<std::string, int> ThreadPool::runSystemCommand(const std::string& command) {
    std::array<char, 128> buffer;
    std::string result;
    
    std::unique_ptr<FILE, decltype(&pclose)> pipe(popen(command.c_str(), "r"), pclose);
    
    if (!pipe) {
        return {"Error: Failed to execute command", -1};
    }
    
    while (fgets(buffer.data(), buffer.size(), pipe.get()) != nullptr) {
        result += buffer.data();
    }
    
    int exitCode = pclose(pipe.release());
    return {result, exitCode};
}

void ThreadPool::updateJobStatus(size_t jobId, JobStatus status, size_t workerId) {
    {
        std::lock_guard<std::mutex> lock(trackerMutex_);
        auto it = jobTracker_.find(jobId);
        if (it != jobTracker_.end()) {
            it->second.status = status;
            if (workerId > 0) {
                it->second.workerId = workerId;
            }
            
            auto now = std::chrono::system_clock::now();
            if (status == JobStatus::RUNNING) {
                it->second.startTime = now;
            } else if (status == JobStatus::COMPLETED || status == JobStatus::FAILED) {
                it->second.endTime = now;
            }
        }
    }
    
    // Call status callback if set
    {
        std::lock_guard<std::mutex> lock(callbackMutex_);
        if (statusCallback_) {
            std::lock_guard<std::mutex> trackerLock(trackerMutex_);
            auto it = jobTracker_.find(jobId);
            if (it != jobTracker_.end()) {
                try {
                    statusCallback_(it->second);
                } catch (...) {
                    // Ignore callback exceptions
                }
            }
        }
    }
}

void ThreadPool::addWorkerIfNeeded() {
    size_t currentWorkers = activeWorkers_.load();
    size_t queueSize = GetQueueSize();
    
    // Add worker if queue is building up and we haven't reached max
    if (queueSize > currentWorkers && currentWorkers < config_.maxThreads) {
        workers_.emplace_back(&ThreadPool::workerThreadFunction, this, workers_.size() + 1);
        ++activeWorkers_;
    }
}

void ThreadPool::removeWorkerIfNeeded() {
    // Workers remove themselves when idle - this is handled in workerThreadFunction
}

size_t ThreadPool::GetTotalThreads() const {
    std::lock_guard<std::mutex> lock(queueMutex_);
    return workers_.size();
}

size_t ThreadPool::GetQueueSize() const {
    std::lock_guard<std::mutex> lock(queueMutex_);
    return jobQueue_.size();
}

std::vector<JobInfo> ThreadPool::GetActiveJobs() const {
    std::lock_guard<std::mutex> lock(trackerMutex_);
    std::vector<JobInfo> activeJobs;
    
    for (const auto& [id, info] : jobTracker_) {
        if (info.status == JobStatus::QUEUED || info.status == JobStatus::RUNNING) {
            activeJobs.push_back(info);
        }
    }
    
    return activeJobs;
}

std::optional<JobInfo> ThreadPool::GetJobInfo(size_t jobId) const {
    std::lock_guard<std::mutex> lock(trackerMutex_);
    auto it = jobTracker_.find(jobId);
    if (it != jobTracker_.end()) {
        return it->second;
    }
    return std::nullopt;
}

void ThreadPool::SetCompletionCallback(JobCompletionCallback callback) {
    std::lock_guard<std::mutex> lock(callbackMutex_);
    completionCallback_ = std::move(callback);
}

void ThreadPool::SetStatusCallback(JobStatusCallback callback) {
    std::lock_guard<std::mutex> lock(callbackMutex_);
    statusCallback_ = std::move(callback);
}

void ThreadPool::SetMinThreads(size_t minThreads) {
    config_.minThreads = minThreads;
    // Add workers if needed
    while (activeWorkers_.load() < minThreads) {
        workers_.emplace_back(&ThreadPool::workerThreadFunction, this, workers_.size() + 1);
        ++activeWorkers_;
    }
}

void ThreadPool::SetMaxThreads(size_t maxThreads) {
    config_.maxThreads = maxThreads;
}

void ThreadPool::ResizePool(size_t minThreads, size_t maxThreads) {
    if (minThreads > maxThreads) {
        throw std::invalid_argument("minThreads cannot be greater than maxThreads");
    }
    
    config_.minThreads = minThreads;
    config_.maxThreads = maxThreads;
    
    // Add workers if current count is below minimum
    while (activeWorkers_.load() < minThreads) {
        workers_.emplace_back(&ThreadPool::workerThreadFunction, this, workers_.size() + 1);
        ++activeWorkers_;
    }
}

void ThreadPool::Shutdown(bool waitForCompletion) {
    shutdown_.store(true);
    queueCondition_.notify_all();
    
    if (waitForCompletion) {
        for (auto& worker : workers_) {
            if (worker.joinable()) {
                worker.join();
            }
        }
    } else {
        for (auto& worker : workers_) {
            if (worker.joinable()) {
                worker.detach();
            }
        }
    }
    
    workers_.clear();
}

void ThreadPool::WaitForAllJobs() {
    while (GetQueueSize() > 0 || GetActiveJobs().size() > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

bool ThreadPool::WaitForJob(size_t jobId, std::chrono::milliseconds timeout) {
    auto start = std::chrono::steady_clock::now();
    
    while (std::chrono::steady_clock::now() - start < timeout) {
        auto jobInfo = GetJobInfo(jobId);
        if (!jobInfo || jobInfo->status == JobStatus::COMPLETED || jobInfo->status == JobStatus::FAILED) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    return false;
}

// Utility functions
std::string FormatJobResult(const JobResult& result) {
    std::ostringstream oss;
    oss << "Job: " << result.command << "\n";
    oss << "Worker: " << result.workerId << "\n";
    oss << "Exit Code: " << result.exitCode << "\n";
    oss << "Execution Time: " << result.executionTime.count() << "ms\n";
    if (!result.output.empty()) {
        oss << "Output:\n" << result.output << "\n";
    }
    if (!result.error.empty()) {
        oss << "Error:\n" << result.error << "\n";
    }
    return oss.str();
}

std::string FormatJobInfo(const JobInfo& info) {
    std::ostringstream oss;
    oss << "Job ID: " << info.jobId << "\n";
    oss << "Command: " << info.command << "\n";
    oss << "Status: ";
    
    switch (info.status) {
        case JobStatus::QUEUED: oss << "QUEUED"; break;
        case JobStatus::RUNNING: oss << "RUNNING"; break;
        case JobStatus::COMPLETED: oss << "COMPLETED"; break;
        case JobStatus::FAILED: oss << "FAILED"; break;
    }
    
    oss << "\n";
    if (info.workerId > 0) {
        oss << "Worker: " << info.workerId << "\n";
    }
    
    return oss.str();
}

} // namespace ThreadPoolLib
