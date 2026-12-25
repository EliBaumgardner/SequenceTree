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
    Scripting.h supplies the Luau compiler and interpreter interfaces used to check and run
    traversal rules, along with the allocator for script memory. Importing this header as a unit
    makes Luau's C macros available to the C++ modules that need them.
*/
