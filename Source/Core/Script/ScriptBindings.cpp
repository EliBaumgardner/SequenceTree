module;

#include "lua.h"
#include "luacode.h"
#include "lualib.h"

module SequenceTree.Core;

import std;

import :ScriptBindings;

static constexpr std::size_t printLineCapacity = 256;

static constexpr unsigned char continuationMask = 0xC0;
static constexpr unsigned char continuationMark = 0x80;

static constexpr int randomDiscardedBits = 8;
static constexpr int xorshiftFirstShift  = 13;
static constexpr int xorshiftSecondShift = 17;
static constexpr int xorshiftThirdShift  = 5;

static constexpr double randomUnitScale = 1.0 / 16777216.0;

static std::int16_t nameAtom(lua_State*, const char* text, std::size_t length)
{
    const std::string_view name(text, length);

    for (const auto& [scriptName, atom] : ScriptDeclarations::names) {
        if (scriptName == name) {
            return static_cast<std::int16_t>(atom);
        }
    }

    return -1;
}

static int wholeNumberAt(lua_State* state, int index)
{
    constexpr double intLowest  = std::numeric_limits<int>::min();
    constexpr double intHighest = std::numeric_limits<int>::max();

    const double value = luaL_checknumber(state, index);

    if (std::isnan(value)) {
        return 0;
    }

    const double clampedValue = std::clamp(value, intLowest, intHighest);

    return static_cast<int>(clampedValue);
}

static int advanceWalk(lua_State* state)
{
    ScriptRun* const run = static_cast<ScriptRun*>(lua_getthreaddata(state));

    const int steps = wholeNumberAt(state, 1);

    AdvanceResult destination = AdvanceRefused {};

    const NodeInfo::Id* reachedId = nullptr;

    if (run != nullptr && run->context.host != nullptr) {
        destination = run->context.host->advance(steps);
    }

    if (std::holds_alternative<AdvanceRefused>(destination)) {
        lua_pushnil(state);

        return 1;
    }

    reachedId = std::get_if<NodeInfo::Id>(&destination);

    run->context.currentNodeId.reset();

    if (reachedId != nullptr) {
        run->context.currentNodeId = *reachedId;
    }

    lua_getref(state, run->context.program.sharedTablesRef);
    lua_rawgeti(state, -1, run->context.sharedSlot);

    run->enterEnvironment(state, -1);

    lua_pop(state, 2);

    ScriptBindings::pushNode(state, run->context.currentNodeId);

    return 1;
}

static int playNote(lua_State* state)
{
    ScriptRun* const run = static_cast<ScriptRun*>(lua_getthreaddata(state));

    const std::optional<NodeInfo::Id> nodeId = ScriptBindings::nodeIdAt(state, 1);

    const int pitch    = wholeNumberAt(state, 2);
    const int velocity = wholeNumberAt(state, 4);

    const double requested = luaL_checknumber(state, 3);

    double duration = 0.0;

    if (std::isfinite(requested)) {
        duration = requested;
    }

    if (run != nullptr && run->context.host != nullptr) {
        run->context.host->playNote({ ScriptNote::Kind::Played, nodeId, pitch, duration, velocity });
    }

    return 0;
}

static int listChildren(lua_State* state)
{
    ScriptRun* const run = static_cast<ScriptRun*>(lua_getthreaddata(state));

    if (run == nullptr) {
        luaL_error(state, "children can only be walked while the script plays");
    }

    std::optional<NodeInfo::Id> parentId = run->context.currentNodeId;

    if (lua_gettop(state) >= 1) {
        parentId = ScriptBindings::nodeIdAt(state, 1);
    }

    lua_getref(state, run->context.program.childIteratorRef);

    ScriptBindings::pushNode(state, parentId);

    lua_pushinteger(state, 0);

    return 3;
}

