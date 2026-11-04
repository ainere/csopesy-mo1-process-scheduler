#pragma once

#include "Config.h"
#include "Scheduler.h"

#include <memory>
#include <string>
#include <vector>

// The main menu and "screen" sessions. Reads commands line by line from stdin.
class Console {
public:
    Console(std::string exeDir, bool useColor);

    void run();

private:
    // Returns false when the console should terminate.
    bool handleMainCommand(const std::vector<std::string>& args);

    void initialize();
    void screenCommand(const std::vector<std::string>& args);
    void attach(const std::shared_ptr<Process>& process);
    void reportUtil();

    void printHeader() const;
    void printHelp() const;
    void printProcessSmi(const Process& process) const;
    std::string utilizationReport() const;
    void clearScreen() const;
    std::string color(const std::string& text, const char* code) const;

    const std::string exeDir_;
    const bool useColor_;
    Config config_;
    std::unique_ptr<Scheduler> scheduler_;
};
