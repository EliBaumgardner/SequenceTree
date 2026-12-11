#include "ScriptRun.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

ScriptRun::ScriptRun(const ScriptRunContext& runContext) noexcept [[clang::nonblocking]]
    : context(runContext)
{
    if (context.runs == nullptr || context.runs->depth >= ScriptRunStack::slotCount) {
        return;
    }

    memory        = &context.runs->slots[static_cast<std::size_t>(context.runs->depth++)];
    memory->trial = {};
    memberValues  = &context.members;
    globalValues  = &memory->trial.globals;
    randomState   = (static_cast<unsigned int>(context.randomValue) * randomSeedMultiplier ^ randomSeedOffset) | 1u;

    if (context.globals != nullptr) {
        memory->trial.globals = context.globals->values;
        globalValues          = &context.globals->values;
    }

    if (context.writes == ScriptWrites::Trial) {
        memory->trial.members = context.members;
        memberValues          = &memory->trial.members;
        globalValues          = &memory->trial.globals;
    }
}

ScriptRun::~ScriptRun() noexcept [[clang::nonblocking]]
{
    if (memory != nullptr) {
        --context.runs->depth;
    }
}

int ScriptRun::call(int functionIndex, std::span<const int> arguments) noexcept [[clang::nonblocking]]
{
    const int argumentCount = static_cast<int>(arguments.size());

    int programCounter = 0;

    if (memory == nullptr || argumentCount > RTScript::maxStack) {
        return -1;
    }

    for (const int argument : arguments) {
        memory->stack[static_cast<std::size_t>(stackTop++)] = argument;
    }

    if (!enterFunction(functionIndex, -1, programCounter)) {
        return -1;
    }

    return runUntilReturn(programCounter);
}

bool ScriptRun::enterFunction(int functionIndex, int returnAddress, int& programCounter)
{
    const int functionCount = static_cast<int>(context.script.functions.size());
    const int localBase     = frameCount * RTScript::maxLocals;

    if (functionIndex < 0 || functionIndex >= functionCount) {
        faultKind = ScriptFaultKind::InvalidFunction;

        return false;
    }

    if (frameCount >= RTScript::maxCallDepth) {
        faultKind = ScriptFaultKind::CallDepthExceeded;

        return false;
    }

    const ScriptFunction& function = context.script.functions[static_cast<std::size_t>(functionIndex)];

    if (stackTop < function.parameterCount || function.parameterCount > RTScript::maxLocals) {
        faultKind = ScriptFaultKind::StackUnderflow;

        return false;
    }

    for (int slot = 0; slot < RTScript::maxLocals; ++slot) {
        memory->locals[static_cast<std::size_t>(localBase + slot)] = 0;
    }

    stackTop -= function.parameterCount;

    for (int parameter = 0; parameter < function.parameterCount; ++parameter) {
        const std::size_t localSlot = static_cast<std::size_t>(localBase + parameter);
        const std::size_t stackSlot = static_cast<std::size_t>(stackTop + parameter);

        memory->locals[localSlot] = memory->stack[stackSlot];
    }

    memory->frames[static_cast<std::size_t>(frameCount++)] = { returnAddress, localBase, stackTop };
    programCounter = function.entry;

    return true;
}

int ScriptRun::runUntilReturn(int& programCounter) noexcept
{
    const int instructionCount = static_cast<int>(context.script.instructions.size());

    int stepsRemaining = context.script.stepBudget;
    int result         = -1;
    int returned       = -1;

    while (programCounter >= 0 && programCounter < instructionCount) {
        const int instructionIndex = programCounter;

        const ScriptInstruction instruction = context.script.instructions[static_cast<std::size_t>(instructionIndex)];

        if (--stepsRemaining < 0) {
            faultKind = ScriptFaultKind::StepBudgetExceeded;

            reportFault(instructionIndex);

            break;
        }

        ++programCounter;

        const Progress progress = execute(instruction, programCounter, result);

        if (progress == Progress::Returned) {
            returned = result;

            break;
        }

        if (progress == Progress::Faulted || memory->trial.overflowed) {
            reportFault(instructionIndex);

            break;
        }
    }

    context.runs->stepsTaken += context.script.stepBudget - stepsRemaining;

    return returned;
}

