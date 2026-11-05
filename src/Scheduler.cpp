#include "Scheduler.h"

#include <chrono>

Scheduler::Scheduler(const Config& config)
    : config_(config),
      cores_(config.numCpu),
      rng_(std::random_device{}()),
      barrier_(config.numCpu + 1) {}

Scheduler::~Scheduler() {
    stop();
}

void Scheduler::start() {
    if (clockThread_.joinable()) return;
    for (std::uint32_t i = 0; i < config_.numCpu; ++i) {
        coreThreads_.emplace_back(&Scheduler::coreLoop, this, static_cast<int>(i));
    }
    clockThread_ = std::thread(&Scheduler::clockLoop, this);
}

void Scheduler::stop() {
    if (!clockThread_.joinable()) return;
    stopping_ = true;
    clockThread_.join();
    for (auto& thread : coreThreads_) thread.join();
    coreThreads_.clear();
}

std::shared_ptr<Process> Scheduler::createProcess(const std::string& name) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (byName_.count(name)) return nullptr;
    return createProcessLocked(name);
}

std::shared_ptr<Process> Scheduler::find(const std::string& name) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = byName_.find(name);
    return it == byName_.end() ? nullptr : it->second;
}

void Scheduler::startGenerating() {
    std::lock_guard<std::mutex> lock(mutex_);
    ticksSinceBatch_ = 0;
    generating_ = true;
}

void Scheduler::stopGenerating() {
    generating_ = false;
}

SystemSnapshot Scheduler::snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    SystemSnapshot snap;
    snap.coresTotal = config_.numCpu;
    for (std::size_t i = 0; i < cores_.size(); ++i) {
        const auto& process = cores_[i].process;
        if (!process) continue;
        ++snap.coresUsed;
        const ProcessInfo info = process->info();
        snap.running.push_back({process->name(), process->createdAt(), static_cast<int>(i), info.executed, info.total});
    }
    for (const auto& process : finished_) {
        const ProcessInfo info = process->info();
        snap.finished.push_back({process->name(), info.finishedAt, -1, info.executed, info.total});
    }
    return snap;
}

void Scheduler::clockLoop() {
    using Clock = std::chrono::steady_clock;
    const auto tickLength = std::chrono::milliseconds(config_.tickMs);
    const auto batchInterval = std::chrono::seconds(config_.batchProcessFreq);
    auto nextTick = Clock::now();
    auto lastBatch = Clock::now();
    bool wasGenerating = false;

    while (!stopping_) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            ++tick_;
            const auto now = Clock::now();
            if (generating_) {
                if (!wasGenerating) {
                    lastBatch = now;
                    wasGenerating = true;
                } else if (now - lastBatch >= batchInterval) {
                    lastBatch = now;
                    createProcessLocked(nextGeneratedName());
                }
            } else {
                wasGenerating = false;
            }
            wakeSleepersLocked();
            dispatchLocked();
        }

        barrier_.arriveAndWait();  // release cores to execute this tick
        barrier_.arriveAndWait();  // wait for every core to finish it

        {
            std::lock_guard<std::mutex> lock(mutex_);
            collectLocked();
            // Refill freed cores right away so screen -ls between ticks doesn't
            // report a core as idle while processes wait in the ready queue.
            dispatchLocked();
        }

        if (config_.tickMs > 0) {
            nextTick += tickLength;
            const auto now = Clock::now();
            if (nextTick < now) nextTick = now;  // fell behind; don't try to catch up
            std::this_thread::sleep_until(nextTick);
        }
    }

    coresExit_ = true;
    barrier_.arriveAndWait();
}

void Scheduler::coreLoop(int core) {
    while (true) {
        barrier_.arriveAndWait();
        if (coresExit_) return;
        // cores_[core] is only reassigned by the clock thread while this thread
        // is parked at the barrier, so reading it here is safe without mutex_.
        const auto& process = cores_[core].process;
        if (process) process->runTick(core, tick_, config_.delayPerExec);
        barrier_.arriveAndWait();
    }
}

std::shared_ptr<Process> Scheduler::createProcessLocked(const std::string& name) {
    const std::uint64_t lines = std::uniform_int_distribution<std::uint64_t>(config_.minIns, config_.maxIns)(rng_);
    auto process = std::make_shared<Process>(++lastId_, name, lines, static_cast<std::uint32_t>(rng_()));
    byName_[name] = process;
    ready_.push_back(process);
    return process;
}

std::string Scheduler::nextGeneratedName() {
    std::string name;
    do {
        const std::uint64_t n = ++generatedCount_;
        name = (n < 10 ? "p0" : "p") + std::to_string(n);
    } while (byName_.count(name));
    return name;
}

void Scheduler::wakeSleepersLocked() {
    std::vector<std::shared_ptr<Process>> stillSleeping;
    for (auto& process : sleeping_) {
        if (tick_ >= process->sleepUntil()) {
            process->markReady();
            ready_.push_back(process);
        } else {
            stillSleeping.push_back(process);
        }
    }
    sleeping_.swap(stillSleeping);
}

void Scheduler::dispatchLocked() {
    for (std::size_t i = 0; i < cores_.size() && !ready_.empty(); ++i) {
        CoreSlot& slot = cores_[i];
        if (slot.process) continue;
        slot.process = ready_.front();
        slot.quantumUsed = 0;
        ready_.pop_front();
        slot.process->markDispatched(static_cast<int>(i));
    }
}

void Scheduler::collectLocked() {
    for (CoreSlot& slot : cores_) {
        if (!slot.process) continue;
        ++slot.quantumUsed;
        switch (slot.process->state()) {
            case ProcessState::Finished:
                finished_.push_back(slot.process);
                slot.process.reset();
                break;
            case ProcessState::Sleeping:
                // SLEEP relinquishes the CPU; wakeSleepersLocked requeues it.
                sleeping_.push_back(slot.process);
                slot.process.reset();
                break;
            case ProcessState::Running:
                if (config_.scheduler == SchedulerType::RR && slot.quantumUsed >= config_.quantumCycles) {
                    if (ready_.empty()) {
                        slot.quantumUsed = 0;  // nobody waiting: keep running for another slice
                    } else {
                        slot.process->markReady();
                        ready_.push_back(slot.process);
                        slot.process.reset();
                    }
                }
                break;
            case ProcessState::Ready:
                break;
        }
    }
}
