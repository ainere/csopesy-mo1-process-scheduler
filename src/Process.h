#pragma once

#include "Instruction.h"

#include <array>
#include <cstdint>
#include <ctime>
#include <mutex>
#include <string>
#include <vector>

enum class ProcessState { Ready, Running, Sleeping, Finished };

struct ProcessInfo {
    ProcessState state;
    int core;
    std::uint64_t executed;
    std::uint64_t total;
    std::time_t finishedAt;
};

// A dummy process. Its program is generated lazily from `seed` the first time it
// gets CPU time, so thousands of queued processes cost almost no memory.
class Process {
public:
    Process(int id, std::string name, std::uint64_t totalLines, std::uint32_t seed);

    int id() const { return id_; }
    const std::string& name() const { return name_; }
    std::time_t createdAt() const { return createdAt_; }

    ProcessInfo info() const;
    std::vector<std::string> logs() const;
    ProcessState state() const;
    std::uint64_t sleepUntil() const;

    // Scheduler bookkeeping, called with the scheduler lock held.
    void markDispatched(int core);
    void markReady();

    // Spends one CPU tick on `core`. Called only from that core's thread.
    void runTick(int core, std::uint64_t tick, std::uint64_t delayPerExec);

private:
    // One level of the FOR nesting being executed: entries [begin, end) of program_.
    struct Frame {
        std::uint32_t begin;
        std::uint32_t end;
        std::uint32_t pc;
        std::uint32_t repeatsLeft;
    };

    void load();
    void executeNext(int core, std::uint64_t tick);
    void execute(const Instruction& ins, int core, std::uint64_t tick);
    std::uint16_t read(const Operand& op) const;
    void finish();

    const int id_;
    const std::string name_;
    const std::time_t createdAt_;
    const std::uint64_t totalLines_;
    const std::uint32_t seed_;

    mutable std::mutex mutex_;
    ProcessState state_ = ProcessState::Ready;
    int core_ = -1;
    std::uint64_t executed_ = 0;
    std::uint64_t delayLeft_ = 0;
    std::uint64_t sleepUntil_ = 0;
    std::time_t finishedAt_ = 0;
    std::array<std::uint16_t, kVarCount> vars_{};
    std::vector<std::string> logs_;
    std::vector<Instruction> program_;
    std::vector<Frame> frames_;
    bool loaded_ = false;
};
