#include "Process.h"

#include "Utils.h"

#include <algorithm>
#include <limits>

namespace {

constexpr std::int64_t kUint16Max = std::numeric_limits<std::uint16_t>::max();

std::uint16_t clampUint16(std::int64_t value) {
    return static_cast<std::uint16_t>(std::clamp<std::int64_t>(value, 0, kUint16Max));
}

}  // namespace

Process::Process(int id, std::string name, std::uint64_t totalLines, std::uint32_t seed)
    : id_(id), name_(std::move(name)), createdAt_(std::time(nullptr)), totalLines_(totalLines), seed_(seed) {}

ProcessInfo Process::info() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return {state_, core_, executed_, totalLines_, finishedAt_};
}

std::vector<std::string> Process::logs() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return logs_;
}

ProcessState Process::state() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return state_;
}

std::uint64_t Process::sleepUntil() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return sleepUntil_;
}

void Process::markDispatched(int core) {
    std::lock_guard<std::mutex> lock(mutex_);
    state_ = ProcessState::Running;
    core_ = core;
}

void Process::markReady() {
    std::lock_guard<std::mutex> lock(mutex_);
    state_ = ProcessState::Ready;
    core_ = -1;
}

void Process::runTick(int core, std::uint64_t tick, std::uint64_t delayPerExec) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ != ProcessState::Running) return;
    if (!loaded_) load();

    // Busy-wait: the process keeps the core but does no work this tick.
    if (delayLeft_ > 0) {
        --delayLeft_;
        return;
    }

    executeNext(core, tick);
    if (state_ != ProcessState::Finished) delayLeft_ = delayPerExec;
}

void Process::load() {
    program_ = generateProgram(totalLines_, seed_);
    frames_.push_back({0, static_cast<std::uint32_t>(program_.size()), 0, 1});
    loaded_ = true;
}

void Process::executeNext(int core, std::uint64_t tick) {
    while (!frames_.empty()) {
        Frame& frame = frames_.back();
        if (frame.pc >= frame.end) {
            if (--frame.repeatsLeft > 0) {
                frame.pc = frame.begin;
            } else {
                frames_.pop_back();
            }
            continue;
        }

        const Instruction& ins = program_[frame.pc];
        if (ins.op == OpCode::For) {
            const std::uint32_t bodyBegin = frame.pc + 1;
            const std::uint32_t bodyEnd = bodyBegin + ins.bodyLen;
            frame.pc = bodyEnd;
            frames_.push_back({bodyBegin, bodyEnd, bodyBegin, ins.a.value});
            continue;
        }

        ++frame.pc;
        execute(ins, core, tick);
        if (++executed_ >= totalLines_) finish();
        return;
    }
    finish();
}

void Process::execute(const Instruction& ins, int core, std::uint64_t tick) {
    switch (ins.op) {
        case OpCode::Print: {
            const std::string message = ins.a.var == kNoVar
                                            ? "Hello world from " + name_ + "!"
                                            : "Value from: " + std::to_string(read(ins.a));
            logs_.push_back("(" + formatTimestamp(std::time(nullptr)) + ") Core:" + std::to_string(core) +
                            " \"" + message + "\"");
            break;
        }
        case OpCode::Declare:
            vars_[ins.dst] = ins.a.value;
            break;
        case OpCode::Add:
            vars_[ins.dst] = clampUint16(static_cast<std::int64_t>(read(ins.a)) + read(ins.b));
            break;
        case OpCode::Subtract:
            vars_[ins.dst] = clampUint16(static_cast<std::int64_t>(read(ins.a)) - read(ins.b));
            break;
        case OpCode::Sleep:
            state_ = ProcessState::Sleeping;
            sleepUntil_ = tick + ins.a.value;
            break;
        case OpCode::For:
            break;  // handled by executeNext
    }
}

std::uint16_t Process::read(const Operand& op) const {
    return op.var == kNoVar ? op.value : vars_[op.var];
}

void Process::finish() {
    state_ = ProcessState::Finished;
    finishedAt_ = std::time(nullptr);
    program_.clear();
    program_.shrink_to_fit();
    frames_.clear();
    frames_.shrink_to_fit();
}
