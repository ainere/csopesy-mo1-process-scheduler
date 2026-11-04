#include "Config.h"

#include <algorithm>
#include <cctype>
#include <fstream>

namespace {

constexpr std::uint64_t kMaxValue = 4294967296ULL;  // 2^32

std::string stripQuotes(std::string value) {
    if (value.size() >= 2 && (value.front() == '"' || value.front() == '\'') && value.back() == value.front()) {
        value = value.substr(1, value.size() - 2);
    }
    return value;
}

std::string toLower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

bool parseRange(const std::string& key, const std::string& raw, std::uint64_t min, std::uint64_t max,
                std::uint64_t& out, std::string& error) {
    const std::string value = stripQuotes(raw);
    if (value.empty() || !std::all_of(value.begin(), value.end(), [](unsigned char c) { return std::isdigit(c); })) {
        error = "Invalid value for " + key + ": '" + raw + "' (expected a whole number).";
        return false;
    }
    std::uint64_t parsed = 0;
    for (char c : value) {
        parsed = parsed * 10 + static_cast<std::uint64_t>(c - '0');
        if (parsed > max) break;
    }
    if (parsed < min || parsed > max) {
        error = key + " must be in [" + std::to_string(min) + ", " + std::to_string(max) + "], got " + value + ".";
        return false;
    }
    out = parsed;
    return true;
}

}  // namespace

std::string toString(SchedulerType type) {
    return type == SchedulerType::RR ? "rr" : "fcfs";
}

bool loadConfig(const std::string& path, Config& out, std::string& error, std::vector<std::string>& warnings) {
    std::ifstream file(path);
    if (!file) {
        error = "Could not open " + path + ".";
        return false;
    }

    Config config;
    std::string key;
    std::string value;
    while (file >> key) {
        if (!(file >> value)) {
            error = "Missing value for " + key + ".";
            return false;
        }
        key = toLower(key);
        std::uint64_t number = 0;
        if (key == "num-cpu") {
            if (!parseRange(key, value, 1, 128, number, error)) return false;
            config.numCpu = static_cast<std::uint32_t>(number);
        } else if (key == "scheduler") {
            const std::string name = toLower(stripQuotes(value));
            if (name == "fcfs") {
                config.scheduler = SchedulerType::FCFS;
            } else if (name == "rr") {
                config.scheduler = SchedulerType::RR;
            } else {
                error = "scheduler must be \"fcfs\" or \"rr\", got " + value + ".";
                return false;
            }
        } else if (key == "quantum-cycles") {
            if (!parseRange(key, value, 1, kMaxValue, config.quantumCycles, error)) return false;
        } else if (key == "batch-process-freq") {
            if (!parseRange(key, value, 1, kMaxValue, config.batchProcessFreq, error)) return false;
        } else if (key == "min-ins") {
            if (!parseRange(key, value, 1, kMaxValue, config.minIns, error)) return false;
        } else if (key == "max-ins") {
            if (!parseRange(key, value, 1, kMaxValue, config.maxIns, error)) return false;
        } else if (key == "delay-per-exec" || key == "delays-per-exec") {
            if (!parseRange(key, value, 0, kMaxValue, config.delayPerExec, error)) return false;
        } else if (key == "tick-ms") {
            if (!parseRange(key, value, 0, 60000, config.tickMs, error)) return false;
        } else {
            warnings.push_back("Ignoring unknown config key '" + key + "'.");
        }
    }

    if (config.minIns > config.maxIns) {
        error = "min-ins (" + std::to_string(config.minIns) + ") cannot exceed max-ins (" +
                std::to_string(config.maxIns) + ").";
        return false;
    }

    out = config;
    return true;
}
