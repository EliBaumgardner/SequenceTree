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
    through JUCE: on macOS and Linux the POSIX calls (mlock, which keeps ScriptMemoryPool's memory
    in RAM, getpid, which names the host test port's process, the file and signal calls of the
    terminal tests, newlocale and strtod_l, through which the script text formatter reads numbers
    in the C locale without the process locale's lock, and strnlen, with which it measures text up
    to a precision), and on macOS CoreFoundation, whose run loop the virtual MIDI tests drive. The
    build compiles it once as a header unit, and a file takes it with
    `import "Libraries/System.h";`. SequenceTree.Core is given it, so every module and test built
    on Core may import it.
*/
