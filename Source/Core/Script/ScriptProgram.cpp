#include "ScriptProgram.h"

ScriptProgram::~ScriptProgram()
{
    if (state != nullptr) {
        lua_close(state);
    }
}
