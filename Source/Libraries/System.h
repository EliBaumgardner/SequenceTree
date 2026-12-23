#pragma once

import std;

#if ! defined(_WIN32)
#include <fcntl.h>
#include <signal.h>
#include <sys/mman.h>
#include <unistd.h>
#endif

#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <xlocale.h>
#elif ! defined(_WIN32)
#include <locale.h>
#include <stdlib.h>
#include <string.h>
#endif

/*
    System is the operating system's own interfaces that SequenceTree calls directly rather than
    through JUCE: the POSIX calls on macOS and Linux, and CoreFoundation on macOS. ScriptMemoryPool
    uses mlock to keep its memory in RAM, and the script text formatter uses strtod_l to read
    numbers without taking the lock of the process's locale. The
    build compiles it once as a header unit, and a file takes it with
    `import "Libraries/System.h";`. SequenceTree.Core is given it, so every module and test built
    on Core may import it.
*/
