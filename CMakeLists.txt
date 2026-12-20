cmake_minimum_required(VERSION 3.28)

set(ARSNOVA_PATH "${CMAKE_CURRENT_SOURCE_DIR}/External/ArsNova" CACHE PATH "Checkout of the ArsNova library, whose CMake folder holds the build functions and toolchain this project uses")

if(CMAKE_HOST_APPLE AND NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE ${ARSNOVA_PATH}/CMake/LLVMToolchain.cmake)
endif()

project(SequenceTree VERSION 1.0.0)

option(SEQUENCETREE_HOST_TEST_PORT_IN_RELEASE "Build HostTestPort, the local socket a test program uses to inspect and load the plugin's state inside a host, into release configurations as well as Debug; never for a build that is shipped" OFF)
option(SEQUENCETREE_REALTIME_SANITIZER "Build everything with -fsanitize=realtime and assertions compiled out, fail the build when a function the audio thread reaches may block, and add SequenceTree_RealtimeTests; needs clang 20 or later, which ArsNova's LLVMToolchain.cmake provides" OFF)

set(SEQUENCETREE_COPY_PLUGIN TRUE)

if(SEQUENCETREE_REALTIME_SANITIZER)
    add_compile_options(-fsanitize=realtime)
    add_compile_definitions(NDEBUG JUCE_DISABLE_ASSERTIONS=1 JUCE_LOG_CURRENT_ASSERTION=)
    add_link_options(-fsanitize=realtime)
    set(SEQUENCETREE_COPY_PLUGIN FALSE)
endif()

# Only SequenceTree's own targets are scanned for module imports; JUCE, ArsNova, Luau and tlsf
# are plain headers and sources.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# Add JUCEIO
add_subdirectory(External/JUCE)

add_subdirectory(${ARSNOVA_PATH} ${CMAKE_CURRENT_BINARY_DIR}/ArsNova)

