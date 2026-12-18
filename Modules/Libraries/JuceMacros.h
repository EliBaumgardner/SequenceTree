#pragma once

#include <juce_core/system/juce_TargetPlatform.h>
#include <juce_core/system/juce_PlatformDefs.h>

#if JUCE_IOS || JUCE_LINUX || JUCE_BSD
#include <signal.h>
#endif

/*
    JuceMacros gives a module unit JUCE's platform and assertion macros, such as JUCE_WINDOWS,
    JUCE_DEBUG and jassert. An import of SequenceTree.Libraries cannot carry them, because macros
    do not cross an import. The two JUCE headers define macros only; the names the macros expand
    to, such as juce::logAssertion, come from the import.

    On Linux a failed jassert stops the program in the debugger by calling ::kill with SIGTRAP.
    SIGTRAP is a macro and ::kill is a C function no module exports, so on the platforms where
    jassert expands to that call JuceMacros also includes <signal.h>, which declares both.
*/
