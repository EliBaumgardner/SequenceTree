#pragma once

#include <cstdint>
#include <vector>

/*
    A compiled traversal script, in the form the audio thread runs. The compiler turns the user's
    script into a list of simple instructions for a small stack machine, with the entry point of
    each function and the starting values of the script's variables and constants. The script
    defines one function that plays and one that chooses the next node. Fixed caps on stack depth,
    variables, call depth and instructions per call mean a script can never hang playback.

    The compiler's last phase writes it, AudioSnapshotPublisher publishes it and ScriptRun executes
    it. It holds only numbers and lists, so it may cross to the audio thread, as the graph snapshot
    does.
*/

enum class ScriptOpcode
{
    Halt,

    PushInt,
    PushReal,
    PushLocal,
    PushMember,
    PushGlobal,
    PushContext,
    PushNodeField,
    StoreLocal,
    StoreMember,
    StoreGlobal,
    StoreNodeField,
    Pop,

    ChildAt,

    Add,
    Subtract,
    Multiply,
    Divide,
    Modulo,
    Negate,
    Convert,

    Equal,
    NotEqual,
    Less,
    LessOrEqual,
    Greater,
    GreaterOrEqual,

    LogicalNot,

    Jump,
    JumpIfFalse,
    JumpIfTrue,

    Call,
    Advance,
    PlayNote,

    CoreRandom,

    Return
};

enum class ScriptNumber
{
    Int,
    Float,
    Double,
    Bool
};

enum class ScriptContextValue
{
    Current,
    TraversalId,
    TraversalRandom,
    TraversalInstance
};

enum class ScriptField
{
    Id,
    Pitch,
    Velocity,
    Duration,

    Count,
    SwitchCount,
    TriggerCount,
    SubLoopCount,

    CountLimit,
    TriggerLimit,
    SwitchLimit,
    SubLoopLimit,

    Repeat,
    Probability,
    ChildCount,
    LastChild,
    Parent,
    Eligible,
    TraversalId
};

struct ScriptInstruction
{
    ScriptOpcode opcode  = ScriptOpcode::Halt;
    int          operand = 0;

    ScriptInstruction() = default;

    ScriptInstruction(ScriptOpcode instructionOpcode)
        : opcode(instructionOpcode) {}

    ScriptInstruction(ScriptOpcode instructionOpcode, int instructionOperand)
        : opcode (instructionOpcode),
          operand(instructionOperand) {}
};

struct ScriptFunction
{
    int entry          = 0;
    int parameterCount = 0;
    int localCount     = 0;
};

struct RTScript
{
    static constexpr int maxLocals         = 32;
    static constexpr int maxStack          = 64;
    static constexpr int maxMembers        = 32;
    static constexpr int maxCallDepth      = 8;
    static constexpr int defaultStepBudget = 8192;

    std::vector<ScriptInstruction> instructions;
    std::vector<ScriptFunction>    functions;
    std::vector<double>            memberDefaults;
    std::vector<double>            globalDefaults;
    std::vector<double>            constants;

    int mainFunction       = -1;
    int advanceFunction    = -1;
    int memberInitFunction = -1;
    int globalInitFunction = -1;

    int stepBudget = defaultStepBudget;

    std::uint64_t generation = 0;

    [[nodiscard]] bool isEmpty() const { return instructions.empty(); }
};
