#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

/*
    A compiled traversal script, in the form the audio thread runs. The compiler turns the user's
    script into a list of simple instructions for a small stack machine, with the entry point of
    each function and the starting values of the script's variables and constants. The script
    defines one function that plays and one that chooses the next node. Fixed caps on stack depth,
    variables, call depth, instructions per call and lines printed per call mean a script can never
    hang playback or flood the console. The header also names the kinds of fault that stop a run,
    the fault a run reports with the instructions that were running, and the kinds of piece a print
    sends.

    The compiler's last phase writes it, AudioSnapshotPublisher publishes it and ScriptRun executes
    it. It holds only numbers and lists, so it may cross to the audio thread, as the graph snapshot
    does. Beside them it keeps the script's debug table - its quoted text, the line each instruction
    came from and the name of each function - which only the message thread reads, to turn a
    print's text number or a fault's instruction back into words and lines.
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

    PrintString,
    PrintInt,
    PrintReal,
    PrintBool,
    PrintNode,
    PrintFlush,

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

enum class ScriptFaultKind
{
    None,
    StepBudgetExceeded,
    StackOverflow,
    StackUnderflow,
    CallDepthExceeded,
    InvalidFunction,
    InvalidIndex,
    InvalidInstruction
};

enum class ScriptPrintKind
{
    Text,
    Int,
    Real,
    Bool,
    Node,
    LineEnd,
    Throttled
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
    struct DebugInfo
    {
        std::vector<std::string> stringLiterals;
        std::vector<std::string> functionNames;
        std::vector<int>         instructionLines;
        std::vector<int>         functionEntries;
    };

    static constexpr int maxLocals         = 32;
    static constexpr int maxStack          = 64;
    static constexpr int maxMembers        = 32;
    static constexpr int maxCallDepth      = 8;
    static constexpr int defaultStepBudget = 8192;
    static constexpr int maxPrintsPerCall  = 16;

    std::vector<ScriptInstruction> instructions;
    std::vector<ScriptFunction>    functions;
    std::vector<double>            memberDefaults;
    std::vector<double>            globalDefaults;
    std::vector<double>            constants;

    std::shared_ptr<const DebugInfo> debugInfo;

    int mainFunction       = -1;
    int advanceFunction    = -1;
    int memberInitFunction = -1;
    int globalInitFunction = -1;

    int stepBudget = defaultStepBudget;

    std::uint64_t generation = 0;

    [[nodiscard]] bool isEmpty() const { return instructions.empty(); }
};

struct ScriptFault
{
    ScriptFaultKind kind = ScriptFaultKind::None;

    std::uint64_t scriptGeneration = 0;

    std::array<int, RTScript::maxCallDepth> callStack {};

    int callDepth = 0;
    int nodeId    = -1;
};
