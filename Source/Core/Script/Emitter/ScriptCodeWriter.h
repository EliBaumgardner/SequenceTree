#pragma once

#include <vector>

#include "Core/Script/RTScript.h"

/*
    The writer of a compiled script's instructions. It appends each instruction to the script,
    noting the line of text it was written for, and keeps count of how many values the audio
    thread's stack will hold at that point, and of the most it ever holds, so the emitter can
    refuse a function that would not fit. A call takes its arguments off the count and leaves one
    value. A jump is written before its destination is
    known and filled in once the emitter reaches it; a loop gathers its break and continue jumps
    until its exit and its next step are known.

    Emitter owns one for the whole script, writing into the script it compiles, and starts the
    count afresh for each function.
*/

struct LoopFrame
{
    std::vector<int> breakJumps;
    std::vector<int> continueJumps;
};

class CodeWriter
{
public:

    explicit CodeWriter(std::vector<ScriptInstruction>& target)
        : instructions(target) {}

    template <typename Operand = int>
    int emit(ScriptOpcode opcode, Operand operand = 0, int callArguments = 0);

    [[nodiscard]] int here () const;

    void patch         (int jumpIndex, int target);
    void patchLoopFrame(const LoopFrame& frame, int continueTarget, int exitTarget);

    struct StackCount
    {
        int depth     = 0;
        int highWater = 0;
    };

    std::vector<ScriptInstruction>& instructions;

    std::vector<int> lines;

    StackCount stack;

    int line = 1;

private:

    static int stackDelta(ScriptOpcode opcode);
};

template <typename Operand>
int CodeWriter::emit(ScriptOpcode opcode, Operand operand, int callArguments)
{
    const int index          = here();
    const int encodedOperand = static_cast<int>(operand);
    const int stackChange    = stackDelta(opcode) - callArguments;

    instructions.push_back({ opcode, encodedOperand });
    lines.push_back(line);

    stack.depth += stackChange;

    if (stack.depth > stack.highWater) {
        stack.highWater = stack.depth;
    }

    return index;
}
