#pragma once

#include <array>
#include <span>

#include "Core/Script/RTScript.h"
#include "TraversalRule.h"

/*
    The interpreter that runs a compiled traversal script on the audio thread, for one traversal. A
    call runs one of the script's functions, which can read and change the traversal's counts and
    variables, and returns what the script decided - where the walk goes and what it plays - in
    place of the built-in rule's choice. A call stops after a fixed number of instructions, so an
    endless loop cannot hang playback, and uses only memory set aside in advance. The instructions
    every call runs are counted where its memory is kept, so playback can tell how much script
    work a block has done. A run can also be a trial whose changes are thrown away, so playback
    can ask where a walk would go without moving it. What a script prints goes to the host one
    piece at a time, up to a fixed number of lines per run, and a run that faults tells the host
    why and which instructions were running, from the faulting one out through each caller; a
    trial does neither.

    TraversalLogic gathers what the script may see into a run, and TraversalStepper is what the
    script calls to step the walk or play a note. A script's variables belong either to one
    traversal or to every traversal in a pool.
*/

enum class ScriptWrites { Commit, Trial };

struct ScriptNote
{
    enum class Kind { Default, Played, Silent };

    Kind kind = Kind::Default;

    int nodeId   = -1;
    int pitch    = 0;
    int duration = 0;
    int velocity = 0;
};

struct ScriptConsoleEvent
{
    ScriptPrintKind kind = ScriptPrintKind::LineEnd;

    std::uint64_t scriptGeneration = 0;

    int intValue = 0;
    int nodeId   = -1;

    double realValue = 0.0;
};


class ScriptHost
{
public:

    virtual ~ScriptHost() = default;

    virtual int  advance     (int steps)                       noexcept [[clang::nonblocking]] = 0;
    virtual int  noteDuration(int nodeId)                      noexcept [[clang::nonblocking]] = 0;
    virtual void playNote    (const ScriptNote& note)          noexcept [[clang::nonblocking]] = 0;
    virtual void logConsole  (const ScriptConsoleEvent& event) noexcept [[clang::nonblocking]] = 0;
    virtual void reportFault (const ScriptFault& fault)        noexcept [[clang::nonblocking]] = 0;
};

using ScriptMembers = std::array<double, RTScript::maxMembers>;

struct ScriptGlobals
{
    ScriptMembers values {};

    std::uint64_t generation = 0;
};

struct ScriptRunStack;

struct ScriptRunContext
{
    const RTScript& script;
    const GraphSnapshot::NodeMap&  nodes;

    NodeStateTable& nodeState;
    ScriptMembers&  members;

    TraversalInfo::Key traversalKey;

    int randomValue   = 0;
    int currentNodeId = -1;

    NodeStateSlot  countSlot  = NodeStateSlot::Count;
    ChildPredicate isEligible = nullptr;

    ScriptWrites writes = ScriptWrites::Commit;

    ScriptHost*     host    = nullptr;
    ScriptGlobals*  globals = nullptr;
    ScriptRunStack* runs    = nullptr;
};

class ScriptRun
{
public:

    explicit ScriptRun(const ScriptRunContext& runContext) noexcept [[clang::nonblocking]];
    ~ScriptRun ()                                          noexcept [[clang::nonblocking]];

    int call(int functionIndex, std::span<const int> arguments) noexcept [[clang::nonblocking]];

    ScriptRun           (const ScriptRun&) = delete;
    ScriptRun& operator=(const ScriptRun&) = delete;

    struct Memory;

private:

    enum class Progress;

    [[nodiscard]] bool enterFunction(int functionIndex, int returnAddress, int& programCounter);

    int runUntilReturn(int& programCounter) noexcept;

    void reportFault(int programCounter);

    Progress execute          (const ScriptInstruction& instruction, int& programCounter, int& result);
    Progress popValue         (const ScriptInstruction& instruction, int& programCounter, int& result);
    Progress returnFromFrame  (int& result, const double value, int& programCounter);
    Progress pushValue        (const ScriptInstruction& instruction);
    Progress executeNodeOpcode(const ScriptInstruction& instruction);
    Progress executePrint     (const ScriptInstruction& instruction);
    Progress executeArithmetic(const ScriptInstruction& instruction);
    Progress drawRandom       ();

    [[nodiscard]] int readField  (ScriptField field, int nodeId);
    [[nodiscard]] int noteValue  (ScriptField field, const GraphSnapshot::Node& node) const;
    [[nodiscard]] int readContext(ScriptContextValue value) const;
    [[nodiscard]] int readState  (NodeStateSlot slot, int nodeId) const;
    [[nodiscard]] int childAt    (int parentId, int childIndex) const;

    void writeField(ScriptField field,  int nodeId, int value);
    void writeState(NodeStateSlot slot, int nodeId, int value);

    static double convert       (ScriptNumber number, double value);
    static double calculate     (const ScriptInstruction& instruction, double left, double right);
    static double realArithmetic(ScriptOpcode opcode, double left, double right);
    static int    arithmetic    (ScriptOpcode opcode, int left, int right);
    static int    operandsNeeded(ScriptOpcode opcode);

    enum class Progress { Running, Returned, Faulted };

    struct Frame
    {
        int returnAddress = -1;
        int localBase     = 0;
        int stackBase     = 0;
    };

    struct TrialWrite
    {
        NodeStateSlot slot = NodeStateSlot::Count;

        int nodeId = -1;
        int value  = 0;
    };

    struct Trial
    {
        static constexpr int writeCapacity = 64;

        ScriptMembers members {};
        ScriptMembers globals {};

        std::array<TrialWrite, writeCapacity> writes {};

        int writeCount = 0;

        bool overflowed = false;
    };

    static constexpr int stackCapacity         = RTScript::maxStack * RTScript::maxCallDepth;
    static constexpr int localCapacity         = RTScript::maxLocals * RTScript::maxCallDepth;

    static constexpr int playNoteArgumentCount = 4;
    static constexpr int randomDiscardedBits   = 8;
    static constexpr int xorshiftFirstShift    = 13;
    static constexpr int xorshiftSecondShift   = 17;
    static constexpr int xorshiftThirdShift    = 5;

    static constexpr unsigned int randomSeedMultiplier = 2654435761u;
    static constexpr unsigned int randomSeedOffset     = 2463534242u;

    ScriptRunContext context;

    Memory*        memory       = nullptr;
    ScriptMembers* memberValues = nullptr;
    ScriptMembers* globalValues = nullptr;

    ScriptFaultKind faultKind = ScriptFaultKind::None;

    int stackTop   = 0;
    int frameCount = 0;
    int printCount = 0;

    unsigned int randomState = 1;
};

struct ScriptRun::Memory
{
    std::array<double, stackCapacity>         stack {};
    std::array<double, localCapacity>         locals {};
    std::array<Frame, RTScript::maxCallDepth> frames {};

    Trial trial;
};

struct ScriptRunStack
{
    static constexpr int slotCount = 2;

    std::array<ScriptRun::Memory, slotCount> slots {};

    int depth = 0;

    std::int64_t stepsTaken = 0;
};
