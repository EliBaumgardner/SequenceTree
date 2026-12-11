#include "ScriptProgram.h"

ScriptProgram::~ScriptProgram()
{
    lua_close(state);
}
