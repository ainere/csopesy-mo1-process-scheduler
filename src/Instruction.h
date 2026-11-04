#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

enum class OpCode : std::uint8_t { Print, Declare, Add, Subtract, Sleep, For };

constexpr std::uint8_t kNoVar = 0xFF;
constexpr std::size_t kVarCount = 8;

// Either a uint16 literal or a reference to one of the process's variables.
struct Operand {
    std::uint16_t value = 0;
    std::uint8_t var = kNoVar;
};

// One instruction in a process's program. Programs are stored flat in preorder:
// a FOR is followed directly by the `bodyLen` entries that make up its body.
//
//   PRINT      a.var == kNoVar prints "Hello world from <name>!", else a's value
//   DECLARE    vars[dst] = a.value
//   ADD        vars[dst] = a + b  (clamped to uint16)
//   SUBTRACT   vars[dst] = a - b  (clamped to uint16)
//   SLEEP      a.value = ticks to sleep
//   FOR        a.value = repeats
struct Instruction {
    OpCode op = OpCode::Print;
    std::uint8_t dst = kNoVar;
    Operand a;
    Operand b;
    std::uint32_t bodyLen = 0;
};

// Generates a random program whose executed length (FOR bodies counted once per
// repeat) is exactly `lines`. FOR loops are nested at most three deep.
std::vector<Instruction> generateProgram(std::uint64_t lines, std::uint32_t seed);
