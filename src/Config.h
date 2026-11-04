#pragma once

#include <cstdint>
#include <string>
#include <vector>

enum class SchedulerType { FCFS, RR };

// Parameters read from config.txt by the "initialize" command. Defaults match
// the sample config from the specification.
struct Config {
    std::uint32_t numCpu = 4;
    SchedulerType scheduler = SchedulerType::RR;
    std::uint64_t quantumCycles = 5;
    std::uint64_t batchProcessFreq = 1;
    std::uint64_t minIns = 1000;
    std::uint64_t maxIns = 2000;
    std::uint64_t delayPerExec = 0;
    // Not part of the spec: real time (ms) one CPU tick lasts, so the emulator
    // runs at a watchable pace. 0 runs ticks as fast as the machine allows.
    std::uint64_t tickMs = 10;
};

// Reads a space-separated "key value" file. Returns false and sets `error` if the
// file is missing or a value is out of range. Unknown keys go to `warnings`.
bool loadConfig(const std::string& path, Config& out, std::string& error,
                std::vector<std::string>& warnings);

std::string toString(SchedulerType type);