void ScriptRun::reportFault(int programCounter)
{
    ScriptFault fault { faultKind, context.script.generation, {}, 1, context.currentNodeId };

    if (context.writes == ScriptWrites::Trial || context.host == nullptr || faultKind == ScriptFaultKind::None) {
        return;
    }

    fault.callStack[0] = programCounter;

    for (int frame = frameCount - 1; frame > 0 && fault.callDepth < RTScript::maxCallDepth; --frame) {
        const int returnAddress = memory->frames[static_cast<std::size_t>(frame)].returnAddress;
        const int callerIndex   = returnAddress - 1;

        fault.callStack[static_cast<std::size_t>(fault.callDepth++)] = callerIndex;
    }

    context.host->reportFault(fault);
}

ScriptRun::Progress ScriptRun::execute(const ScriptInstruction& instruction, int& programCounter, int& result)
{
    switch (instruction.opcode) {
        case ScriptOpcode::PushInt:
        case ScriptOpcode::PushReal:
        case ScriptOpcode::PushLocal:
        case ScriptOpcode::PushMember:
        case ScriptOpcode::PushGlobal:
        case ScriptOpcode::PushContext:
            return pushValue(instruction);

        case ScriptOpcode::StoreLocal:
        case ScriptOpcode::StoreMember:
        case ScriptOpcode::StoreGlobal:
        case ScriptOpcode::Pop:
        case ScriptOpcode::JumpIfFalse:
        case ScriptOpcode::JumpIfTrue:
        case ScriptOpcode::Return:
            return popValue(instruction, programCounter, result);

        case ScriptOpcode::PushNodeField:
        case ScriptOpcode::StoreNodeField:
        case ScriptOpcode::ChildAt:
        case ScriptOpcode::Advance:
        case ScriptOpcode::PlayNote:
            return executeNodeOpcode(instruction);

        case ScriptOpcode::PrintString:
        case ScriptOpcode::PrintInt:
        case ScriptOpcode::PrintReal:
        case ScriptOpcode::PrintBool:
        case ScriptOpcode::PrintNode:
        case ScriptOpcode::PrintFlush:
            return executePrint(instruction);

        case ScriptOpcode::CoreRandom:
            return drawRandom();

        case ScriptOpcode::Jump: {
            programCounter = instruction.operand;
            return Progress::Running;
        }

        case ScriptOpcode::Call: {
            if (!enterFunction(instruction.operand, programCounter, programCounter)) {
                return Progress::Faulted;
            }

            return Progress::Running;
        }

        case ScriptOpcode::Halt: {
            faultKind = ScriptFaultKind::InvalidInstruction;

            return Progress::Faulted;
        }

        case ScriptOpcode::Add:
        case ScriptOpcode::Subtract:
        case ScriptOpcode::Multiply:
        case ScriptOpcode::Divide:
        case ScriptOpcode::Modulo:
        case ScriptOpcode::Negate:
        case ScriptOpcode::Convert:
        case ScriptOpcode::Equal:
        case ScriptOpcode::NotEqual:
        case ScriptOpcode::Less:
        case ScriptOpcode::LessOrEqual:
        case ScriptOpcode::Greater:
        case ScriptOpcode::GreaterOrEqual:
        case ScriptOpcode::LogicalNot:
            return executeArithmetic(instruction);
    }

    faultKind = ScriptFaultKind::InvalidInstruction;

    return Progress::Faulted;
}

