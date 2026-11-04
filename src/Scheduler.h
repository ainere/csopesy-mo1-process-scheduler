#pragma once

#include "Config.h"
#include "Process.h"
#include "Utils.h"

#include <atomic>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

struct ProcessRow {
    std::string name;
    std::time_t timestamp;
    int core;
    std::uint64_t executed;
    std::uint64_t total;
};

struct SystemSnapshot {
    std::uint32_t coresTotal = 0;
    std::uint32_t coresUsed = 0;
    std::vector<ProcessRow> running;
    std::vector<ProcessRow> finished;
};

// Real-time CPU scheduler. A clock thread advances the global CPU tick and makes
// scheduling decisions; each core is its own thread that executes one tick of its
// assigned process per cycle. A barrier keeps everyone on the same tick:
//
//   clock: tick++, generate, wake sleepers, dispatch | cores execute | collect
class Scheduler {
public:
    explicit Scheduler(const Config& config);
    ~Scheduler();

    Scheduler(const Scheduler&) = delete;
    Scheduler& operator=(const Scheduler&) = delete;

    void start();
    void stop();

    // Creates a process and queues it. Returns nullptr if the name is taken.
    std::shared_ptr<Process> createProcess(const std::string& name);
    std::shared_ptr<Process> find(const std::string& name) const;

    void startGenerating();
    void stopGenerating();
    bool generating() const { return generating_; }

    std::uint64_t ticks() const { return tick_; }
    SystemSnapshot snapshot() const;

private:
    struct CoreSlot {
        std::shared_ptr<Process> process;
        std::uint64_t quantumUsed = 0;
    };

    void clockLoop();
    void coreLoop(int core);

    std::shared_ptr<Process> createProcessLocked(const std::string& name);
    std::string nextGeneratedName();
    void wakeSleepersLocked();
    void dispatchLocked();
    void collectLocked();

    const Config config_;

    mutable std::mutex mutex_;  // guards everything below except the atomics
    std::vector<CoreSlot> cores_;
    std::deque<std::shared_ptr<Process>> ready_;
    std::vector<std::shared_ptr<Process>> sleeping_;
    std::vector<std::shared_ptr<Process>> finished_;
    std::unordered_map<std::string, std::shared_ptr<Process>> byName_;
    std::mt19937 rng_;
    int lastId_ = 0;
    std::uint64_t generatedCount_ = 0;
    std::uint64_t ticksSinceBatch_ = 0;

    std::atomic<std::uint64_t> tick_{0};
    std::atomic<bool> generating_{false};
    std::atomic<bool> stopping_{false};
    std::atomic<bool> coresExit_{false};

    CyclicBarrier barrier_;
    std::thread clockThread_;
    std::vector<std::thread> coreThreads_;
};
