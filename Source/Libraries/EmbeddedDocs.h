#pragma once

#include "SequenceTreeDocs.h"

/*
    EmbeddedDocs is the scripting guide compiled into the plugin: SequenceTreeDocs.h, which
    juce_add_binary_data writes into the build folder from Documentation/ScriptingLanguage.md,
    declares the guide's text and size in the SequenceTreeDocs namespace. ProjectWorkspaceSync
    writes that text into each project folder it sets up. The build compiles this header once as
    a header unit, and a file takes it with `import "Libraries/EmbeddedDocs.h";`.
*/