ScriptRun::Progress ScriptRun::popValue(const ScriptInstruction& instruction, int& programCounter, int& result)
{
    const ScriptOpcode opcode = instruction.opcode;

    const int operand   = instruction.operand;
    const int localBase = memory->frames[static_cast<std::size_t>(frameCount - 1)].localBase;

    const bool storesSlot = opcode == ScriptOpcode::StoreLocal || opcode == ScriptOpcode::StoreMember || opcode == ScriptOpcode::StoreGlobal;

    int slotLimit = RTScript::maxMembers;

    if (stackTop < 1) {
        faultKind = ScriptFaultKind::StackUnderflow;

        return Progress::Faulted;
    }

    if (opcode == ScriptOpcode::StoreLocal) {
        slotLimit = RTScript::maxLocals;
    }

    if (storesSlot && (operand < 0 || operand >= slotLimit)) {
        faultKind = ScriptFaultKind::InvalidIndex;

        return Progress::Faulted;
    }

    const double value = memory->stack[static_cast<std::size_t>(--stackTop)];

    if (opcode == ScriptOpcode::StoreLocal) {
        memory->locals[static_cast<std::size_t>(localBase + operand)] = value;
    }

    if (opcode == ScriptOpcode::StoreMember) {
        (*memberValues)[static_cast<std::size_t>(operand)] = value;
    }

    if (opcode == ScriptOpcode::StoreGlobal) {
        (*globalValues)[static_cast<std::size_t>(operand)] = value;
    }

    if ((opcode == ScriptOpcode::JumpIfFalse && value == 0) || (opcode == ScriptOpcode::JumpIfTrue && value != 0)) {
        programCounter = operand;
    }

    if (opcode != ScriptOpcode::Return) {
        return Progress::Running;
    }

    return returnFromFrame(result, value, programCounter);
}

ScriptRun::Progress ScriptRun::returnFromFrame(int& result, const double value, int& programCounter)
{
    const Frame frame = memory->frames[static_cast<std::size_t>(--frameCount)];

    stackTop = frame.stackBase;

    if (frameCount == 0) {
        result = static_cast<int>(convert(ScriptNumber::Int, value));

        return Progress::Returned;
    }

    programCounter = frame.returnAddress;

    if (stackTop >= stackCapacity) {
        faultKind = ScriptFaultKind::StackOverflow;

        return Progress::Faulted;
    }

    memory->stack[static_cast<std::size_t>(stackTop++)] = value;

    return Progress::Running;
}

ScriptRun::Progress ScriptRun::pushValue(const ScriptInstruction& instruction)
{
    const int operand   = instruction.operand;
    const int localBase = memory->frames[static_cast<std::size_t>(frameCount - 1)].localBase;

    double value = operand;

    if (stackTop >= stackCapacity) {
        faultKind = ScriptFaultKind::StackOverflow;

        return Progress::Faulted;
    }

    if (instruction.opcode == ScriptOpcode::PushReal) {
        if (operand < 0 || operand >= static_cast<int>(context.script.constants.size())) {
            faultKind = ScriptFaultKind::InvalidIndex;

            return Progress::Faulted;
        }

        value = context.script.constants[static_cast<std::size_t>(operand)];
    }

    if (instruction.opcode == ScriptOpcode::PushLocal) {
        if (operand < 0 || operand >= RTScript::maxLocals) {
            faultKind = ScriptFaultKind::InvalidIndex;

            return Progress::Faulted;
        }

        value = memory->locals[static_cast<std::size_t>(localBase + operand)];
    }

    if (instruction.opcode == ScriptOpcode::PushMember) {
        if (operand < 0 || operand >= RTScript::maxMembers) {
            faultKind = ScriptFaultKind::InvalidIndex;

            return Progress::Faulted;
        }

        value = (*memberValues)[static_cast<std::size_t>(operand)];
    }

    if (instruction.opcode == ScriptOpcode::PushGlobal) {
        if (operand < 0 || operand >= RTScript::maxMembers) {
            faultKind = ScriptFaultKind::InvalidIndex;

            return Progress::Faulted;
        }

        value = (*globalValues)[static_cast<std::size_t>(operand)];
    }

    if (instruction.opcode == ScriptOpcode::PushContext) {
        const ScriptContextValue contextValue = static_cast<ScriptContextValue>(operand);

        value = readContext(contextValue);
    }

    memory->stack[static_cast<std::size_t>(stackTop++)] = value;

    return Progress::Running;
}