static int nextChild(lua_State* state)
{
    ScriptRun* const run = static_cast<ScriptRun*>(lua_getthreaddata(state));

    const std::optional<NodeInfo::Id> parentId = ScriptBindings::nodeIdAt(state, 1);

    const int childIndex = wholeNumberAt(state, 2);

    const GraphSnapshot::Node* parent = nullptr;

    if (run != nullptr) {
        parent = run->context.nodes.find(parentId);
    }

    if (parent == nullptr || childIndex < 0 || childIndex >= static_cast<int>(parent->connections.size())) {
        lua_pushnil(state);

        return 1;
    }

    const std::span<const NodeStateWrite> trialWrites = std::span(run->trial.writes).first(static_cast<std::size_t>(run->trial.writeCount));

    const RuleContext ruleContext { run->context.nodes, *parent, 0, run->context.traversalKey, run->context.isEligible,
                                    run->context.nodeState, run->context.randomValue, false, trialWrites };

    const NodeInfo::Id childId = parent->connections[static_cast<std::size_t>(childIndex)].childId;

    const int nextIndex = childIndex + 1;

    std::optional<NodeInfo::Id> eligibleId;

    if (ruleContext.eligibleChild(childId) != nullptr) {
        eligibleId = childId;
    }

    lua_pushinteger(state, nextIndex);

    ScriptBindings::pushNode(state, eligibleId);

    return 2;
}

static std::size_t writeLine(lua_State* state, std::array<char, printLineCapacity>& line)
{
    const int valueCount = lua_gettop(state);

    std::size_t length = 0;

    for (int index = 1; index <= valueCount; ++index) {
        std::size_t pieceLength = 0;

        const char* const piece = luaL_tolstring(state, index, &pieceLength);

        if (index > 1 && length < line.size()) {
            line[length++] = ' ';
        }

        const auto destination = line.begin() + static_cast<std::ptrdiff_t>(length);

        std::size_t copiedLength = std::min(pieceLength, line.size() - length);

        while (copiedLength > 0 && copiedLength < pieceLength
               && (static_cast<unsigned char>(piece[copiedLength]) & continuationMask) == continuationMark) {
            --copiedLength;
        }

        std::copy_n(piece, copiedLength, destination);

        length += copiedLength;

        lua_pop(state, 1);

        if (copiedLength < pieceLength) {
            break;
        }
    }

    return length;
}

static int printLine(lua_State* state)
{
    ScriptRun* const run = static_cast<ScriptRun*>(lua_getthreaddata(state));

    std::array<char, printLineCapacity> line {};

    ScriptConsoleEvent event;

    if (run == nullptr || run->context.writes == ScriptWrites::Trial || run->context.host == nullptr
        || run->printCount > ScriptProgram::maxPrintsPerCall) {
        return 0;
    }

    event.scriptGeneration = run->context.program.generation;
    event.nodeId           = run->context.currentNodeId;

    if (run->printCount == ScriptProgram::maxPrintsPerCall) {
        event.kind = ScriptPrintKind::Throttled;
    }
    else {
        const std::size_t length = writeLine(state, line);

        event.text = { line.data(), length };
    }

    ++run->printCount;

    run->context.host->logConsole(event);

    return 0;
}

static int spreadRandomly(lua_State* state)
{
    ScriptRun* const run = static_cast<ScriptRun*>(lua_getthreaddata(state));

    const double centre = luaL_checknumber(state, 1);
    const double spread = luaL_checknumber(state, 2);

    if (run == nullptr) {
        lua_pushnumber(state, centre);

        return 1;
    }

    unsigned int& randomState = run->randomState;

    randomState ^= randomState << xorshiftFirstShift;
    randomState ^= randomState >> xorshiftSecondShift;
    randomState ^= randomState << xorshiftThirdShift;

    const double randomUnit = static_cast<double>(randomState >> randomDiscardedBits) * randomUnitScale;
    const double spreadOut  = centre + centre * spread * (2.0 * randomUnit - 1.0);

    lua_pushnumber(state, spreadOut);

    return 1;
}

static int noteValue(const ScriptRun& run, ScriptName name, const GraphSnapshot::Node& node)
{
    const AlternativeVoice voice = run.context.nodeState.getVoice(node.nodeID);

    const NodeInfo::Id* const alternativeId = std::get_if<NodeInfo::Id>(&voice);

    const GraphSnapshot::Node* voiced = &node;

    if (node.notes.empty()) {
        return GraphSnapshot::Note::fallbackValue;
    }

    if (alternativeId != nullptr) {
        const GraphSnapshot::Node* const alternative = run.context.nodes.find(*alternativeId);

        if (alternative != nullptr && !alternative->notes.empty()) {
            voiced = alternative;
        }
    }

    if (name == ScriptName::Pitch) {
        return voiced->notes[0].pitch;
    }

    return voiced->notes[0].velocity;
}

