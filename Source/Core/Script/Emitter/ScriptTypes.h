#pragma once

#include "Core/Script/RTScript.h"
#include "Core/Script/ScriptSyntaxTree.h"

/*
    The rules the script language's value types follow, as the emitter checks and converts them.
    An int, a float, a double and a bool all count as numbers: two numbers combine to the wider one,
    a double over a float over an int, with a bool combining as an int, and a node or a missing
    value combines with nothing. The same rules give the kind of number the audio thread's
    instructions work in and the words an error message uses to name a type.

    They keep no state, so they are plain functions rather than a class.
*/

namespace ScriptTypes
{
    ValueType commonType(ValueType left, ValueType right);

    ScriptNumber numberKind(ValueType type);

    const char* typeName(ValueType type);
}