ScriptRun::Progress ScriptRun::executeNodeOpcode(const ScriptInstruction& instruction)
{
    const ScriptField field = static_cast<ScriptField>(instruction.operand);

    const int needed = operandsNeeded(instruction.opcode);

    if (stackTop < needed) {
        faultKind = ScriptFaultKind::StackUnderflow;

        return Progress::Faulted;
    }

    switch (instruction.opcode) {
        case ScriptOpcode::PushNodeField: {
            double& top = memory->stack[static_cast<std::size_t>(stackTop - 1)];

            const int nodeId = static_cast<int>(top);

            top = readField(field, nodeId);
            return Progress::Running;
        }

        case ScriptOpcode::StoreNodeField: {
            const int value  = static_cast<int>(memory->stack[static_cast<std::size_t>(--stackTop)]);
            const int nodeId = static_cast<int>(memory->stack[static_cast<std::size_t>(--stackTop)]);

            writeField(field, nodeId, value);
            return Progress::Running;
        }

        case ScriptOpcode::ChildAt: {
            const int childIndex = static_cast<int>(memory->stack[static_cast<std::size_t>(--stackTop)]);

            double& top = memory->stack[static_cast<std::size_t>(stackTop - 1)];

            const int parentId = static_cast<int>(top);

            top = childAt(parentId, childIndex);
            return Progress::Running;
        }

        case ScriptOpcode::Advance: {
            double& top = memory->stack[static_cast<std::size_t>(stackTop - 1)];

            if (context.host == nullptr) {
                top = -1;

                return Progress::Running;
            }

            const int chosenId = static_cast<int>(top);

            context.currentNodeId = context.host->advance(chosenId);
            top                   = context.currentNodeId;
            return Progress::Running;
        }

        case ScriptOpcode::PlayNote: {
            stackTop -= playNoteArgumentCount;

            const std::size_t argumentStart = static_cast<std::size_t>(stackTop);

            const int nodeId   = static_cast<int>(memory->stack[argumentStart]);
            const int pitch    = static_cast<int>(memory->stack[argumentStart + 1]);
            const int duration = static_cast<int>(memory->stack[argumentStart + 2]);
            const int velocity = static_cast<int>(memory->stack[argumentStart + 3]);

            if (context.host != nullptr) {
                context.host->playNote({ ScriptNote::Kind::Played, nodeId, pitch, duration, velocity });
            }

            memory->stack[static_cast<std::size_t>(stackTop++)] = 0;
            return Progress::Running;
        }

        default: {
            faultKind = ScriptFaultKind::InvalidInstruction;

            return Progress::Faulted;
        }
    }
}

ScriptRun::Progress ScriptRun::executePrint(const ScriptInstruction& instruction)
{
    const bool printsValue = instruction.opcode != ScriptOpcode::PrintString && instruction.opcode != ScriptOpcode::PrintFlush;

    ScriptConsoleEvent event { ScriptPrintKind::LineEnd, context.script.generation, instruction.operand, context.currentNodeId };

    if (printsValue && stackTop < 1) {
        faultKind = ScriptFaultKind::StackUnderflow;

        return Progress::Faulted;
    }

    if (printsValue) {
        event.realValue = memory->stack[static_cast<std::size_t>(--stackTop)];
        event.intValue  = static_cast<int>(convert(ScriptNumber::Int, event.realValue));
    }

    if (context.writes == ScriptWrites::Trial || context.host == nullptr || printCount > RTScript::maxPrintsPerCall) {
        return Progress::Running;
    }

    switch (instruction.opcode) {
        case ScriptOpcode::PrintString: event.kind = ScriptPrintKind::Text; break;
        case ScriptOpcode::PrintInt:    event.kind = ScriptPrintKind::Int;  break;
        case ScriptOpcode::PrintReal:   event.kind = ScriptPrintKind::Real; break;
        case ScriptOpcode::PrintBool:   event.kind = ScriptPrintKind::Bool; break;
        case ScriptOpcode::PrintNode:   event.kind = ScriptPrintKind::Node; break;
        default:                                                            break;
    }

    if (printCount == RTScript::maxPrintsPerCall) {
        event.kind = ScriptPrintKind::Throttled;
    }

    if (event.kind == ScriptPrintKind::LineEnd || event.kind == ScriptPrintKind::Throttled) {
        ++printCount;
    }

    context.host->logConsole(event);

    return Progress::Running;
}

