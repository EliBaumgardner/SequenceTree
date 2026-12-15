#pragma once

#include <cstdarg>
#include <cstddef>

/*
    A printf-style formatter that never takes a lock or allocates, for Luau's VM. Luau writes every
    error message, lua_pushfstring and string.format with the C library's vsnprintf and snprintf,
    which on macOS lock the process's locale on every call, so a script that faults or formats text
    during playback would lock on the audio thread. The VM library alone is compiled with those two
    names pointed here (see CMakeLists.txt); Luau's own source is unchanged. It reads the same
    flags, widths, precisions and length modifiers, writes numbers through std::to_chars, which
    knows no locale, and keeps snprintf's contract: it never writes past the buffer, always ends
    the text, and returns the length the whole text would have had.

    It also reads numbers for Luau. The C library's strtod asks the process's locale for its
    decimal point under the same lock, so the strtod of Luau's VM and of its parser point
    at a reader fixed to the C locale: it takes no lock, and "1.5" reads the same whatever locale
    the host has set.

    Only Luau calls it; nothing in SequenceTree calls it directly.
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
