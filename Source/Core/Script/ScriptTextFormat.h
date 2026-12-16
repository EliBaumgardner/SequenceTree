#pragma once

#include <cstdarg>
#include <cstddef>

/*
    SequenceTree supplies Luau with functions for formatting text and reading numbers during
    playback. The standard C functions can lock while consulting the system's regional settings.
    Waiting for that lock could delay the audio thread.

    CMakeLists.txt redirects Luau's calls to sequenceTreeFormat, sequenceTreePrint and
    sequenceTreeNumber. The number reader always treats a period as the decimal point.
*/

struct FormatSpec
{
    bool leftAlign = false;
    bool zeroPad   = false;
    bool plusSign  = false;
    bool spaceSign = false;
    bool alternate = false;

    int width     = 0;
    int precision = -1;

    char length     = ' ';
    char conversion = '\0';
};

struct FormatOutput
{
    char* buffer = nullptr;

    std::size_t size    = 0;
    std::size_t written = 0;
};

extern "C" int sequenceTreeFormat(char* buffer, std::size_t size, const char* format, va_list arguments);
extern "C" int sequenceTreePrint (char* buffer, std::size_t size, const char* format, ...);

extern "C" double sequenceTreeNumber(const char* text, char** end);

#if defined(SEQUENCETREE_LUAU_NUMBERS)
#include <cstdlib>
#include <stdlib.h>
#define strtod(text, end) sequenceTreeNumber(text, end)
#endif

#if defined(SEQUENCETREE_LUAU_PRINT)
#include <cstdio>
#include <stdio.h>
#define snprintf(...) sequenceTreePrint(__VA_ARGS__)
#define vsnprintf(...) sequenceTreeFormat(__VA_ARGS__)
#endif