ScriptRun::Progress ScriptRun::executeArithmetic(const ScriptInstruction& instruction)
{
    const bool unary = instruction.opcode == ScriptOpcode::Negate || instruction.opcode == ScriptOpcode::LogicalNot;

    const int needed = operandsNeeded(instruction.opcode);

    if (stackTop < needed) {
        faultKind = ScriptFaultKind::StackUnderflow;

        return Progress::Faulted;
    }

    double& top = memory->stack[static_cast<std::size_t>(stackTop - 1)];

    if (instruction.opcode == ScriptOpcode::Convert) {
        const ScriptNumber targetNumber = static_cast<ScriptNumber>(instruction.operand);

        top = convert(targetNumber, top);

        return Progress::Running;
    }

    if (unary) {
        top = calculate(instruction, 0.0, top);

        return Progress::Running;
    }

    const double right = top;

    --stackTop;

    double& left = memory->stack[static_cast<std::size_t>(stackTop - 1)];

    left = calculate(instruction, left, right);

    return Progress::Running;
}

ScriptRun::Progress ScriptRun::drawRandom()
{
    constexpr double unitScale = 1.0 / 16777216.0;

    if (stackTop < 2) {
        faultKind = ScriptFaultKind::StackUnderflow;

        return Progress::Faulted;
    }

    const double spread = memory->stack[static_cast<std::size_t>(--stackTop)];

    double& centre = memory->stack[static_cast<std::size_t>(stackTop - 1)];

    randomState ^= randomState << xorshiftFirstShift;
    randomState ^= randomState >> xorshiftSecondShift;
    randomState ^= randomState << xorshiftThirdShift;

    const double randomUnit = static_cast<double>(randomState >> randomDiscardedBits) * unitScale;

    centre += centre * spread * (2.0 * randomUnit - 1.0);

    return Progress::Running;
}

int ScriptRun::readField(ScriptField field, int nodeId)
{
    const GraphSnapshot::Node* const node = context.nodes.find(nodeId);

    if (node == nullptr) {
        if (field == ScriptField::Id || field == ScriptField::LastChild || field == ScriptField::Parent
            || field == ScriptField::TraversalId) {
            return -1;
        }

        return 0;
    }

    switch (field) {
        case ScriptField::Id:           return nodeId;
        case ScriptField::Pitch:        return noteValue(field, *node);
        case ScriptField::Velocity:     return noteValue(field, *node);
        case ScriptField::Count:        return readState(context.countSlot, nodeId);
        case ScriptField::SwitchCount:  return readState(NodeStateSlot::SwitchCount, nodeId);
        case ScriptField::TriggerCount: return readState(NodeStateSlot::Trigger, nodeId);
        case ScriptField::SubLoopCount: return readState(NodeStateSlot::SubRootCount, nodeId);
        case ScriptField::CountLimit:   return node->countLimit;
        case ScriptField::TriggerLimit: return node->triggerLimit;
        case ScriptField::SwitchLimit:  return node->switchCountLimit;
        case ScriptField::SubLoopLimit: return node->subLoopCountLimit;
        case ScriptField::Repeat:       return node->repeatValue;
        case ScriptField::Probability:  return node->probability;
        case ScriptField::ChildCount:   return static_cast<int>(node->connections.size());
        case ScriptField::LastChild:    return readState(NodeStateSlot::LastNode, nodeId);
        case ScriptField::Eligible:     return 1;
        case ScriptField::TraversalId:  return context.traversalKey.typeId;

        case ScriptField::Duration: {
            if (context.host == nullptr) {
                return 0;
            }

            return context.host->noteDuration(nodeId);
        }

        case ScriptField::Parent: {
            if (context.nodes.find(node->parentId) == nullptr) {
                return -1;
            }

            return node->parentId;
        }
    }

    return 0;
}

