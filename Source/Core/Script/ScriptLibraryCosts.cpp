module SequenceTree.Core;

import "Libraries/Scripting.h";

import :ScriptLibraryCosts;

static constexpr std::array chargedFunctions {
    ScriptLibraryCosts::ChargedFunction { "_G",     "tonumber",    ScriptLibraryCosts::WorkKind::WholeText },
    ScriptLibraryCosts::ChargedFunction { "_G",     "unpack",      ScriptLibraryCosts::WorkKind::TableRange,        2, 3 },
    ScriptLibraryCosts::ChargedFunction { "string", "find",        ScriptLibraryCosts::WorkKind::Search,            3, 4 },
    ScriptLibraryCosts::ChargedFunction { "string", "match",       ScriptLibraryCosts::WorkKind::Search,            3 },
    ScriptLibraryCosts::ChargedFunction { "string", "gmatch",      ScriptLibraryCosts::WorkKind::Search },
    ScriptLibraryCosts::ChargedFunction { "string", "gsub",        ScriptLibraryCosts::WorkKind::Search },
    ScriptLibraryCosts::ChargedFunction { "string", "split",       ScriptLibraryCosts::WorkKind::Search },
    ScriptLibraryCosts::ChargedFunction { "string", "sub",         ScriptLibraryCosts::WorkKind::TextRange,         2, 3 },
    ScriptLibraryCosts::ChargedFunction { "string", "byte",        ScriptLibraryCosts::WorkKind::OptionalTextRange, 2, 3 },
    ScriptLibraryCosts::ChargedFunction { "string", "lower",       ScriptLibraryCosts::WorkKind::WholeText },
    ScriptLibraryCosts::ChargedFunction { "string", "upper",       ScriptLibraryCosts::WorkKind::WholeText },
    ScriptLibraryCosts::ChargedFunction { "string", "reverse",     ScriptLibraryCosts::WorkKind::WholeText },
    ScriptLibraryCosts::ChargedFunction { "string", "format",      ScriptLibraryCosts::WorkKind::WholeText },
    ScriptLibraryCosts::ChargedFunction { "string", "pack",        ScriptLibraryCosts::WorkKind::WholeText },
    ScriptLibraryCosts::ChargedFunction { "string", "packsize",    ScriptLibraryCosts::WorkKind::WholeText },
    ScriptLibraryCosts::ChargedFunction { "string", "unpack",      ScriptLibraryCosts::WorkKind::WholeText },
    ScriptLibraryCosts::ChargedFunction { "utf8",   "offset",      ScriptLibraryCosts::WorkKind::WholeText },
    ScriptLibraryCosts::ChargedFunction { "utf8",   "len",         ScriptLibraryCosts::WorkKind::TextRange,         2, 3 },
    ScriptLibraryCosts::ChargedFunction { "utf8",   "codepoint",   ScriptLibraryCosts::WorkKind::OptionalTextRange, 2, 3 },
    ScriptLibraryCosts::ChargedFunction { "table",  "concat",      ScriptLibraryCosts::WorkKind::TableRange,        3, 4 },
    ScriptLibraryCosts::ChargedFunction { "table",  "unpack",      ScriptLibraryCosts::WorkKind::TableRange,        2, 3 },
    ScriptLibraryCosts::ChargedFunction { "table",  "move",        ScriptLibraryCosts::WorkKind::TableRange,        2, 3 },
    ScriptLibraryCosts::ChargedFunction { "table",  "find",        ScriptLibraryCosts::WorkKind::Tail,              3 },
    ScriptLibraryCosts::ChargedFunction { "table",  "insert",      ScriptLibraryCosts::WorkKind::Shift,             2, 3 },
    ScriptLibraryCosts::ChargedFunction { "table",  "remove",      ScriptLibraryCosts::WorkKind::Shift,             2, 2 },
    ScriptLibraryCosts::ChargedFunction { "table",  "maxn",        ScriptLibraryCosts::WorkKind::Entries },
    ScriptLibraryCosts::ChargedFunction { "table",  "clear",       ScriptLibraryCosts::WorkKind::Entries },
    ScriptLibraryCosts::ChargedFunction { "table",  "clone",       ScriptLibraryCosts::WorkKind::Entries },
    ScriptLibraryCosts::ChargedFunction { "table",  "foreach",     ScriptLibraryCosts::WorkKind::Entries },
    ScriptLibraryCosts::ChargedFunction { "table",  "foreachi",    ScriptLibraryCosts::WorkKind::Entries },
    ScriptLibraryCosts::ChargedFunction { "table",  "sort",        ScriptLibraryCosts::WorkKind::Sort,              2 },
    ScriptLibraryCosts::ChargedFunction { "buffer", "tostring",    ScriptLibraryCosts::WorkKind::WholeText },
    ScriptLibraryCosts::ChargedFunction { "buffer", "fromstring",  ScriptLibraryCosts::WorkKind::WholeText },
    ScriptLibraryCosts::ChargedFunction { "buffer", "fill",        ScriptLibraryCosts::WorkKind::Count,             4, 1 },
    ScriptLibraryCosts::ChargedFunction { "buffer", "copy",        ScriptLibraryCosts::WorkKind::Count,             5, 3 },
    ScriptLibraryCosts::ChargedFunction { "buffer", "readstring",  ScriptLibraryCosts::WorkKind::Count,             3, 1 },
    ScriptLibraryCosts::ChargedFunction { "buffer", "writestring", ScriptLibraryCosts::WorkKind::Count,             4, 3 }
};

constinit const std::array<const char*, 5> ScriptLibraryCosts::disabledShortcuts { "string.sub", "table.unpack", "unpack", "tonumber", nullptr };

