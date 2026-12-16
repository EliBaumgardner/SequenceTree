
#pragma once

/*
    TRUSTED_NONBLOCKING suppresses Clang's -Wfunction-effects warning around a call that the
    compiler cannot verify as safe for the audio thread. The macro leaves the call itself
    unchanged.

    Use the macro only after checking that the call cannot allocate memory, take a lock or wait on
    this path. For example, BoundedList::push checks the reserved capacity before adding an item.
*/

#if defined(__clang__)
#define TRUSTED_NONBLOCKING(...)                                         \
    _Pragma("clang diagnostic push")                                     \
    _Pragma("clang diagnostic ignored \"-Wunknown-warning-option\"")     \
    _Pragma("clang diagnostic ignored \"-Wfunction-effects\"")           \
    __VA_ARGS__                                                          \
    _Pragma("clang diagnostic pop")
#else
#define TRUSTED_NONBLOCKING(...) __VA_ARGS__
#endif
