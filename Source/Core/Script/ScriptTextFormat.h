#pragma once

#include <cstdarg>
#include <cstddef>

/*
    ScriptTextFormat supplies Luau with number parsing and text formatting that can run on the
    audio thread. A fixed decimal point gives rules the same results in every locale and avoids
    waiting for the system's regional settings lock.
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