static double wholeTextWork(lua_State* state)
{
    const int argumentCount = lua_gettop(state);

    double length = 0.0;

    for (int index = 1; index <= argumentCount; ++index) {
        if (! lua_istable(state, index)) {
            length += lua_objlen(state, index);
        }
    }

    return length;
}

static double tailLength(lua_State* state, int startArgument)
{
    const double length = lua_objlen(state, 1);

    double start = 1.0;

    if (startArgument > 0 && lua_isnumber(state, startArgument)) {
        start = lua_tonumber(state, startArgument);
    }

    if (start < 0.0) {
        start += length + 1.0;
    }

    return std::clamp(length - start + 1.0, 0.0, length);
}

static bool rereadsText(std::string_view pattern)
{
    bool isEscaped = false;

    for (const char character : pattern) {
        const bool isDigit = character >= '0' && character <= '9';

        if (isEscaped && (character == 'b' || isDigit)) {
            return true;
        }

        isEscaped = character == '%' && ! isEscaped;
    }

    return false;
}

static double searchWork(lua_State* state, const ScriptLibraryCosts::ChargedFunction& charged)
{
    const double textLength    = tailLength(state, charged.firstArgument);
    const double patternLength = std::max(1, lua_objlen(state, 2));

    const bool isPlain = charged.secondArgument > 0 && lua_toboolean(state, charged.secondArgument);

    std::string_view pattern;

    if (! isPlain && lua_type(state, 2) == LUA_TSTRING) {
        pattern = { lua_tostring(state, 2), static_cast<std::size_t>(lua_objlen(state, 2)) };
    }

    if (rereadsText(pattern)) {
        return textLength * std::max(textLength, patternLength);
    }

    return textLength * patternLength;
}

static double rangeLength(lua_State* state, const ScriptLibraryCosts::ChargedFunction& charged)
{
    const double length = lua_objlen(state, 1);

    double first = luaL_optnumber(state, charged.firstArgument, 1.0);
    double last  = luaL_optnumber(state, charged.secondArgument, length);

    if (charged.work != ScriptLibraryCosts::WorkKind::TableRange) {
        if (first < 0.0) {
            first += length + 1.0;
        }

        if (last < 0.0) {
            last += length + 1.0;
        }

        first = std::max(first, 1.0);
        last  = std::min(last, length);
    }

    return std::max(0.0, last - first + 1.0);
}

static double entryPositions(lua_State* state)
{
    int position = 0;
    int visited  = 0;

    if (! lua_istable(state, 1)) {
        return 0.0;
    }

    while ((position = lua_rawiter(state, 1, position)) >= 0) {
        visited = position;

        lua_pop(state, 2);
    }

    return visited;
}

static double sortWork(lua_State* state, const ScriptLibraryCosts::ChargedFunction& charged)
{
    const double length = lua_objlen(state, 1);

    const bool comparesInLuau = lua_isfunction(state, charged.firstArgument) && ! lua_iscfunction(state, charged.firstArgument);

    if (comparesInLuau || length < 2.0) {
        return 0.0;
    }

    return length * std::log2(length) * ScriptRun::workPerStep;
}

static double workOf(lua_State* state, const ScriptLibraryCosts::ChargedFunction& charged)
{
    switch (charged.work) {
        case ScriptLibraryCosts::WorkKind::WholeText:  return wholeTextWork(state);
        case ScriptLibraryCosts::WorkKind::Search:     return searchWork(state, charged);
        case ScriptLibraryCosts::WorkKind::TextRange:  return rangeLength(state, charged);
        case ScriptLibraryCosts::WorkKind::TableRange: return rangeLength(state, charged);
        case ScriptLibraryCosts::WorkKind::Tail:       return tailLength(state, charged.firstArgument);
        case ScriptLibraryCosts::WorkKind::Entries:    return entryPositions(state);
        case ScriptLibraryCosts::WorkKind::Sort:       return sortWork(state, charged);

        case ScriptLibraryCosts::WorkKind::OptionalTextRange: {
            if (lua_isnoneornil(state, charged.secondArgument)) {
                return 1.0;
            }

            return rangeLength(state, charged);
        }

        case ScriptLibraryCosts::WorkKind::Shift: {
            if (lua_gettop(state) < charged.secondArgument) {
                return 0.0;
            }

            return tailLength(state, charged.firstArgument);
        }

        case ScriptLibraryCosts::WorkKind::Count: {
            const double wholeLength = lua_objlen(state, charged.secondArgument);
            const double count       = luaL_optnumber(state, charged.firstArgument, wholeLength);

            return std::max(0.0, count);
        }
    }

    return 0.0;
}

static int chargeThenCall(lua_State* state)
{
    const int position = lua_tointeger(state, lua_upvalueindex(2));

    const ScriptLibraryCosts::ChargedFunction& charged = chargedFunctions[static_cast<std::size_t>(position)];

    const lua_CFunction libraryFunction = lua_tocfunction(state, lua_upvalueindex(1));

    const double work = workOf(state, charged);

    ScriptRun::chargeWork(state, work);

    return libraryFunction(state);
}

void ScriptLibraryCosts::install(lua_State* state)
{
    int position = 0;

    for (const ChargedFunction& charged : chargedFunctions) {
        lua_getglobal(state, charged.library);
        lua_getfield(state, -1, charged.name);

        if (lua_iscfunction(state, -1)) {
            lua_pushinteger(state, position);
            lua_pushcclosure(state, &chargeThenCall, charged.name, 2);
            lua_setfield(state, -2, charged.name);
        }
        else {
            lua_pop(state, 1);
        }

        lua_pop(state, 1);

        ++position;
    }
}
