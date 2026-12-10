
#pragma once

/*
    A way to tell the compiler "this call is safe on the audio thread, take my word for it". Audio
    thread functions are marked nonblocking, and with the realtime sanitizer build the compiler
    refuses any call inside them that it cannot prove never allocates, locks or waits. JUCE and the
    standard library mark almost nothing that way, so calls that are in fact safe, such as clearing
    a buffer or taking a slot in a lock-free queue, would stop the build.

    Wrapping one call turns that check off for that call alone and back on straight after it, so
    the rest of the function is still checked. It proves nothing: the compiler trusts the wrapper,
    so a wrapped call MUST be one known not to allocate or lock, or one guarded so it never does,
    such as a push into a vector that is first checked to have room. Other compilers have no such
    check and get the call unchanged.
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
