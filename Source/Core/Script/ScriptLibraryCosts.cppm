module SequenceTree.Core:ScriptLibraryCosts;

import "Libraries/Scripting.h";
import std;

/*
    A Luau library function can do a great deal of work in one call, such as searching a long text.
    ScriptLibraryCosts::install replaces the library functions whose work grows with their input.
    Each replacement first charges that work to the step budget of the running call, through
    ScriptRun::chargeWork, and then calls the original. A call that cannot afford the work stops
    with the same fault as an endless loop, before the audio thread has done any of it.

    The Luau compiler runs some library functions through a shortcut that would skip the charge.
    checkTraversalScript passes ScriptLibraryCosts::disabledShortcuts to the compiler to turn those
    shortcuts off.

    ScriptBindings::install calls ScriptLibraryCosts::install on the message thread while a script
    is compiled. The replacements then run on whichever thread runs the script.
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
