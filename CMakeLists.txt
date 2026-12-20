cmake_minimum_required(VERSION 3.28)

if(CMAKE_HOST_APPLE AND NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE ${CMAKE_CURRENT_SOURCE_DIR}/cmake/LLVMToolchain.cmake)
endif()

project(SequenceTree VERSION 1.0.0)

option(SEQUENCETREE_HOST_TEST_PORT_IN_RELEASE "Build HostTestPort, the local socket a test program uses to inspect and load the plugin's state inside a host, into release configurations as well as Debug; never for a build that is shipped" OFF)
option(SEQUENCETREE_REALTIME_SANITIZER "Build everything with -fsanitize=realtime and assertions compiled out, fail the build when a function the audio thread reaches may block, and add SequenceTree_RealtimeTests; needs clang 20 or later, which cmake/LLVMToolchain.cmake provides" OFF)

set(SEQUENCETREE_COPY_PLUGIN TRUE)

if(SEQUENCETREE_REALTIME_SANITIZER)
    add_compile_options(-fsanitize=realtime)
    add_compile_definitions(NDEBUG JUCE_DISABLE_ASSERTIONS=1 JUCE_LOG_CURRENT_ASSERTION=)
    add_link_options(-fsanitize=realtime)
    set(SEQUENCETREE_COPY_PLUGIN FALSE)
endif()

# Only SequenceTree's own targets are scanned for module imports; JUCE, ArsNovaUI, Luau and tlsf
# are plain headers and sources.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# Add JUCEIO
add_subdirectory(External/JUCE)

set(ARSNOVAUI_PATH "${CMAKE_CURRENT_SOURCE_DIR}/External/ArsNovaUI" CACHE PATH "Checkout of the ArsNovaUI library")
add_subdirectory(${ARSNOVAUI_PATH} ${CMAKE_CURRENT_BINARY_DIR}/ArsNovaUI)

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
# (SequenceTreeEditor) and SequenceTree.Plugin (SequenceTreePlugin). A module's .cppm files are
# its interface, listed in the library's CXX_MODULES file set, and the primary interface
# (<Module>.cppm) re-exports them; its .cpp files are implementation units. A library can import
# only the modules it links, and it links only the layers below it, so the compiler refuses an
# import against the direction. The project's include path holds Source/ for the two headers that
# carry macros (Core/TrustedNonblocking.h, Core/Script/ScriptTextFormat.h), since macros never
# cross an import. Clang writes each interface's compiled form (its BMI) reduced to what importers
# can reach (-fmodules-reduced-bmi): a full BMI carries every JUCE declaration its global module
# fragment included, and writing one that imports dozens of such BMIs takes minutes.
#
# JUCE and ArsNovaUI are compiled once, into the plugin target, as JUCE requires. The module
# libraries therefore take JUCE's headers from SequenceTreeJuceHeaders, which carries no JUCE
# source, and compile with the plugin target's definitions, so every file sees the same JucePlugin_
# settings as the JUCE code it links against.
set(plugin_definitions $<TARGET_GENEX_EVAL:SequenceTree,$<TARGET_PROPERTY:SequenceTree,COMPILE_DEFINITIONS>>)

add_library(SequenceTreeJuceHeaders INTERFACE)
target_include_directories(SequenceTreeJuceHeaders INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/External/JUCE/modules)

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
# including the standard headers. A C++ library ships the module as source, to be compiled with the
# project's flags, and a file beside the library that says where the source is.
# CMAKE_CXX_STDLIB_MODULES_JSON is that file: cmake/LLVMToolchain.cmake sets it on macOS, and a
# build with another toolchain passes it on the command line. CMake 4.5 and later build the module
# themselves for every target that scans for modules, and a second module named std beside theirs
# fails the build, so SequenceTreeStandard is built only by older CMake. Every module library links
# it through SequenceTreeCore.
if(CMAKE_VERSION VERSION_LESS 4.5)
    if(NOT EXISTS "${CMAKE_CXX_STDLIB_MODULES_JSON}")
        message(FATAL_ERROR "Set CMAKE_CXX_STDLIB_MODULES_JSON to the C++ library's libc++.modules.json; `import std;` is built from the source it names.")
    endif()

    cmake_path(GET CMAKE_CXX_STDLIB_MODULES_JSON PARENT_PATH standard_library_directory)
    file(READ "${CMAKE_CXX_STDLIB_MODULES_JSON}" standard_manifest)

    string(JSON standard_source  GET "${standard_manifest}" modules 0 source-path)
    string(JSON standard_include GET "${standard_manifest}" modules 0 local-arguments system-include-directories 0)

    cmake_path(ABSOLUTE_PATH standard_source  BASE_DIRECTORY "${standard_library_directory}" NORMALIZE)
    cmake_path(ABSOLUTE_PATH standard_include BASE_DIRECTORY "${standard_library_directory}" NORMALIZE)

    add_library(SequenceTreeStandard STATIC)
    target_sources(SequenceTreeStandard
            PUBLIC FILE_SET CXX_MODULES BASE_DIRS "${standard_include}" FILES
            "${standard_source}"
    )
    target_include_directories(SequenceTreeStandard SYSTEM PRIVATE "${standard_include}")
    sequencetree_module(SequenceTreeStandard)
    target_compile_options(SequenceTreeStandard PRIVATE -Wno-reserved-module-identifier)