static double noteDuration(lua_State* state, ScriptRun& run, NodeInfo::Id nodeId)
{
    double duration = 0.0;

    if (run.context.host == nullptr) {
        return 0;
    }

    duration = run.context.host->noteDuration(nodeId);

    lua_getref(state, run.context.program.sharedTablesRef);
    lua_rawgeti(state, -1, run.context.sharedSlot);

    run.enterEnvironment(state, -1);

    lua_pop(state, 2);

    return duration;
}

static void pushNodeField(lua_State* state, ScriptRun& run, ScriptName name, const GraphSnapshot::Node& node)
{
    const NodeInfo::Id nodeId = node.nodeID;

    const int childCount = static_cast<int>(node.connections.size());

    switch (name) {
        case ScriptName::Id:           lua_pushinteger(state, std::to_underlying(nodeId));                           return;
        case ScriptName::Pitch:        lua_pushinteger(state, noteValue(run, name, node));                           return;
        case ScriptName::Velocity:     lua_pushinteger(state, noteValue(run, name, node));                           return;
        case ScriptName::Duration:     lua_pushnumber(state, noteDuration(state, run, nodeId));                     return;
        case ScriptName::Count:        lua_pushinteger(state, run.readState(run.context.countSlot, nodeId));          return;
        case ScriptName::SwitchCount:  lua_pushinteger(state, run.readState(NodeStateSlot::SwitchCount, nodeId));     return;
        case ScriptName::TriggerCount: lua_pushinteger(state, run.readState(NodeStateSlot::Trigger, nodeId));         return;
        case ScriptName::SubLoopCount: lua_pushinteger(state, run.readState(NodeStateSlot::SubRootCount, nodeId));    return;
        case ScriptName::CountLimit:   lua_pushinteger(state, node.countLimit);                                       return;
        case ScriptName::Limit:        lua_pushinteger(state, node.countLimit);                                       return;
        case ScriptName::TriggerLimit: lua_pushinteger(state, node.triggerLimit);                                     return;
        case ScriptName::SwitchLimit:  lua_pushinteger(state, node.switchCountLimit);                                 return;
        case ScriptName::SubLoopLimit: lua_pushinteger(state, node.subLoopCountLimit);                                return;
        case ScriptName::Repeat:       lua_pushinteger(state, node.repeatValue);                                      return;
        case ScriptName::Probability:  lua_pushinteger(state, node.probability);                                      return;
        case ScriptName::ChildCount:   lua_pushinteger(state, childCount);                                            return;
        case ScriptName::Eligible:     lua_pushinteger(state, 1);                                                     return;
        case ScriptName::TraversalId:  lua_pushinteger(state, run.context.traversalKey.typeId);                       return;
        case ScriptName::LastChild:    ScriptBindings::pushNode(state, run.context.nodeState.getChoice(NodeChoiceSlot::LastNode, nodeId)); return;

        case ScriptName::Parent: {
            std::optional<NodeInfo::Id> parentId;

            if (run.context.nodes.find(node.parentId) != nullptr) {
                parentId = node.parentId;
            }

            ScriptBindings::pushNode(state, parentId);
            return;
        }

        case ScriptName::Instance:
        case ScriptName::Random:
            break;
    }

    luaL_error(state, "a Node has no property '%s'", lua_tostring(state, 2));
}

static int readNodeField(lua_State* state)
{
    ScriptRun* const run = static_cast<ScriptRun*>(lua_getthreaddata(state));

    const std::optional<NodeInfo::Id> nodeId = ScriptBindings::nodeIdAt(state, 1);

    int atom = -1;

    const char* const key = lua_tostringatom(state, 2, &atom);

    const ScriptName name = static_cast<ScriptName>(atom);

    const GraphSnapshot::Node* node = nullptr;

    if (key == nullptr || atom < 0) {
        luaL_error(state, "a Node has no property '%s'", luaL_tolstring(state, 2, nullptr));
    }

    if (run != nullptr) {
        node = run->context.nodes.find(nodeId);
    }

    if (node != nullptr) {
        pushNodeField(state, *run, name, *node);

        return 1;
    }

    if (name == ScriptName::Id || name == ScriptName::LastChild || name == ScriptName::Parent || name == ScriptName::TraversalId) {
        lua_pushnil(state);
    }
    else {
        lua_pushinteger(state, 0);
    }

    return 1;
}

