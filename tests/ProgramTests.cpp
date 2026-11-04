// Checks the program generator and process execution. Built by CMake as program_tests.
#include "Instruction.h"
#include "Process.h"

#include <cstdint>
#include <iostream>
#include <vector>

namespace {

int failures = 0;

void check(bool condition, const std::string& message) {
    if (!condition) {
        ++failures;
        std::cerr << "FAIL: " << message << "\n";
    }
}

// Executed length and max FOR nesting of program[begin, end).
std::uint64_t executedLength(const std::vector<Instruction>& program, std::size_t begin, std::size_t end,
                             int depth, int& maxDepth) {
    std::uint64_t total = 0;
    for (std::size_t i = begin; i < end; ++i) {
        const Instruction& ins = program[i];
        if (ins.op == OpCode::For) {
            maxDepth = std::max(maxDepth, depth + 1);
            total += ins.a.value * executedLength(program, i + 1, i + 1 + ins.bodyLen, depth + 1, maxDepth);
            i += ins.bodyLen;
        } else {
            ++total;
        }
    }
    return total;
}

}  // namespace

int main() {
    for (std::uint32_t seed = 0; seed < 500; ++seed) {
        const std::uint64_t lines = 1 + seed * 7;
        const auto program = generateProgram(lines, seed);
        int maxDepth = 0;
        const std::uint64_t length = executedLength(program, 0, program.size(), 0, maxDepth);
        check(length == lines, "seed " + std::to_string(seed) + ": expected " + std::to_string(lines) +
                                   " lines, got " + std::to_string(length));
        check(maxDepth <= 3, "seed " + std::to_string(seed) + ": FOR nested " + std::to_string(maxDepth) + " deep");
    }

    // A process runs exactly its line count, then finishes. SLEEP pauses it, so
    // wake it the way the scheduler would.
    for (std::uint32_t seed = 0; seed < 50; ++seed) {
        Process process(1, "t", 300 + seed, seed);
        process.markDispatched(0);
        std::uint64_t tick = 0;
        while (process.state() != ProcessState::Finished && tick < 100000) {
            ++tick;
            if (process.state() == ProcessState::Sleeping) {
                if (tick >= process.sleepUntil()) process.markDispatched(0);
                continue;
            }
            process.runTick(0, tick, 0);
        }
        const ProcessInfo info = process.info();
        check(info.state == ProcessState::Finished, "process " + std::to_string(seed) + " did not finish");
        check(info.executed == info.total, "process " + std::to_string(seed) + " executed " +
                                               std::to_string(info.executed) + " of " + std::to_string(info.total));
    }

    // delay-per-exec: every instruction but the last is followed by `delay` busy-wait ticks on the CPU.
    {
        Process process(2, "d", 50, 7);
        process.markDispatched(0);
        std::uint64_t tick = 0, runningTicks = 0;
        while (process.state() != ProcessState::Finished && tick < 100000) {
            ++tick;
            if (process.state() == ProcessState::Sleeping) {
                if (tick >= process.sleepUntil()) process.markDispatched(0);
                continue;
            }
            process.runTick(0, tick, 3);
            ++runningTicks;
        }
        check(runningTicks == 50 * 4 - 3, "delay-per-exec 3: 50 lines took " + std::to_string(runningTicks) + " ticks");
    }

    if (failures == 0) std::cout << "All program tests passed.\n";
    return failures == 0 ? 0 : 1;
}