int ScriptRun::noteValue(ScriptField field, const GraphSnapshot::Node& node) const
{
    const int alternativeId = readState(NodeStateSlot::ActiveAlternative, node.nodeID);

    int velocity = 0;

    const GraphSnapshot::Node* const alternative = context.nodes.find(alternativeId);
    const GraphSnapshot::Node*       voiced      = &node;

    if (node.notes.empty()) {
        return GraphSnapshot::Note::fallbackValue;
    }

    if (alternative != nullptr && !alternative->notes.empty()) {
        voiced = alternative;
    }

    if (field == ScriptField::Pitch) {
        return voiced->notes[0].pitch;
    }

    velocity = voiced->notes[0].velocity;

    if (velocity <= 0) {
        velocity = GraphSnapshot::Note::fallbackValue;
    }

    return velocity;
}

int ScriptRun::readContext(ScriptContextValue value) const
{
    switch (value) {
        case ScriptContextValue::Current:           return context.currentNodeId;
        case ScriptContextValue::TraversalId:       return context.traversalKey.typeId;
        case ScriptContextValue::TraversalRandom:   return context.randomValue;
        case ScriptContextValue::TraversalInstance: return context.traversalKey.instance;
    }

    return 0;
}

int ScriptRun::readState(NodeStateSlot slot, int nodeId) const
{
    for (int index = memory->trial.writeCount; index > 0; --index) {
        const TrialWrite& write = memory->trial.writes[static_cast<std::size_t>(index - 1)];

        if (write.slot == slot && write.nodeId == nodeId) {
            return write.value;
        }
    }

    return context.nodeState.get(slot, nodeId);
}

int ScriptRun::childAt(int parentId, int childIndex) const
{
    const GraphSnapshot::Node* const parent = context.nodes.find(parentId);

    if (parent == nullptr || childIndex < 0 || childIndex >= static_cast<int>(parent->connections.size())) {
        return -1;
    }

    const RuleContext ruleContext { context.nodes, *parent, 0, context.traversalKey, context.isEligible,
                                    context.nodeState, context.randomValue };

    const int childId = parent->connections[static_cast<std::size_t>(childIndex)].childId;

    if (ruleContext.eligibleChild(childId) == nullptr) {
        return -1;
    }

    return childId;
}

void ScriptRun::writeField(ScriptField field, int nodeId, int value)
{
    if (context.nodes.find(nodeId) == nullptr) {
        return;
    }

    switch (field) {
        case ScriptField::Count:        writeState(context.countSlot, nodeId, value);           break;
        case ScriptField::SwitchCount:  writeState(NodeStateSlot::SwitchCount, nodeId, value);  break;
        case ScriptField::TriggerCount: writeState(NodeStateSlot::Trigger, nodeId, value);      break;
        case ScriptField::SubLoopCount: writeState(NodeStateSlot::SubRootCount, nodeId, value); break;
        default:                                                                                break;
    }
}

void ScriptRun::writeState(NodeStateSlot slot, int nodeId, int value)
{
    if (context.writes == ScriptWrites::Commit) {
        context.nodeState.set(slot, nodeId, value);

        return;
    }

    for (int index = 0; index < memory->trial.writeCount; ++index) {
        TrialWrite& write = memory->trial.writes[static_cast<std::size_t>(index)];

        if (write.slot == slot && write.nodeId == nodeId) {
            write.value = value;

            return;
        }
    }

    if (memory->trial.writeCount < Trial::writeCapacity) {
        memory->trial.writes[static_cast<std::size_t>(memory->trial.writeCount++)] = { slot, nodeId, value };
    }
    else {
        memory->trial.overflowed = true;
    }
}

double ScriptRun::convert(ScriptNumber number, double value)
{
    constexpr double intLowest    = std::numeric_limits<int>::min();
    constexpr double intHighest   = std::numeric_limits<int>::max();
    constexpr double floatHighest = std::numeric_limits<float>::max();

    switch (number) {
        case ScriptNumber::Int: {
            if (std::isnan(value)) {
                return 0.0;
            }

            const double clampedValue = std::clamp(value, intLowest, intHighest);

            return std::trunc(clampedValue);
        }

        case ScriptNumber::Float: {
            if (std::isfinite(value)) {
                value = std::clamp(value, -floatHighest, floatHighest);
            }

            return static_cast<float>(value);
        }

        case ScriptNumber::Double:
            return value;

        case ScriptNumber::Bool:
            return static_cast<double>(value != 0.0);
    }

    return value;
}