set(LUAU_BUILD_CLI   OFF CACHE BOOL "" FORCE)
set(LUAU_BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(External/Luau EXCLUDE_FROM_ALL)
target_compile_definitions(Luau.VM PUBLIC LUA_USE_LONGJMP=1)

set_target_properties(Luau.Common Luau.Ast Luau.Bytecode Luau.Compiler Luau.VM Luau.Inliner Luau.Config Luau.Analysis PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tlsf STATIC External/tlsf/tlsf.c)
target_include_directories(tlsf PUBLIC External/tlsf)
set_target_properties(tlsf PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_plugin(SequenceTree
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

target_compile_features(SequenceTree PUBLIC cxx_std_23)

target_compile_definitions(SequenceTree PRIVATE
        JUCE_IGNORE_VST3_MISMATCHED_PARAMETER_ID_WARNING=1
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_compile_definitions(SequenceTree PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_compile_definitions(SequenceTree_Standalone PRIVATE JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)

juce_add_binary_data(SequenceTreeDocs
        HEADER_NAME SequenceTreeDocs.h
        NAMESPACE SequenceTreeDocs
        SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/Documentation/ScriptingLanguage.md
)

# Each folder under Source/ is one C++20 named module and one static library: SequenceTree.Core
# (SequenceTreeCore), SequenceTree.Processor (SequenceTreeProcessor), SequenceTree.Editor
# (SequenceTreeEditor) and SequenceTree.Plugin (SequenceTreePlugin). arsnova_module finds a
# module's files by their module line: its .cppm files are its interface and its .cpp files are
# implementation units, and the primary interface (<Module>.cppm) re-exports every interface
# partition through the generated partition :Exports. A library can import only the modules it
# links, and it links only the layers below it, so the compiler refuses an import against the
# direction. The project's include path holds Source/ for the header units and the two headers that
# carry macros (Core/TrustedNonblocking.h, Core/Script/ScriptTextFormat.h). Clang writes each
# interface's compiled form (its BMI) reduced to what importers can reach (-fmodules-reduced-bmi):
# a full BMI carries every declaration its global module fragment included, and writing one that
# imports dozens of such BMIs takes minutes.
#
# JUCE and ArsNovaUI are compiled once, into the plugin target, as JUCE requires. The module
# libraries and header units therefore take JUCE's and ArsNovaUI's headers from
# SequenceTreeLibraryHeaders, which carries no source, and compile with the plugin target's
# definitions, so every file sees the same JucePlugin_ settings as the JUCE code it links against.
set(plugin_definitions $<TARGET_GENEX_EVAL:SequenceTree,$<TARGET_PROPERTY:SequenceTree,COMPILE_DEFINITIONS>>)

function(sequencetree_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wno-unused-parameter)
    endif()
endfunction()

function(sequencetree_module target)
    target_compile_features(${target} PUBLIC cxx_std_23)
    target_include_directories(${target} PUBLIC ${PROJECT_SOURCE_DIR}/Source)
    set_target_properties(${target} PROPERTIES CXX_SCAN_FOR_MODULES ON POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
    sequencetree_warnings(${target})
    target_compile_options(${target} PRIVATE $<$<CXX_COMPILER_ID:Clang>:-fmodules-reduced-bmi>)
    target_link_libraries(${target} PRIVATE juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)
    if(SEQUENCETREE_REALTIME_SANITIZER)
        target_compile_options(${target} PRIVATE -Werror=function-effects)
    endif()
endfunction()

function(sequencetree_juce_module target)
    sequencetree_module(${target})
    target_compile_definitions(${target} PRIVATE ${plugin_definitions})
endfunction()

sequencetree_warnings(SequenceTree)

# Luau's VM writes every error message, lua_pushfstring and string.format with the C library's
# vsnprintf and snprintf, which lock the process's locale on macOS, so a script that faults or formats
# text during playback would take a lock on the audio thread. The VM alone is compiled with those two
# names pointed at SequenceTree's lock-free formatter (Source/Core/Script/ScriptTextFormat.cpp);
# Luau's own source is left unchanged. _FORTIFY_SOURCE is off for the VM because the fortified
# headers redefine vsnprintf and would undo the redirect in optimised builds.
add_library(SequenceTreeLuauFormat STATIC Source/Core/Script/ScriptTextFormat.cpp)
target_compile_features(SequenceTreeLuauFormat PRIVATE cxx_std_23)
target_include_directories(SequenceTreeLuauFormat PRIVATE Source)
set_target_properties(SequenceTreeLuauFormat PROPERTIES POSITION_INDEPENDENT_CODE ON)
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

# std: the C++ standard library's own module, which every unit takes with `import std;` instead of
# including the standard headers. arsnova_standard_library builds it from the source the C++
# library ships, named by CMAKE_CXX_STDLIB_MODULES_JSON, which ArsNova's LLVMToolchain.cmake sets
# on macOS and a build with another toolchain passes on the command line. The header units import it
# too, so the standard declarations their JUCE headers reach are the module's. Every module library
# links it through SequenceTreeCore.
arsnova_standard_library(SequenceTreeStandard SETUP sequencetree_module)

# SequenceTree.Core: the graph model, the script compiler and runtime, and one walk through a
# graph. It uses no JUCE.
arsnova_module(SequenceTreeCore MODULE SequenceTree.Core DIRECTORY Source/Core SETUP sequencetree_module)
target_link_libraries(SequenceTreeCore PUBLIC $<TARGET_NAME_IF_EXISTS:SequenceTreeStandard> Luau.VM Luau.Compiler Luau.Ast tlsf PRIVATE Luau.Analysis Luau.Config)

# JuceProcessor.h and JuceInterface.h in Source/Libraries are JUCE and ArsNovaUI as two header
# units, each compiled once and imported with `import "Libraries/JuceProcessor.h";`. An import
# carries the headers' macros and internal constants as well as their declarations, which a named
# module cannot. JuceProcessor holds what the processor may use; JuceInterface imports it and adds
# JUCE's interface modules and ArsNovaUI. A target compiles its files with the units it is given,
# so a processor file that imports JuceInterface fails to find it.
add_library(SequenceTreeLibraryHeaders INTERFACE)
target_include_directories(SequenceTreeLibraryHeaders INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/External/JUCE/modules $<TARGET_PROPERTY:ArsNovaUI,INTERFACE_INCLUDE_DIRECTORIES>)

arsnova_header_unit(SequenceTreeProcessorUnit HEADER Source/Libraries/JuceProcessor.h LINK SequenceTreeLibraryHeaders SETUP sequencetree_juce_module)
arsnova_header_unit(SequenceTreeInterfaceUnit HEADER Source/Libraries/JuceInterface.h IMPORTS SequenceTreeProcessorUnit LINK SequenceTreeLibraryHeaders SETUP sequencetree_juce_module)

# SequenceTree.Processor: the plugin instance without its editor - the saved document, the audio
# model, playback and the output channels.
arsnova_module(SequenceTreeProcessor MODULE SequenceTree.Processor DIRECTORY Source/Processor EXCLUDE Source/Processor/HostTestPort.cpp UNITS SequenceTreeProcessorUnit SETUP sequencetree_juce_module)
target_link_libraries(SequenceTreeProcessor PUBLIC SequenceTreeCore SequenceTreeLibraryHeaders PRIVATE SequenceTreeDocs)

# HostTestPort is test machinery: a Debug build outside Windows, or a release build configured with
# SEQUENCETREE_HOST_TEST_PORT_IN_RELEASE, compiles HostTestPort.cpp and gives the processor its
# hostTestPort member. Every other build leaves both out, so a shipped plugin carries no socket that
# could read or replace its state. SEQUENCETREE_HOST_TEST_PORT is 1 or 0 to match.
set(host_test_port $<AND:$<NOT:$<PLATFORM_ID:Windows>>,$<OR:$<CONFIG:Debug>,$<BOOL:${SEQUENCETREE_HOST_TEST_PORT_IN_RELEASE}>>>)
target_sources(SequenceTreeProcessor PRIVATE $<${host_test_port}:${CMAKE_CURRENT_SOURCE_DIR}/Source/Processor/HostTestPort.cpp>)
target_compile_definitions(SequenceTreeProcessor PRIVATE SEQUENCETREE_HOST_TEST_PORT=${host_test_port})

# SequenceTree.Editor: the plugin window - the canvas, its gestures, the bars, menus and panes.
arsnova_module(SequenceTreeEditor MODULE SequenceTree.Editor DIRECTORY Source/Editor UNITS SequenceTreeInterfaceUnit SETUP sequencetree_juce_module)
target_link_libraries(SequenceTreeEditor PUBLIC SequenceTreeProcessor)

# SequenceTree.Plugin: SequenceTreePlugin and createPluginFilter, the one module that imports both
# the processor and the editor. The standalone application's window is plain JUCE code compiled
# into the standalone wrapper.
arsnova_module(SequenceTreePlugin MODULE SequenceTree.Plugin DIRECTORY Source/Plugin UNITS SequenceTreeInterfaceUnit SETUP sequencetree_juce_module)
target_link_libraries(SequenceTreePlugin PUBLIC SequenceTreeEditor)

target_sources(SequenceTree_Standalone PRIVATE
        Source/Plugin/Standalone/StandaloneApp.cpp
        Source/Plugin/Standalone/StandaloneWindow.cpp
)
set_target_properties(SequenceTree_Standalone PROPERTIES CXX_SCAN_FOR_MODULES ON)
target_link_libraries(SequenceTree_Standalone PRIVATE SequenceTreeEditor)

target_link_libraries(SequenceTree PRIVATE
        juce::juce_core
        juce::juce_data_structures
        juce::juce_events
        juce::juce_graphics
        juce::juce_gui_basics
        juce::juce_audio_basics
        juce::juce_audio_processors
        juce::juce_audio_devices
        juce::juce_audio_utils
        ArsNovaUI
        SequenceTreePlugin
        PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
)

# plugin_libraries is what a program links to get the plugin. The module libraries call the JUCE
# and ArsNovaUI code compiled into the plugin target, and the plugin target is listed before them
# on a link line. A linker that reads each static library once, as GNU ld does, then misses the
# ArsNovaUI files only a module library uses, so where CMake can ask for it the four libraries are
# read as one group, again and again until nothing new is found. Apple's linker already reads them
# that way, and there plugin_libraries is the plugin target alone.
set(plugin_libraries SequenceTree)
if(CMAKE_LINK_GROUP_USING_RESCAN_SUPPORTED OR CMAKE_CXX_LINK_GROUP_USING_RESCAN_SUPPORTED)
    set(plugin_libraries "$<LINK_GROUP:RESCAN,SequenceTree,SequenceTreePlugin,SequenceTreeEditor,SequenceTreeProcessor>")
endif()

foreach(format IN ITEMS AU VST3 Standalone)
    if(TARGET SequenceTree_${format})
        target_link_libraries(SequenceTree_${format} PRIVATE ${plugin_libraries})
    endif()
endforeach()

add_subdirectory(External/Catch2)
list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/External/Catch2/extras)
include(Catch)
enable_testing()

arsnova_checks(LAYERS ${CMAKE_CURRENT_SOURCE_DIR}/CMake/layers.json ROOT ${CMAKE_CURRENT_SOURCE_DIR} HEADERS ${CMAKE_CURRENT_SOURCE_DIR}/Source ${CMAKE_CURRENT_SOURCE_DIR}/Tests)

# Setup more than one test file uses is three modules beside the tests, one per layer under test:
# SequenceTree.CoreTestSupport, SequenceTree.ProcessorTestSupport and SequenceTree.EditorTestSupport.
arsnova_module(SequenceTreeCoreTestSupport MODULE SequenceTree.CoreTestSupport DIRECTORY Tests/Support SETUP sequencetree_module)
target_link_libraries(SequenceTreeCoreTestSupport PUBLIC SequenceTreeCore Catch2::Catch2)

arsnova_module(SequenceTreeProcessorTestSupport MODULE SequenceTree.ProcessorTestSupport DIRECTORY Tests/Support UNITS SequenceTreeProcessorUnit SETUP sequencetree_juce_module)
target_link_libraries(SequenceTreeProcessorTestSupport PUBLIC SequenceTreeProcessor Catch2::Catch2)

arsnova_module(SequenceTreeEditorTestSupport MODULE SequenceTree.EditorTestSupport DIRECTORY Tests/Support UNITS SequenceTreeInterfaceUnit SETUP sequencetree_juce_module)
target_link_libraries(SequenceTreeEditorTestSupport PUBLIC SequenceTreePlugin SequenceTreeProcessorTestSupport)

function(sequencetree_test target)
    sequencetree_warnings(${target})
    target_compile_features(${target} PRIVATE cxx_std_23)
    set_target_properties(${target} PROPERTIES CXX_SCAN_FOR_MODULES ON POSITION_INDEPENDENT_CODE ON)
    target_link_libraries(${target} PRIVATE juce::juce_recommended_config_flags)
endfunction()

file(GLOB_RECURSE unit_tests CONFIGURE_DEPENDS Tests/Unit/*.cpp)
add_executable(SequenceTree_Tests ${unit_tests})
sequencetree_test(SequenceTree_Tests)
target_link_libraries(SequenceTree_Tests PRIVATE SequenceTreeCoreTestSupport Catch2::Catch2WithMain)

catch_discover_tests(SequenceTree_Tests)

set(canvas_settings_tests ${CMAKE_CURRENT_SOURCE_DIR}/Tests/Integration/Processor/Document/Graph/CanvasSettingsTests.cpp)
set(host_test_port_tests ${CMAKE_CURRENT_SOURCE_DIR}/Tests/Integration/Processor/HostTestPortTests.cpp)
set(test_main ${CMAKE_CURRENT_SOURCE_DIR}/Tests/Support/JuceTestMain.cpp)

file(GLOB_RECURSE editor_tests CONFIGURE_DEPENDS Tests/Integration/Editor/*.cpp)
file(GLOB_RECURSE processor_tests CONFIGURE_DEPENDS Tests/Integration/Processor/*.cpp)
list(REMOVE_ITEM processor_tests ${canvas_settings_tests} ${host_test_port_tests})

add_executable(SequenceTree_GraphTests ${test_main} ${editor_tests} ${canvas_settings_tests})
sequencetree_test(SequenceTree_GraphTests)
arsnova_use_units(SequenceTree_GraphTests UNITS SequenceTreeInterfaceUnit)
target_compile_definitions(SequenceTree_GraphTests PRIVATE ${plugin_definitions} SEQUENCETREE_TEST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/Tests/Fixtures")
target_link_libraries(SequenceTree_GraphTests PRIVATE ${plugin_libraries} SequenceTreeEditorTestSupport SequenceTreeCoreTestSupport ArsNovaUIVterm Catch2::Catch2)

catch_discover_tests(SequenceTree_GraphTests DISCOVERY_MODE PRE_TEST)

# Links the processor without the editor or the rest of ArsNovaUI, so any use of either fails to
# link. JUCE is compiled into this program with the plugin target's definitions, and the two
# ArsNovaUI identifier files the document schema uses are its only ArsNovaUI code.
add_executable(SequenceTree_ProcessorTests
        ${test_main}
        ${processor_tests}
        ${ARSNOVA_PATH}/ArsNovaUI/Canvas/CanvasIdentifiers.cpp
        ${ARSNOVA_PATH}/ArsNovaUI/Theme/InterfaceIdentifiers.cpp
        $<${host_test_port}:${host_test_port_tests}>
)
sequencetree_test(SequenceTree_ProcessorTests)
arsnova_use_units(SequenceTree_ProcessorTests UNITS SequenceTreeInterfaceUnit SOURCES ${test_main} ${processor_tests} ${host_test_port_tests})
target_compile_definitions(SequenceTree_ProcessorTests PRIVATE ${plugin_definitions} SEQUENCETREE_TEST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/Tests/Fixtures")
target_link_libraries(SequenceTree_ProcessorTests PRIVATE
        SequenceTreeProcessorTestSupport
        juce::juce_core
        juce::juce_data_structures
        juce::juce_events
        juce::juce_graphics
        juce::juce_gui_basics
        juce::juce_audio_basics
        juce::juce_audio_processors
        juce::juce_audio_devices
        juce::juce_audio_utils
        Catch2::Catch2
)

# A [midiport] test finds its virtual MIDI port as the one port that appeared after it created it,
# and every processor another test builds opens a port of its own, so those tests run alone. They
# carry the midiport label because they depend on the system's MIDI server, which on a CI runner
# sometimes refuses to create a MIDI client; CI reruns only those tests when that happens.
catch_discover_tests(SequenceTree_ProcessorTests TEST_SPEC "~[midiport]" DISCOVERY_MODE PRE_TEST)
catch_discover_tests(SequenceTree_ProcessorTests TEST_SPEC "[midiport]" DISCOVERY_MODE PRE_TEST PROPERTIES RUN_SERIAL TRUE LABELS midiport)

if(SEQUENCETREE_REALTIME_SANITIZER)
    add_executable(SequenceTree_RealtimeTests
            Tests/Support/JuceTestMain.cpp
            Tests/Realtime/ProcessBlockRealtimeTests.cpp
    )
    sequencetree_test(SequenceTree_RealtimeTests)
    arsnova_use_units(SequenceTree_RealtimeTests UNITS SequenceTreeInterfaceUnit)
    target_compile_definitions(SequenceTree_RealtimeTests PRIVATE ${plugin_definitions})
    target_link_libraries(SequenceTree_RealtimeTests PRIVATE ${plugin_libraries} SequenceTreeProcessorTestSupport ArsNovaUIVterm Catch2::Catch2)

    catch_discover_tests(SequenceTree_RealtimeTests DISCOVERY_MODE PRE_TEST)
endif()
