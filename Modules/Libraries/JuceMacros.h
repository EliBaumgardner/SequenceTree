#pragma once

#include <juce_core/system/juce_TargetPlatform.h>
#include <juce_core/system/juce_PlatformDefs.h>

/*
    JuceMacros gives a module unit JUCE's platform and assertion macros, such as JUCE_WINDOWS,
    JUCE_DEBUG and jassert. An import of SequenceTree.Libraries cannot carry them, because macros
    do not cross an import. The two JUCE headers define macros only; the names the macros expand
    to, such as juce::logAssertion, come from the import.
*/