endif()

# SequenceTree.Core: the graph model, the script compiler and runtime, and one walk through a
# graph. It uses no JUCE.
add_library(SequenceTreeCore STATIC)
target_sources(SequenceTreeCore
        PRIVATE
        Source/Core/Script/ScriptBindings.cpp
        Source/Core/Script/ScriptCompiler.cpp
        Source/Core/Script/ScriptDeclarations.cpp
        Source/Core/Script/ScriptMemoryPool.cpp
        Source/Core/Script/ScriptProgram.cpp
        Source/Core/Script/ScriptRun.cpp
        Source/Core/Script/ScriptTypeChecker.cpp
        Source/Core/Traversal/ChildSelector.cpp
        Source/Core/Traversal/Choice/NodeRowSlab.cpp
        Source/Core/Traversal/Choice/NodeStateTable.cpp
        Source/Core/Traversal/Choice/TraversalRule.cpp
        Source/Core/Traversal/Choice/WeightedPick.cpp
        Source/Core/Traversal/ModulatorWalk.cpp
        Source/Core/Traversal/TraversalLogic.cpp
        Source/Core/Traversal/TraversalPool.cpp
        PUBLIC FILE_SET CXX_MODULES BASE_DIRS Source/Core FILES
        Source/Core/BoundedList.cppm
        Source/Core/Core.cppm
        Source/Core/Model/ArrowInfo.cppm
        Source/Core/Model/EnumArray.cppm
        Source/Core/Model/GraphSnapshot.cppm
        Source/Core/Model/NodeInfo.cppm
        Source/Core/Model/OrnamentInfo.cppm
        Source/Core/Model/TraversalInfo.cppm
        Source/Core/Script/ScriptBindings.cppm
        Source/Core/Script/ScriptCompiler.cppm
        Source/Core/Script/ScriptDeclarations.cppm
        Source/Core/Script/ScriptDiagnostics.cppm
        Source/Core/Script/ScriptFault.cppm
        Source/Core/Script/ScriptMemoryPool.cppm
        Source/Core/Script/ScriptProgram.cppm
        Source/Core/Script/ScriptRun.cppm
        Source/Core/Script/ScriptTypeChecker.cppm
        Source/Core/Traversal/ChildSelector.cppm
        Source/Core/Traversal/Choice/NodeRowSlab.cppm
        Source/Core/Traversal/Choice/NodeStateTable.cppm
        Source/Core/Traversal/Choice/TraversalRule.cppm
        Source/Core/Traversal/Choice/WeightedPick.cppm
        Source/Core/Traversal/ModulatorWalk.cppm
        Source/Core/Traversal/TraversalLogic.cppm
        Source/Core/Traversal/TraversalPool.cppm
)
sequencetree_module(SequenceTreeCore)
target_link_libraries(SequenceTreeCore PUBLIC $<TARGET_NAME_IF_EXISTS:SequenceTreeStandard> Luau.VM Luau.Compiler Luau.Ast tlsf PRIVATE Luau.Analysis Luau.Config)

# SequenceTree.Libraries and SequenceTree.Interface: JUCE and ArsNovaUI as two modules, written by
# cmake/GenerateLibraryModules.py. A partition that included JUCE in its global module fragment
# carried its own copy of JUCE's declarations, and every importer had to load and merge all of
# them; each partition imports one of these modules instead, so the headers are parsed once.
# Libraries holds what the processor may use, Interface adds JUCE's interface modules and ArsNovaUI.
add_library(SequenceTreeLibraries STATIC)
target_sources(SequenceTreeLibraries
        PUBLIC FILE_SET CXX_MODULES BASE_DIRS Source/Libraries FILES
        Source/Libraries/Libraries.cppm
)
sequencetree_juce_module(SequenceTreeLibraries)
target_include_directories(SequenceTreeLibraries PUBLIC ${ARSNOVAUI_PATH})
target_link_libraries(SequenceTreeLibraries PUBLIC SequenceTreeJuceHeaders)

add_library(SequenceTreeInterface STATIC)
target_sources(SequenceTreeInterface
        PUBLIC FILE_SET CXX_MODULES BASE_DIRS Source/Libraries/Interface FILES
        Source/Libraries/Interface/Interface.cppm
)
sequencetree_juce_module(SequenceTreeInterface)
target_include_directories(SequenceTreeInterface PUBLIC $<TARGET_PROPERTY:ArsNovaUI,INTERFACE_INCLUDE_DIRECTORIES>)
target_link_libraries(SequenceTreeInterface PUBLIC SequenceTreeLibraries)

