#pragma once

import std;

#include "lua.h"
#include "luacode.h"
#include "lualib.h"

#include "Luau/Ast.h"
#include "Luau/BuiltinDefinitions.h"
#include "Luau/BytecodeBuilder.h"
#include "Luau/Compiler.h"
#include "Luau/ConfigResolver.h"
#include "Luau/Error.h"
#include "Luau/FileResolver.h"
#include "Luau/Frontend.h"
#include "Luau/LinterConfig.h"
#include "Luau/Location.h"
#include "Luau/Parser.h"
#include "Luau/Scope.h"
#include "Luau/Type.h"
#include "Luau/TypeArena.h"

#include "tlsf.h"

/*
    Scripting is the libraries SequenceTree's traversal scripts run on: Luau's C interface (lua.h,
    whose stack operations such as lua_pop are macros), its compiler and type checker, and TLSF,
    the allocator through which ScriptMemoryPool gives each script's Luau state memory reserved
    before playback. The build compiles it once as a header unit, and a file takes it with
    `import "Libraries/Scripting.h";`. SequenceTree.Core is given it, so the modules built on Core
    and their tests may import it too.
*/
