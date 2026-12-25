module SequenceTree.Core:ScriptLibraryCosts;

import "Libraries/Scripting.h";
import std;

/*
    ScriptLibraryCosts charges Luau library operations against a playback rule's execution limit.
    Searching a string or sorting a table can take much longer than a single interpreter
    instruction. The charge reflects the size of the input so one large operation cannot bypass
    the limit.
*/

namespace ScriptLibraryCosts
{
    enum class WorkKind
    {
        WholeText,
        Search,
        TextRange,
        OptionalTextRange,
        TableRange,
        Tail,
        Shift,
        Count,
        Entries,
        Sort
    };

    struct ChargedFunction
    {
        const char* library = nullptr;
        const char* name    = nullptr;

        WorkKind work = WorkKind::WholeText;

        int firstArgument  = 0;
        int secondArgument = 0;
    };

    void install(lua_State* state);

    extern const std::array<const char*, 5> disabledShortcuts;
}