# SequenceTree.Processor: the plugin instance without its editor - the saved document, the audio
# model, playback and the output channels.
add_library(SequenceTreeProcessor STATIC)
target_sources(SequenceTreeProcessor
        PRIVATE
        Source/Processor/AudioModel/AudioSnapshotPublisher.cpp
        Source/Processor/AudioModel/RTGraphBuilder.cpp
        Source/Processor/AudioModel/RTGraphConverter.cpp
        Source/Processor/Channels/AudioUIBridge.cpp
        Source/Processor/Channels/ConsoleTextRing.cpp
        Source/Processor/Channels/VirtualMidiOutput.cpp
        Source/Processor/Document/Graph/ArrowBindingOps.cpp
        Source/Processor/Document/Graph/Clipboard.cpp
        Source/Processor/Document/Graph/EncapsulationOps.cpp
        Source/Processor/Document/Graph/GraphState.cpp
        Source/Processor/Document/Graph/NodeFactory.cpp
        Source/Processor/Document/Graph/TraversalState.cpp
        Source/Processor/Document/Ornaments/OrnamentFigure.cpp
        Source/Processor/Document/Ornaments/OrnamentLibraries.cpp
        Source/Processor/Document/Ornaments/OrnamentSymbol.cpp
        Source/Processor/Document/Ornaments/PublishedLibraries.cpp
        Source/Processor/Document/PluginDocument.cpp
        Source/Processor/Document/RecentPatches.cpp
        Source/Processor/Document/Rules/ProjectWorkspaceSync.cpp
        Source/Processor/Document/Rules/TraversalRuleState.cpp
        Source/Processor/Document/Rules/WorkspaceDirectory.cpp
        Source/Processor/Document/Schema/StateJson.cpp
        Source/Processor/Document/Schema/TypedProperties.cpp
        Source/Processor/Document/Schema/ValueTreeIdentifiers.cpp
        Source/Processor/Document/StateCopy.cpp
        Source/Processor/Document/UnsavedChanges.cpp
        Source/Processor/Playback/Dispatch/ChordScheduler.cpp
        Source/Processor/Playback/Dispatch/CrossRootScheduler.cpp
        Source/Processor/Playback/Dispatch/FlagScheduler.cpp
        Source/Processor/Playback/Dispatch/NodeRowMap.cpp
        Source/Processor/Playback/Dispatch/NotePlan.cpp
        Source/Processor/Playback/Dispatch/NoteScheduler.cpp
        Source/Processor/Playback/Dispatch/ScriptReporter.cpp
        Source/Processor/Playback/Dispatch/TraversalDispatcher.cpp
        Source/Processor/Playback/Dispatch/TraversalDisplay.cpp
        Source/Processor/Playback/Dispatch/TraversalStepper.cpp
        Source/Processor/Playback/EventManager.cpp
        Source/Processor/Playback/PlaybackEngine.cpp
        Source/Processor/Playback/TraversalSession.cpp
        Source/Processor/PluginProcessor.cpp
        PUBLIC FILE_SET CXX_MODULES BASE_DIRS Source/Processor FILES
        Source/Processor/AudioModel/AudioSnapshotPublisher.cppm
        Source/Processor/AudioModel/RTGraphBuilder.cppm
        Source/Processor/AudioModel/RTGraphConverter.cppm
        Source/Processor/Channels/AudioUIBridge.cppm
        Source/Processor/Channels/BridgeCommands.cppm
        Source/Processor/Channels/BridgeRecording.cppm
        Source/Processor/Channels/CommandFifo.cppm
        Source/Processor/Channels/ConsoleTextRing.cppm
        Source/Processor/Channels/EditorCommands.cppm
        Source/Processor/Channels/HostTestPort.cppm
        Source/Processor/Channels/VirtualMidiOutput.cppm
        Source/Processor/Document/Graph/ArrowBindingOps.cppm
        Source/Processor/Document/Graph/Clipboard.cppm
        Source/Processor/Document/Graph/EncapsulationOps.cppm
        Source/Processor/Document/Graph/GraphState.cppm
        Source/Processor/Document/Graph/NodeFactory.cppm
        Source/Processor/Document/Graph/TraversalState.cppm
        Source/Processor/Document/Ornaments/OrnamentFigure.cppm
        Source/Processor/Document/Ornaments/OrnamentLibraries.cppm
        Source/Processor/Document/Ornaments/OrnamentSymbol.cppm
        Source/Processor/Document/Ornaments/PublishedLibraries.cppm
        Source/Processor/Document/PluginDocument.cppm
        Source/Processor/Document/RecentPatches.cppm
        Source/Processor/Document/Rules/ProjectWorkspaceSync.cppm
        Source/Processor/Document/Rules/TraversalRuleState.cppm
        Source/Processor/Document/Rules/WorkspaceDirectory.cppm
        Source/Processor/Document/Schema/StateJson.cppm
        Source/Processor/Document/Schema/TypedProperties.cppm
        Source/Processor/Document/Schema/ValueTreeIdentifiers.cppm
        Source/Processor/Document/StateCopy.cppm
        Source/Processor/Document/UnsavedChanges.cppm
        Source/Processor/Playback/Dispatch/ChordScheduler.cppm
        Source/Processor/Playback/Dispatch/CrossRootScheduler.cppm
        Source/Processor/Playback/Dispatch/DispatchContext.cppm
        Source/Processor/Playback/Dispatch/FlagScheduler.cppm
        Source/Processor/Playback/Dispatch/NodeRowMap.cppm
        Source/Processor/Playback/Dispatch/NoteDispatch.cppm
        Source/Processor/Playback/Dispatch/NotePlan.cppm
        Source/Processor/Playback/Dispatch/NoteScheduler.cppm
        Source/Processor/Playback/Dispatch/ScriptReporter.cppm
        Source/Processor/Playback/Dispatch/TraversalDispatcher.cppm
        Source/Processor/Playback/Dispatch/TraversalDisplay.cppm
        Source/Processor/Playback/Dispatch/TraversalStepper.cppm
        Source/Processor/Playback/EventManager.cppm
        Source/Processor/Playback/PlaybackEngine.cppm
        Source/Processor/Playback/TraversalSession.cppm
        Source/Processor/PluginProcessor.cppm
        Source/Processor/Processor.cppm
)
sequencetree_juce_module(SequenceTreeProcessor)
target_link_libraries(SequenceTreeProcessor PUBLIC SequenceTreeCore SequenceTreeLibraries PRIVATE SequenceTreeDocs)

