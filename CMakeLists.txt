cmake_minimum_required(VERSION 3.28)

set(JUCEKIT_PATH "${CMAKE_CURRENT_SOURCE_DIR}/External/JuceKit" CACHE PATH "Checkout of JuceKit, whose Tools folder holds the build functions and toolchain this project uses and whose Core folder holds the module JuceKit.Core")

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE ${JUCEKIT_PATH}/Tools/Toolchain.cmake)
endif()

project(SequenceTree VERSION 1.0.0)

option(SEQUENCETREE_REALTIME_SANITIZER "Build everything with -fsanitize=realtime and assertions compiled out, and add SequenceTree_RealtimeTests; needs clang 20 or later, which JuceKit's Toolchain.cmake provides" OFF)

set(SEQUENCETREE_COPY_PLUGIN TRUE)

if(SEQUENCETREE_REALTIME_SANITIZER)
    add_compile_options(-fsanitize=realtime)
    add_compile_definitions(NDEBUG JUCE_DISABLE_ASSERTIONS=1 JUCE_LOG_CURRENT_ASSERTION=)
    add_link_options(-fsanitize=realtime)
    set(SEQUENCETREE_COPY_PLUGIN FALSE)
else()
    # JUCE hands a failed assertion to juce::Logger only with this definition, and the test main's
    # AssertionLog fails a test program from there. A Debug build checks assertions anyway, so the
    # definition changes only who writes the line. It stays out of the RealtimeSanitizer build,
    # where it would switch the assertions back on, and a machine that cannot meet one of JUCE's
    # assertions about the system, such as one with no MIDI sequencer, switches it off.
    option(SEQUENCETREE_LOG_ASSERTIONS "Fail a test program when JUCE reports a failed assertion" ON)

    if(SEQUENCETREE_LOG_ASSERTIONS)
        add_compile_definitions($<$<CONFIG:Debug>:JUCE_LOG_ASSERTIONS=1>)
    endif()
endif()

# In a Debug build libc++ checks an index into a span, array, vector or string and the value read
# from an optional, and stops the program on a wrong one instead of reading past it. This is the
# library's "extensive" set, which leaves the cost of every operation as it is. It is set before
# JUCE is added so that every file of the build agrees on it.
add_compile_definitions($<$<CONFIG:Debug>:_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_EXTENSIVE>)

# Enable scanning per module target below. Scanning third-party translation units would
# make the build search for module dependencies in JUCE, Luau and tlsf as well.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

add_subdirectory(External/JUCE)

include(${JUCEKIT_PATH}/Tools/JuceKit.cmake)