static int writeNodeField(lua_State* state)
{
    ScriptRun* const run = static_cast<ScriptRun*>(lua_getthreaddata(state));

    const std::optional<NodeInfo::Id> nodeId = ScriptBindings::nodeIdAt(state, 1);

    const int value = wholeNumberAt(state, 3);

    int atom = -1;

    const char* const key = lua_tostringatom(state, 2, &atom);

    NodeStateSlot slot = NodeStateSlot::Count;

    switch (static_cast<ScriptName>(atom)) {
        case ScriptName::SwitchCount:  slot = NodeStateSlot::SwitchCount;  break;
        case ScriptName::TriggerCount: slot = NodeStateSlot::Trigger;      break;
        case ScriptName::SubLoopCount: slot = NodeStateSlot::SubRootCount; break;

        case ScriptName::Count: {
            if (run != nullptr) {
                slot = run->context.countSlot;
            }

            break;
        }

        default:
            luaL_error(state, "'%s' of a Node cannot be changed", key);
    }

    if (run == nullptr || run->context.nodes.find(nodeId) == nullptr) {
        return 0;
    }

    run->writeState(slot, *nodeId, value);

    if (run->trial.overflowed) {
        luaL_error(state, "a look-ahead changed more than %d counts", ScriptRun::Trial::writeCapacity);
    }

    return 0;
}

static int describeNode(lua_State* state)
{
    const std::optional<NodeInfo::Id> nodeId = ScriptBindings::nodeIdAt(state, 1);

    int shownId = 0;

    if (nodeId.has_value()) {
        shownId = std::to_underlying(*nodeId);
    }

    lua_pushfstringL(state, "node #%d", shownId);

    return 1;
}

static int readTraversalField(lua_State* state)
{
    ScriptRun* const run = static_cast<ScriptRun*>(lua_getthreaddata(state));

    int atom = -1;

    lua_tostringatom(state, 2, &atom);

    if (run == nullptr) {
        lua_pushnil(state);

        return 1;
    }

    switch (static_cast<ScriptName>(atom)) {
        case ScriptName::Id:       lua_pushinteger(state, run->context.traversalKey.typeId);   return 1;
        case ScriptName::Instance: lua_pushinteger(state, run->context.traversalKey.instance); return 1;
        case ScriptName::Random:   lua_pushinteger(state, run->context.randomValue);           return 1;
        default:                   lua_pushnil(state);                                         return 1;
    }
}

static bool closeLibraries(lua_State* state)
{
    static constexpr std::string_view countedSort =
        "local sort = table.sort\n"
        "local function ascending(first, second) return first < second end\n"
        "table.sort = function(list, comesBefore) sort(list, comesBefore or ascending) end\n";

    std::size_t bytecodeSize = 0;

    for (const char* const library : ScriptDeclarations::closedLibraries) {
        lua_pushnil(state);

        lua_setglobal(state, library);
    }

    lua_getglobal(state, "debug");
    lua_pushnil(state);
    lua_setfield(state, -2, "info");
    lua_pop(state, 1);

    lua_getglobal(state, "math");

    for (const char* const function : ScriptDeclarations::closedMathFunctions) {
        lua_pushnil(state);

        lua_setfield(state, -2, function);
    }

    lua_pop(state, 1);

    const std::unique_ptr<char, decltype(&std::free)> bytecode(luau_compile(countedSort.data(), countedSort.size(), nullptr, &bytecodeSize), &std::free);

    if (bytecode == nullptr || luau_load(state, ScriptRun::sortChunkName.data(), bytecode.get(), bytecodeSize, 0) != LUA_OK) {
        return false;
    }

    return lua_pcall(state, 0, 0, 0) == LUA_OK;
}