# HostTestPort is test machinery: a Debug build outside Windows, or a release build configured with
# SEQUENCETREE_HOST_TEST_PORT_IN_RELEASE, compiles HostTestPort.cpp and gives the processor its
# hostTestPort member. Every other build leaves both out, so a shipped plugin carries no socket that
# could read or replace its state. SEQUENCETREE_HOST_TEST_PORT is 1 or 0 to match.
set(host_test_port $<AND:$<NOT:$<PLATFORM_ID:Windows>>,$<OR:$<CONFIG:Debug>,$<BOOL:${SEQUENCETREE_HOST_TEST_PORT_IN_RELEASE}>>>)
target_sources(SequenceTreeProcessor PRIVATE $<${host_test_port}:${CMAKE_CURRENT_SOURCE_DIR}/Source/Processor/Channels/HostTestPort.cpp>)
target_compile_definitions(SequenceTreeProcessor PRIVATE SEQUENCETREE_HOST_TEST_PORT=${host_test_port})

# SequenceTree.Editor: the plugin window - the canvas, its gestures, the bars, menus and panes.
add_library(SequenceTreeEditor STATIC)
target_sources(SequenceTreeEditor
        PRIVATE
        Source/Editor/Arrows/Arrow.cpp
        Source/Editor/Arrows/ArrowMenu.cpp
        Source/Editor/Arrows/ArrowTraversalGate.cpp
        Source/Editor/Arrows/BindPane.cpp
        Source/Editor/Arrows/DurationArrowGestures.cpp
        Source/Editor/Arrows/DurationArrowView.cpp
        Source/Editor/Bars/BottomBar.cpp
        Source/Editor/Bars/CanvasFrame.cpp
        Source/Editor/Bars/PatchControls.cpp
        Source/Editor/Bars/Titlebar.cpp
        Source/Editor/Canvas/AudioCommandDrainer.cpp
        Source/Editor/Canvas/Gestures/NodeController.cpp
        Source/Editor/Canvas/Gestures/SelectionGestures.cpp
        Source/Editor/Canvas/GraphDocument.cpp
        Source/Editor/Canvas/NodeArrowCanvas.cpp
        Source/Editor/Canvas/NodeCanvas.cpp
        Source/Editor/EditorCommandManager.cpp
        Source/Editor/EditorWorkspace.cpp
        Source/Editor/Encapsulation/EncapsulationGestures.cpp
        Source/Editor/Encapsulation/EncapsulationView.cpp
        Source/Editor/Encapsulation/Encapsulator.cpp
        Source/Editor/Menus/MenuArea.cpp
        Source/Editor/Menus/MenuBar.cpp
        Source/Editor/Nodes/Modulator.cpp
        Source/Editor/Nodes/Node.cpp
        Source/Editor/Nodes/NodeMenu.cpp
        Source/Editor/Nodes/NodePropertyEditors.cpp
        Source/Editor/Ornaments/Bar/OrnamentToolBar.cpp
        Source/Editor/Ornaments/Builder/FigureDocument.cpp
        Source/Editor/Ornaments/Builder/OrnamentBuildPanel.cpp
        Source/Editor/Ornaments/Builder/OrnamentCanvas.cpp
        Source/Editor/Ornaments/Builder/OrnamentFigureController.cpp
        Source/Editor/Ornaments/Builder/OrnamentNode.cpp
        Source/Editor/Ornaments/Builder/OrnamentSymbolEditor.cpp
        Source/Editor/Ornaments/Library/OrnamentLibrarySection.cpp
        Source/Editor/Ornaments/Library/OrnamentSelectionPanel.cpp
        Source/Editor/Ornaments/Library/OrnamentTile.cpp
        Source/Editor/Ornaments/Marks/OrnamentApplier.cpp
        Source/Editor/Ornaments/Marks/OrnamentMarkView.cpp
        Source/Editor/Ornaments/Marks/OrnamentMarks.cpp
        Source/Editor/Ornaments/Marks/OrnamentPane.cpp
        Source/Editor/Ornaments/OrnamentWindow.cpp
        Source/Editor/Paint/PaintSettingsPane.cpp
        Source/Editor/Paint/PaintToolSettings.cpp
        Source/Editor/Paint/ValueField.cpp
        Source/Editor/Paint/ValueFieldRenderer.cpp
        Source/Editor/PluginEditor.cpp
        Source/Editor/Rules/BottomPanel/ErrorLogPane.cpp
        Source/Editor/Rules/BottomPanel/ProjectTerminalPane.cpp
        Source/Editor/Rules/BottomPanel/RulesBottomPanel.cpp
        Source/Editor/Rules/BottomPanel/RulesDebugSession.cpp
        Source/Editor/Rules/BottomPanel/ScriptConsolePane.cpp
        Source/Editor/Rules/RuleReorderGestures.cpp
        Source/Editor/Rules/RuleTabBar.cpp
        Source/Editor/Rules/RuleTreePanel.cpp
        Source/Editor/Rules/RuleTreeView.cpp
        Source/Editor/Rules/TraversalRulesWindow.cpp
        Source/Editor/Traversals/DroppedNotesWarning.cpp
        Source/Editor/Traversals/NodeLimitWarning.cpp
        Source/Editor/Traversals/NotePreviewGestures.cpp
        Source/Editor/Traversals/Roots/RootNode.cpp
        Source/Editor/Traversals/Roots/RootRectangle.cpp
        Source/Editor/Traversals/Roots/TraversalFlagFormat.cpp
        Source/Editor/Traversals/Roots/TraversalFlagNode.cpp
        Source/Editor/Traversals/TransportControls.cpp
        Source/Editor/Traversals/TraversalMenu.cpp
        PUBLIC FILE_SET CXX_MODULES BASE_DIRS Source/Editor FILES
        Source/Editor/Arrows/Arrow.cppm
        Source/Editor/Arrows/ArrowMenu.cppm
        Source/Editor/Arrows/ArrowTraversalGate.cppm
        Source/Editor/Arrows/BindPane.cppm
        Source/Editor/Arrows/DurationArrowGestures.cppm
        Source/Editor/Arrows/DurationArrowView.cppm
        Source/Editor/Bars/BottomBar.cppm
        Source/Editor/Bars/CanvasFrame.cppm
        Source/Editor/Bars/PatchControls.cppm
        Source/Editor/Bars/Titlebar.cppm
        Source/Editor/Canvas/AudioCommandDrainer.cppm
        Source/Editor/Canvas/Gestures/NodeController.cppm
        Source/Editor/Canvas/Gestures/SelectionGestures.cppm
        Source/Editor/Canvas/GraphDocument.cppm
        Source/Editor/Canvas/NodeArrowCanvas.cppm
        Source/Editor/Canvas/NodeCanvas.cppm
        Source/Editor/Canvas/Tools/CanvasToolHandler.cppm
        Source/Editor/Editor.cppm
        Source/Editor/EditorCommandManager.cppm
        Source/Editor/EditorWorkspace.cppm
        Source/Editor/Encapsulation/EncapsulationGestures.cppm
        Source/Editor/Encapsulation/EncapsulationView.cppm
        Source/Editor/Encapsulation/Encapsulator.cppm
        Source/Editor/Menus/MenuArea.cppm
        Source/Editor/Menus/MenuBar.cppm
        Source/Editor/Nodes/Modulator.cppm
        Source/Editor/Nodes/Node.cppm
        Source/Editor/Nodes/NodeMenu.cppm
        Source/Editor/Nodes/NodePropertyEditors.cppm
        Source/Editor/Ornaments/Bar/OrnamentToolBar.cppm
        Source/Editor/Ornaments/Builder/FigureDocument.cppm
        Source/Editor/Ornaments/Builder/OrnamentBuildPanel.cppm
        Source/Editor/Ornaments/Builder/OrnamentCanvas.cppm
        Source/Editor/Ornaments/Builder/OrnamentFigureController.cppm
        Source/Editor/Ornaments/Builder/OrnamentNode.cppm
        Source/Editor/Ornaments/Builder/OrnamentSymbolEditor.cppm
        Source/Editor/Ornaments/Library/OrnamentLibrarySection.cppm
        Source/Editor/Ornaments/Library/OrnamentSelectionPanel.cppm
        Source/Editor/Ornaments/Library/OrnamentTile.cppm
        Source/Editor/Ornaments/Marks/OrnamentApplier.cppm
        Source/Editor/Ornaments/Marks/OrnamentMarkView.cppm
        Source/Editor/Ornaments/Marks/OrnamentMarks.cppm
        Source/Editor/Ornaments/Marks/OrnamentPane.cppm
        Source/Editor/Ornaments/OrnamentWindow.cppm
        Source/Editor/Paint/PaintSettingsPane.cppm
        Source/Editor/Paint/PaintToolSettings.cppm
        Source/Editor/Paint/ValueField.cppm
        Source/Editor/Paint/ValueFieldRenderer.cppm
        Source/Editor/PluginEditor.cppm
        Source/Editor/Rules/BottomPanel/ErrorLogPane.cppm
        Source/Editor/Rules/BottomPanel/ProjectTerminalPane.cppm
        Source/Editor/Rules/BottomPanel/RulesBottomPanel.cppm
        Source/Editor/Rules/BottomPanel/RulesDebugSession.cppm
        Source/Editor/Rules/BottomPanel/ScriptConsolePane.cppm
        Source/Editor/Rules/RuleReorderGestures.cppm
        Source/Editor/Rules/RuleTabBar.cppm
        Source/Editor/Rules/RuleTreePanel.cppm
        Source/Editor/Rules/RuleTreeView.cppm
        Source/Editor/Rules/TraversalRulesWindow.cppm
        Source/Editor/Traversals/DroppedNotesWarning.cppm
        Source/Editor/Traversals/NodeLimitWarning.cppm
        Source/Editor/Traversals/NotePreviewGestures.cppm
        Source/Editor/Traversals/Roots/RootNode.cppm
        Source/Editor/Traversals/Roots/RootRectangle.cppm
        Source/Editor/Traversals/Roots/TraversalFlagFormat.cppm
        Source/Editor/Traversals/Roots/TraversalFlagNode.cppm
        Source/Editor/Traversals/TransportControls.cppm
        Source/Editor/Traversals/TraversalMenu.cppm
)
sequencetree_juce_module(SequenceTreeEditor)
target_link_libraries(SequenceTreeEditor PUBLIC SequenceTreeProcessor SequenceTreeInterface)