set(LUAU_BUILD_CLI   OFF CACHE BOOL "" FORCE)
set(LUAU_BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(External/Luau EXCLUDE_FROM_ALL)
target_compile_definitions(Luau.VM PUBLIC LUA_USE_LONGJMP=1)

set_target_properties(Luau.Common Luau.Ast Luau.Bytecode Luau.Compiler Luau.VM Luau.Inliner Luau.Config Luau.Analysis PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tlsf STATIC External/tlsf/tlsf.c)
target_include_directories(tlsf PUBLIC External/tlsf)
set_target_properties(tlsf PROPERTIES POSITION_INDEPENDENT_CODE ON)

jucekit_plugin(SequenceTree
        PRODUCT_NAME "SequenceTree"
        COMPANY_NAME "ArsNova"
        COPY_PLUGIN_AFTER_BUILD ${SEQUENCETREE_COPY_PLUGIN}
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        FORMATS AU VST3 Standalone
        PLUGIN_MANUFACTURER_CODE ARNV
        PLUGIN_CODE ST01
)

target_compile_definitions(SequenceTree PRIVATE JUCE_IGNORE_VST3_MISMATCHED_PARAMETER_ID_WARNING=1)
target_compile_options(SequenceTree PRIVATE ${JUCEKIT_WARNINGS})

target_compile_definitions(SequenceTree_Standalone PRIVATE JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)

juce_add_binary_data(SequenceTreeDocs
        HEADER_NAME SequenceTreeDocs.h
        NAMESPACE SequenceTreeDocs
        SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/Documentation/ScriptingLanguage.md
)

# The plugin target compiles JUCE once. The module libraries and their header units
# need the same plugin definitions or they can disagree with JUCE about the host
# interface. JuceKit.json gives those targets SequenceTreePluginDefinitions privately.
# Every build refuses a function marked nonblocking that calls one that may block, so a
# blocking call in audio code stops the build on the developer's machine. A build with
# AddressSanitizer is the one exception: there libc++ tells the sanitizer of each change to a
# container's size with a call the check cannot see into, so clear() and pop_back() on a vector
# read as calls that may block, and that build leaves the check out.
function(sequencetree_module target)
    jucekit_plugin_module(${target})
    if(NOT CMAKE_CXX_FLAGS MATCHES "-fsanitize=[^ ]*address")
        target_compile_options(${target} PRIVATE -Werror=function-effects)
    endif()
endfunction()
# Luau's VM writes every error message, lua_pushfstring and string.format with the C library's
# vsnprintf and snprintf, which lock the process's locale on macOS, so a script that faults or formats
# text during playback would take a lock on the audio thread. The VM alone is compiled with those two
# names pointed at SequenceTree's lock-free formatter (Source/Core/Script/ScriptTextFormat.cpp);
# Luau's own source is left unchanged. _FORTIFY_SOURCE is off for the VM because the fortified
# headers redefine vsnprintf and would undo the redirect in optimised builds.
add_library(SequenceTreeLuauFormat STATIC Source/Core/Script/ScriptTextFormat.cpp)
sequencetree_module(SequenceTreeLuauFormat)
target_link_libraries(SequenceTreeLuauFormat PRIVATE $<TARGET_NAME_IF_EXISTS:SequenceTreeStandard>)

target_compile_definitions(Luau.VM PRIVATE _FORTIFY_SOURCE=0)
target_link_libraries(Luau.VM PUBLIC SequenceTreeLuauFormat)

# strtod reads the locale's decimal point under the same lock on macOS, and under a host locale
# that writes a comma it stops at the point in "1.5". The VM (tonumber, arithmetic on text) and the
# parser (number literals) are compiled with strtod pointed at sequenceTreeNumber, which reads in
# the C locale without the lock.
if(APPLE)
    target_compile_definitions(Luau.VM  PRIVATE strtod=sequenceTreeNumber vsnprintf=sequenceTreeFormat snprintf=sequenceTreePrint)
    target_compile_definitions(Luau.Ast PRIVATE strtod=sequenceTreeNumber)
else()
    target_compile_definitions(Luau.VM PRIVATE SEQUENCETREE_LUAU_PRINT)
    set(number_header "${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/Script/ScriptTextFormat.h")
    foreach(target IN ITEMS Luau.VM Luau.Ast)
        target_compile_definitions(${target} PRIVATE SEQUENCETREE_LUAU_NUMBERS)
        if(MSVC)
            target_compile_options(${target} PRIVATE "/FI${number_header}")
        else()
            target_compile_options(${target} PRIVATE -include "${number_header}")
        endif()
    endforeach()
endif()
target_link_libraries(Luau.Ast PUBLIC SequenceTreeLuauFormat)


# JuceKit generates the primary interfaces from the partitions it finds. Keep the
# dependency list in JuceKit.json and the reasons for those boundaries in Documentation/Modules.md.
jucekit_project(SETUP sequencetree_module)

target_link_libraries(SequenceTree_Standalone PRIVATE SequenceTreeStandalone)

set(juce_modules
        juce::juce_core
        juce::juce_data_structures
        juce::juce_events
        juce::juce_graphics
        juce::juce_gui_basics
        juce::juce_gui_extra
        juce::juce_audio_basics
        juce::juce_audio_processors
        juce::juce_audio_devices
        juce::juce_audio_utils
)

jucekit_link_plugin(SequenceTree MODULES SequenceTreePlugin SequenceTreeEditor SequenceTreeProcessor JuceKitCore JUCE ${juce_modules})

jucekit_catch(${CMAKE_CURRENT_SOURCE_DIR}/External/Catch2)

jucekit_checks(ROOT ${CMAKE_CURRENT_SOURCE_DIR} HEADERS ${CMAKE_CURRENT_SOURCE_DIR}/Source ${CMAKE_CURRENT_SOURCE_DIR}/Tests)

file(GLOB_RECURSE unit_tests CONFIGURE_DEPENDS Tests/Unit/*.cpp)
file(GLOB_RECURSE editor_tests CONFIGURE_DEPENDS Tests/Integration/Editor/*.cpp)
file(GLOB_RECURSE processor_tests CONFIGURE_DEPENDS Tests/Integration/Processor/*.cpp)

set(test_fixtures SEQUENCETREE_TEST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/Tests/Fixtures")


jucekit_test(SequenceTree_Tests NO_JUCE SOURCES ${unit_tests} LIBRARIES SequenceTreeCoreTestSupport)

# Shared window tests need the real plugin editor, which only this test target links.
jucekit_test(SequenceTree_GraphTests
        SOURCES ${editor_tests} ${JUCEKIT_INTERFACE_TESTS}
        LIBRARIES SequenceTreeProgram SequenceTreeEditorTestSupport SequenceTreeCoreTestSupport SequenceTreePluginDefinitions
        DEFINITIONS ${test_fixtures}
)

# Linking without the editor catches window dependencies in the processor.
# Run midiport tests alone. They identify a new port by comparing device lists, and
# another processor opening a port at the same time would make the result ambiguous.
jucekit_test(SequenceTree_ProcessorTests
        SOURCES ${processor_tests} ${JUCEKIT_CORE_TESTS}
        LIBRARIES SequenceTreeProcessorTestSupport ${juce_modules} SequenceTreePluginDefinitions
        DEFINITIONS ${test_fixtures}
        ALONE midiport
)

if(SEQUENCETREE_REALTIME_SANITIZER)
    jucekit_test(SequenceTree_RealtimeTests
            SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/Tests/Realtime/ProcessBlockRealtimeTests.cpp
            LIBRARIES SequenceTreeProgram SequenceTreeProcessorTestSupport SequenceTreePluginDefinitions
    )
endif()