double ScriptRun::calculate(const ScriptInstruction& instruction, double left, double right)
{
    const ScriptNumber number = static_cast<ScriptNumber>(instruction.operand);

    if (number == ScriptNumber::Int) {
        const int intLeft  = static_cast<int>(left);
        const int intRight = static_cast<int>(right);

        return arithmetic(instruction.opcode, intLeft, intRight);
    }

    if (number == ScriptNumber::Float) {
        const double floatLeft   = convert(ScriptNumber::Float, left);
        const double floatRight  = convert(ScriptNumber::Float, right);
        const double floatResult = realArithmetic(instruction.opcode, floatLeft, floatRight);

        return convert(ScriptNumber::Float, floatResult);
    }

    return realArithmetic(instruction.opcode, left, right);
}

double ScriptRun::realArithmetic(ScriptOpcode opcode, double left, double right)
{
    switch (opcode) {
        case ScriptOpcode::Add:            return left + right;
        case ScriptOpcode::Subtract:       return left - right;
        case ScriptOpcode::Negate:         return -right;
        case ScriptOpcode::Multiply:       return left * right;
        case ScriptOpcode::Equal:          return static_cast<double>(left == right);
        case ScriptOpcode::NotEqual:       return static_cast<double>(left != right);
        case ScriptOpcode::Less:           return static_cast<double>(left < right);
        case ScriptOpcode::LessOrEqual:    return static_cast<double>(left <= right);
        case ScriptOpcode::Greater:        return static_cast<double>(left > right);
        case ScriptOpcode::GreaterOrEqual: return static_cast<double>(left >= right);

        case ScriptOpcode::LogicalNot:     return static_cast<double>(right == 0.0);

        case ScriptOpcode::Divide: {
            if (right != 0.0) {
                return left / right;
            }

            return 0.0;
        }

        default:
            return 0.0;
    }
}

int ScriptRun::arithmetic(ScriptOpcode opcode, int left, int right)
{
    const unsigned int wrappingLeft  = static_cast<unsigned int>(left);
    const unsigned int wrappingRight = static_cast<unsigned int>(right);

    const bool divisorIsRepresentable = right != 0
                                        && !(left == std::numeric_limits<int>::min() && right == -1);

    switch (opcode) {
        case ScriptOpcode::Add:            return static_cast<int>(wrappingLeft + wrappingRight);
        case ScriptOpcode::Subtract:       return static_cast<int>(wrappingLeft - wrappingRight);
        case ScriptOpcode::Negate:         return static_cast<int>(wrappingLeft - wrappingRight);
        case ScriptOpcode::Multiply:       return static_cast<int>(wrappingLeft * wrappingRight);
        case ScriptOpcode::Equal:          return static_cast<int>(left == right);
        case ScriptOpcode::NotEqual:       return static_cast<int>(left != right);
        case ScriptOpcode::Less:           return static_cast<int>(left < right);
        case ScriptOpcode::LessOrEqual:    return static_cast<int>(left <= right);
        case ScriptOpcode::Greater:        return static_cast<int>(left > right);
        case ScriptOpcode::GreaterOrEqual: return static_cast<int>(left >= right);

        case ScriptOpcode::LogicalNot:     return static_cast<int>(right == 0);

        case ScriptOpcode::Divide: {
            if (divisorIsRepresentable) {
                return left / right;
            }

            return 0;
        }

        case ScriptOpcode::Modulo: {
            if (divisorIsRepresentable) {
                return left % right;
            }

            return 0;
        }

        default:
            return 0;
    }
}

int ScriptRun::operandsNeeded(ScriptOpcode opcode)
{
    switch (opcode) {
        case ScriptOpcode::Negate:
        case ScriptOpcode::LogicalNot:
        case ScriptOpcode::Convert:
        case ScriptOpcode::PushNodeField:
        case ScriptOpcode::Advance:
            return 1;

        case ScriptOpcode::PlayNote:
            return playNoteArgumentCount;

        default:
            break;
    }

    return 2;
}
