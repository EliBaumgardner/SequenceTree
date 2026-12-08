#include "ScriptCodeWriter.h"

#include <cstddef>

int CodeWriter::here() const { return static_cast<int>(instructions.size()); }

void CodeWriter::patch(int jumpIndex, int target)
{
    instructions[static_cast<std::size_t>(jumpIndex)].operand = target;
}

void CodeWriter::patchLoopFrame(const LoopFrame& frame, int continueTarget, int exitTarget)
{
    for (const int jumpIndex : frame.continueJumps) {
        patch(jumpIndex, continueTarget);
    }

    for (const int jumpIndex : frame.breakJumps) {
        patch(jumpIndex, exitTarget);
    }
}

int CodeWriter::stackDelta(ScriptOpcode opcode)
{
    switch (opcode) {
        case ScriptOpcode::PushInt:
        case ScriptOpcode::PushReal:
        case ScriptOpcode::PushLocal:
        case ScriptOpcode::PushMember:
        case ScriptOpcode::PushGlobal:
        case ScriptOpcode::PushContext:
        case ScriptOpcode::Call:
        case ScriptOpcode::Advance:
        case ScriptOpcode::PlayNote:
        case ScriptOpcode::CoreRandom:
            return 1;

        case ScriptOpcode::Halt:
        case ScriptOpcode::PushNodeField:
        case ScriptOpcode::Negate:
        case ScriptOpcode::Convert:
        case ScriptOpcode::LogicalNot:
        case ScriptOpcode::Jump:
        case ScriptOpcode::PrintString:
        case ScriptOpcode::PrintFlush:
            return 0;

        case ScriptOpcode::StoreNodeField:
            return -2;

        default:
            return -1;
    }
}