# SequenceTree.Plugin: SequenceTreePlugin and createPluginFilter, the one module that imports both
# the processor and the editor. The standalone application's window is plain JUCE code compiled
# into the standalone wrapper.
add_library(SequenceTreePlugin STATIC)
target_sources(SequenceTreePlugin
        PRIVATE
        Source/Plugin/SequenceTreePlugin.cpp
        PUBLIC FILE_SET CXX_MODULES BASE_DIRS Source/Plugin FILES
        Source/Plugin/Plugin.cppm
        Source/Plugin/SequenceTreePlugin.cppm
)
sequencetree_juce_module(SequenceTreePlugin)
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

find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
set(layer_dir "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
foreach(layer_file IN ITEMS CheckLayers.py TestLayers.py layers.json)
    if(NOT EXISTS "${layer_dir}/${layer_file}")
        message(FATAL_ERROR "Missing layer check input ${layer_dir}/${layer_file}")
    endif()
endforeach()

add_test(NAME LayerFixtures COMMAND "${Python3_EXECUTABLE}" "${layer_dir}/TestLayers.py")
add_test(NAME SourceLayers COMMAND "${Python3_EXECUTABLE}" "${layer_dir}/CheckLayers.py" --check)
add_test(NAME HeaderOverviews COMMAND "${Python3_EXECUTABLE}" "${layer_dir}/CheckHeaderOverviews.py")
add_test(NAME HeaderOverviewFixtures COMMAND "${Python3_EXECUTABLE}" "${layer_dir}/TestHeaderOverviews.py")

# Setup more than one test file uses is three modules beside the tests, one per layer under test:
# SequenceTree.CoreTestSupport, SequenceTree.ProcessorTestSupport and SequenceTree.EditorTestSupport.
add_library(SequenceTreeCoreTestSupport STATIC)
target_sources(SequenceTreeCoreTestSupport
        PRIVATE
        Tests/Support/ScriptFixture.cpp
        Tests/Support/TraversalShapes.cpp
        Tests/Support/TraversalWalks.cpp
        PUBLIC FILE_SET CXX_MODULES BASE_DIRS Tests/Support FILES
        Tests/Support/CoreTestSupport.cppm
        Tests/Support/ScriptFixture.cppm
        Tests/Support/TraversalShapes.cppm
        Tests/Support/TraversalWalks.cppm
)
sequencetree_module(SequenceTreeCoreTestSupport)
target_link_libraries(SequenceTreeCoreTestSupport PUBLIC SequenceTreeCore Catch2::Catch2)

add_library(SequenceTreeProcessorTestSupport STATIC)
target_sources(SequenceTreeProcessorTestSupport
        PRIVATE
        Tests/Support/GraphBuilders.cpp
        Tests/Support/OrnamentFigures.cpp
        Tests/Support/ProcessorHarness.cpp
        Tests/Support/TemporaryFolder.cpp
        PUBLIC FILE_SET CXX_MODULES BASE_DIRS Tests/Support FILES
        Tests/Support/GraphBuilders.cppm
        Tests/Support/OrnamentFigures.cppm
        Tests/Support/ProcessorHarness.cppm
        Tests/Support/ProcessorTestSupport.cppm
        Tests/Support/TemporaryFolder.cppm
)
sequencetree_juce_module(SequenceTreeProcessorTestSupport)
target_link_libraries(SequenceTreeProcessorTestSupport PUBLIC SequenceTreeProcessor Catch2::Catch2)

add_library(SequenceTreeEditorTestSupport STATIC)
target_sources(SequenceTreeEditorTestSupport
        PRIVATE
        Tests/Support/EditorHarness.cpp
        Tests/Support/GestureCanvas.cpp
        PUBLIC FILE_SET CXX_MODULES BASE_DIRS Tests/Support FILES
        Tests/Support/EditorHarness.cppm
        Tests/Support/EditorTestSupport.cppm
        Tests/Support/GestureCanvas.cppm
)
sequencetree_juce_module(SequenceTreeEditorTestSupport)
target_link_libraries(SequenceTreeEditorTestSupport PUBLIC SequenceTreePlugin SequenceTreeProcessorTestSupport)

function(sequencetree_test target)
    sequencetree_warnings(${target})
    target_compile_features(${target} PRIVATE cxx_std_23)
    set_target_properties(${target} PROPERTIES CXX_SCAN_FOR_MODULES ON POSITION_INDEPENDENT_CODE ON)
    target_link_libraries(${target} PRIVATE juce::juce_recommended_config_flags)
endfunction()

add_executable(SequenceTree_Tests
        Tests/Unit/Script/ScriptCompileTests.cpp
        Tests/Unit/Script/ScriptConsoleTests.cpp
        Tests/Unit/Script/ScriptLimitTests.cpp
        Tests/Unit/Script/ScriptMemoryPoolTests.cpp
        Tests/Unit/Script/ScriptRunTests.cpp
        Tests/Unit/Script/ScriptTextFormatTests.cpp
        Tests/Unit/Script/ScriptTypeCheckTests.cpp
        Tests/Unit/Traversal/ModulatorWalkTests.cpp
        Tests/Unit/Traversal/NodeStateTableTests.cpp
        Tests/Unit/Traversal/PeekTests.cpp
        Tests/Unit/Traversal/PreviewWalkTests.cpp
        Tests/Unit/Traversal/ProbabilityTests.cpp
        Tests/Unit/Traversal/ScriptedWalkTests.cpp
        Tests/Unit/Traversal/TreeConnectionTests.cpp
        Tests/Unit/Traversal/WalkTests.cpp
)
sequencetree_test(SequenceTree_Tests)
target_link_libraries(SequenceTree_Tests PRIVATE SequenceTreeCoreTestSupport Catch2::Catch2WithMain)

catch_discover_tests(SequenceTree_Tests)

add_executable(SequenceTree_GraphTests
        Tests/Support/JuceTestMain.cpp
        Tests/Integration/Editor/Arrows/ArrowTraversalGateTests.cpp
        Tests/Integration/Editor/Arrows/DurationArrowGestureTests.cpp
        Tests/Integration/Editor/Bars/PatchDialogTests.cpp
        Tests/Integration/Editor/Canvas/CanvasTests.cpp
        Tests/Integration/Editor/Canvas/Gestures/NodeDragBenchmarks.cpp
        Tests/Integration/Editor/Canvas/Gestures/SelectionGestureTests.cpp
        Tests/Integration/Editor/EditorOpeningTests.cpp
        Tests/Integration/Editor/Encapsulation/EncapsulationGestureTests.cpp
        Tests/Integration/Editor/Menus/MenuLayoutTests.cpp
        Tests/Integration/Editor/Nodes/NodeMenuTests.cpp
        Tests/Integration/Editor/Ornaments/FigureCanvasTests.cpp
        Tests/Integration/Editor/Ornaments/OrnamentWindowTests.cpp
        Tests/Integration/Editor/Paint/PaintToolTests.cpp
        Tests/Integration/Editor/Rules/BottomPanel/BottomDrawerTests.cpp
        Tests/Integration/Editor/Rules/BottomPanel/ErrorLogPaneTests.cpp
        Tests/Integration/Editor/Rules/BottomPanel/LogConsoleViewTests.cpp
        Tests/Integration/Editor/Rules/BottomPanel/PtySessionTests.cpp
        Tests/Integration/Editor/Rules/BottomPanel/RulesBottomPanelTests.cpp
        Tests/Integration/Editor/Rules/BottomPanel/TerminalEmulatorTests.cpp
        Tests/Integration/Editor/Rules/RulesWindowTests.cpp
        Tests/Integration/Editor/Traversals/NotePreviewGestureTests.cpp
        Tests/Integration/Editor/Traversals/RootTraversalTests.cpp
        Tests/Integration/Editor/Traversals/TraversalMenuTests.cpp
        Tests/Integration/Processor/Document/Graph/CanvasSettingsTests.cpp
)
sequencetree_test(SequenceTree_GraphTests)
target_compile_definitions(SequenceTree_GraphTests PRIVATE ${plugin_definitions} SEQUENCETREE_TEST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/Tests/Fixtures")
target_link_libraries(SequenceTree_GraphTests PRIVATE ${plugin_libraries} SequenceTreeEditorTestSupport SequenceTreeCoreTestSupport ArsNovaUIVterm Catch2::Catch2)

catch_discover_tests(SequenceTree_GraphTests DISCOVERY_MODE PRE_TEST)

# Links the processor without the editor or the rest of ArsNovaUI, so any use of either fails to
# link. JUCE is compiled into this program with the plugin target's definitions, and the two
# ArsNovaUI identifier files the document schema uses are its only ArsNovaUI code.
add_executable(SequenceTree_ProcessorTests
        Tests/Support/JuceTestMain.cpp
        ${ARSNOVAUI_PATH}/ArsNovaUI/Canvas/CanvasIdentifiers.cpp
        ${ARSNOVAUI_PATH}/ArsNovaUI/Theme/InterfaceIdentifiers.cpp
        Tests/Integration/Processor/AudioModel/PublishedGraphTests.cpp
        $<${host_test_port}:${CMAKE_CURRENT_SOURCE_DIR}/Tests/Integration/Processor/Channels/HostTestPortTests.cpp>
        Tests/Integration/Processor/Channels/VirtualMidiOutputTests.cpp
        Tests/Integration/Processor/Document/Graph/ClipboardTests.cpp
        Tests/Integration/Processor/Document/Graph/EncapsulatorTests.cpp
        Tests/Integration/Processor/Document/Graph/GraphUndoTests.cpp
        Tests/Integration/Processor/Document/Graph/NodeColourTests.cpp
        Tests/Integration/Processor/Document/Graph/NodeGeometryTests.cpp
        Tests/Integration/Processor/Document/Ornaments/OrnamentFigureTests.cpp
        Tests/Integration/Processor/Document/Ornaments/OrnamentLibraryTests.cpp
        Tests/Integration/Processor/Document/Ornaments/OrnamentSymbolTests.cpp
        Tests/Integration/Processor/Document/PatchFileTests.cpp
        Tests/Integration/Processor/Document/ProjectWorkspaceSyncTests.cpp
        Tests/Integration/Processor/Document/RuleFolderTests.cpp
        Tests/Integration/Processor/Document/RulePublishingTests.cpp
        Tests/Integration/Processor/Document/SavedStateTests.cpp
        Tests/Integration/Processor/HostNotificationTests.cpp
        Tests/Integration/Processor/Playback/DurationRatioPlaybackTests.cpp
        Tests/Integration/Processor/Playback/NoteBudgetTests.cpp
        Tests/Integration/Processor/Playback/OrnamentPlaybackTests.cpp
        Tests/Integration/Processor/Playback/PlaybackTests.cpp
        Tests/Integration/Processor/Playback/PreviewPlaybackTests.cpp
        Tests/Integration/Processor/Playback/ScriptPlaybackTests.cpp
)
sequencetree_test(SequenceTree_ProcessorTests)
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
    target_compile_definitions(SequenceTree_RealtimeTests PRIVATE ${plugin_definitions})
    target_link_libraries(SequenceTree_RealtimeTests PRIVATE ${plugin_libraries} SequenceTreeProcessorTestSupport ArsNovaUIVterm Catch2::Catch2)

    catch_discover_tests(SequenceTree_RealtimeTests DISCOVERY_MODE PRE_TEST)
endif()