static void registerFunctions(lua_State* state)
{
    lua_pushcfunction(state, &advanceWalk, "advance");
    lua_setglobal(state, "advance");

    lua_pushcfunction(state, &playNote, "playNote");
    lua_setglobal(state, "playNote");

    lua_pushcfunction(state, &listChildren, "children");
    lua_setglobal(state, "children");

    lua_pushcfunction(state, &printLine, "print");
    lua_setglobal(state, "print");

    lua_createtable(state, 0, 1);
    lua_pushcfunction(state, &spreadRandomly, "random");
    lua_setfield(state, -2, "random");
    lua_setglobal(state, "core");

    lua_createtable(state, 0, 0);
    lua_createtable(state, 0, 1);
    lua_pushcfunction(state, &readTraversalField, "traversal");
    lua_setfield(state, -2, "__index");

    lua_pushboolean(state, false);
    lua_setfield(state, -2, "__metatable");
    lua_setreadonly(state, -1, true);

    lua_setmetatable(state, -2);
    lua_setglobal(state, "traversal");
}

static void registerNode(lua_State* state)
{
    ScriptBindings::pushNode(state, NodeInfo::Id {});

    lua_createtable(state, 0, 3);

    lua_pushcfunction(state, &readNodeField, "Node.__index");
    lua_setfield(state, -2, "__index");

    lua_pushcfunction(state, &writeNodeField, "Node.__newindex");
    lua_setfield(state, -2, "__newindex");

    lua_pushcfunction(state, &describeNode, "Node.__tostring");
    lua_setfield(state, -2, "__tostring");

    lua_pushboolean(state, false);
    lua_setfield(state, -2, "__metatable");
    lua_setreadonly(state, -1, true);

    lua_setmetatable(state, -2);
    lua_pop(state, 1);

    lua_setlightuserdataname(state, ScriptBindings::nodeTag, "Node");
}

static void makeEnvironment(ScriptProgram& program)
{
    lua_State* const state = program.state;

    lua_createtable(state, 0, 2);
    lua_createtable(state, 0, 1);
    lua_pushvalue(state, LUA_GLOBALSINDEX);
    lua_setfield(state, -2, "__index");
    lua_setreadonly(state, -1, true);
    lua_setmetatable(state, -2);
    lua_setsafeenv(state, -1, true);

    program.environmentRef = lua_ref(state, -1);
    lua_pop(state, 1);

    lua_createtable(state, 0, 0);
    program.traversalTablesRef = lua_ref(state, -1);
    lua_pop(state, 1);

    lua_createtable(state, 0, 0);
    program.sharedTablesRef = lua_ref(state, -1);
    lua_pop(state, 1);

    lua_pushcfunction(state, &ScriptRun::runFunction, ScriptRun::runnerName.data());
    program.runnerRef = lua_ref(state, -1);
    lua_pop(state, 1);

    lua_pushcfunction(state, &ScriptRun::collectFrames, "collectFrames");
    program.errorHandlerRef = lua_ref(state, -1);
    lua_pop(state, 1);

    lua_pushcfunction(state, &nextChild, "nextChild");
    program.childIteratorRef = lua_ref(state, -1);
    lua_pop(state, 1);
}

bool ScriptBindings::install(ScriptProgram& program)
{
    lua_State* const state = program.state;

    lua_callbacks(state)->useratom  = &nameAtom;
    lua_callbacks(state)->interrupt = &ScriptRun::countSafepoint;

    luaL_openlibs(state);

    if (!closeLibraries(state)) {
        return false;
    }

    registerFunctions(state);
    registerNode(state);

    luaL_sandbox(state);

    makeEnvironment(program);

    return true;
}

void ScriptBindings::pushNode(lua_State* state, std::optional<NodeInfo::Id> nodeId) noexcept
{
    if (! nodeId.has_value()) {
        lua_pushnil(state);

        return;
    }

    const std::intptr_t nodeValue = std::to_underlying(*nodeId);

    void* const nodeAddress = reinterpret_cast<void*>(nodeValue);

    lua_pushlightuserdatatagged(state, nodeAddress, nodeTag);
}

std::optional<NodeInfo::Id> ScriptBindings::nodeIdAt(lua_State* state, int index) noexcept
{
    if (lua_lightuserdatatag(state, index) != nodeTag) {
        return std::nullopt;
    }

    const std::intptr_t nodeValue = reinterpret_cast<std::intptr_t>(lua_tolightuserdata(state, index));

    return NodeInfo::Id { static_cast<int>(nodeValue) };
}
