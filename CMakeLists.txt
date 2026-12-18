cmake_minimum_required(VERSION 3.28)

if(CMAKE_HOST_APPLE AND NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE ${CMAKE_CURRENT_SOURCE_DIR}/cmake/LLVMToolchain.cmake)
endif()

project(SequenceTree VERSION 1.0.0)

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

# Each folder under Modules/ is one C++20 named module and one static library: SequenceTree.Core
# (SequenceTreeCore), SequenceTree.Processor (SequenceTreeProcessor), SequenceTree.Editor
# (SequenceTreeEditor) and SequenceTree.Plugin (SequenceTreePlugin). A module's .cppm files are
# its interface, listed in the library's CXX_MODULES file set, and the primary interface
# (<Module>.cppm) re-exports them; its .cpp files are implementation units. A library can import
# only the modules it links, and it links only the layers below it, so the compiler refuses an
# import against the direction. The project's include path holds Modules/ for the two headers that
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
    target_include_directories(${target} PUBLIC ${PROJECT_SOURCE_DIR}/Modules)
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
# names pointed at SequenceTree's lock-free formatter (Modules/Core/Script/ScriptTextFormat.cpp);
# Luau's own source is left unchanged. _FORTIFY_SOURCE is off for the VM because the fortified
# headers redefine vsnprintf and would undo the redirect in optimised builds.
add_library(SequenceTreeLuauFormat STATIC Modules/Core/Script/ScriptTextFormat.cpp)
target_compile_features(SequenceTreeLuauFormat PRIVATE cxx_std_23)
target_include_directories(SequenceTreeLuauFormat PRIVATE Modules)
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
    set(number_header "${CMAKE_CURRENT_SOURCE_DIR}/Modules/Core/Script/ScriptTextFormat.h")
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
        Modules/Core/Script/ScriptBindings.cpp
        Modules/Core/Script/ScriptCompiler.cpp
        Modules/Core/Script/ScriptDeclarations.cpp
        Modules/Core/Script/ScriptMemoryPool.cpp
        Modules/Core/Script/ScriptProgram.cpp
        Modules/Core/Script/ScriptRun.cpp
        Modules/Core/Script/ScriptTypeChecker.cpp
        Modules/Core/Traversal/ChildSelector.cpp
        Modules/Core/Traversal/Choice/NodeRowSlab.cpp
        Modules/Core/Traversal/Choice/NodeStateTable.cpp
        Modules/Core/Traversal/Choice/TraversalRule.cpp
        Modules/Core/Traversal/Choice/WeightedPick.cpp
        Modules/Core/Traversal/ModulatorWalk.cpp
        Modules/Core/Traversal/TraversalLogic.cpp
        Modules/Core/Traversal/TraversalPool.cpp
        PUBLIC FILE_SET CXX_MODULES BASE_DIRS Modules/Core FILES
        Modules/Core/BoundedList.cppm
        Modules/Core/Core.cppm
        Modules/Core/Model/ArrowInfo.cppm
        Modules/Core/Model/EnumArray.cppm
        Modules/Core/Model/GraphSnapshot.cppm
        Modules/Core/Model/NodeInfo.cppm
        Modules/Core/Model/OrnamentInfo.cppm
        Modules/Core/Model/TraversalInfo.cppm
        Modules/Core/Script/ScriptBindings.cppm
        Modules/Core/Script/ScriptCompiler.cppm
        Modules/Core/Script/ScriptDeclarations.cppm
        Modules/Core/Script/ScriptDiagnostics.cppm
        Modules/Core/Script/ScriptFault.cppm
        Modules/Core/Script/ScriptMemoryPool.cppm
        Modules/Core/Script/ScriptProgram.cppm
        Modules/Core/Script/ScriptRun.cppm
        Modules/Core/Script/ScriptTypeChecker.cppm
        Modules/Core/Traversal/ChildSelector.cppm
        Modules/Core/Traversal/Choice/NodeRowSlab.cppm
        Modules/Core/Traversal/Choice/NodeStateTable.cppm
        Modules/Core/Traversal/Choice/TraversalRule.cppm
        Modules/Core/Traversal/Choice/WeightedPick.cppm
        Modules/Core/Traversal/ModulatorWalk.cppm
        Modules/Core/Traversal/TraversalLogic.cppm
        Modules/Core/Traversal/TraversalPool.cppm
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
        PUBLIC FILE_SET CXX_MODULES BASE_DIRS Modules/Libraries FILES
        Modules/Libraries/Libraries.cppm
)
sequencetree_juce_module(SequenceTreeLibraries)
target_include_directories(SequenceTreeLibraries PUBLIC ${ARSNOVAUI_PATH})
target_link_libraries(SequenceTreeLibraries PUBLIC SequenceTreeJuceHeaders)

add_library(SequenceTreeInterface STATIC)
target_sources(SequenceTreeInterface
        PUBLIC FILE_SET CXX_MODULES BASE_DIRS Modules/Libraries/Interface FILES
        Modules/Libraries/Interface/Interface.cppm
)
sequencetree_juce_module(SequenceTreeInterface)
target_include_directories(SequenceTreeInterface PUBLIC $<TARGET_PROPERTY:ArsNovaUI,INTERFACE_INCLUDE_DIRECTORIES>)
target_link_libraries(SequenceTreeInterface PUBLIC SequenceTreeLibraries)

# SequenceTree.Processor: the plugin instance without its editor - the saved document, the audio
# model, playback and the output channels.
add_library(SequenceTreeProcessor STATIC)
target_sources(SequenceTreeProcessor
        PRIVATE
        Modules/Processor/AudioModel/AudioSnapshotPublisher.cpp
        Modules/Processor/AudioModel/RTGraphBuilder.cpp
        Modules/Processor/AudioModel/RTGraphConverter.cpp
        Modules/Processor/Channels/AudioUIBridge.cpp
        Modules/Processor/Channels/ConsoleTextRing.cpp
        Modules/Processor/Channels/HostTestPort.cpp
        Modules/Processor/Channels/VirtualMidiOutput.cpp
        Modules/Processor/Document/Graph/ArrowBindingOps.cpp
        Modules/Processor/Document/Graph/Clipboard.cpp
        Modules/Processor/Document/Graph/EncapsulationOps.cpp
        Modules/Processor/Document/Graph/GraphState.cpp
        Modules/Processor/Document/Graph/NodeFactory.cpp
        Modules/Processor/Document/Graph/TraversalState.cpp
        Modules/Processor/Document/Ornaments/OrnamentFigure.cpp
        Modules/Processor/Document/Ornaments/OrnamentLibraries.cpp
        Modules/Processor/Document/Ornaments/OrnamentSymbol.cpp
        Modules/Processor/Document/Ornaments/PublishedLibraries.cpp
        Modules/Processor/Document/PluginDocument.cpp
        Modules/Processor/Document/RecentPatches.cpp
        Modules/Processor/Document/Rules/ProjectWorkspaceSync.cpp
        Modules/Processor/Document/Rules/TraversalRuleState.cpp
        Modules/Processor/Document/Rules/WorkspaceDirectory.cpp
        Modules/Processor/Document/Schema/StateJson.cpp
        Modules/Processor/Document/Schema/TypedProperties.cpp
        Modules/Processor/Document/Schema/ValueTreeIdentifiers.cpp
        Modules/Processor/Document/StateCopy.cpp
        Modules/Processor/Document/UnsavedChanges.cpp
        Modules/Processor/Playback/Dispatch/ChordScheduler.cpp
        Modules/Processor/Playback/Dispatch/CrossRootScheduler.cpp
        Modules/Processor/Playback/Dispatch/FlagScheduler.cpp
        Modules/Processor/Playback/Dispatch/NodeRowMap.cpp
        Modules/Processor/Playback/Dispatch/NotePlan.cpp
        Modules/Processor/Playback/Dispatch/NoteScheduler.cpp
        Modules/Processor/Playback/Dispatch/ScriptReporter.cpp
        Modules/Processor/Playback/Dispatch/TraversalDispatcher.cpp
        Modules/Processor/Playback/Dispatch/TraversalDisplay.cpp
        Modules/Processor/Playback/Dispatch/TraversalStepper.cpp
        Modules/Processor/Playback/EventManager.cpp
        Modules/Processor/Playback/PlaybackEngine.cpp
        Modules/Processor/Playback/TraversalSession.cpp
        Modules/Processor/PluginProcessor.cpp
        PUBLIC FILE_SET CXX_MODULES BASE_DIRS Modules/Processor FILES
        Modules/Processor/AudioModel/AudioSnapshotPublisher.cppm
        Modules/Processor/AudioModel/RTGraphBuilder.cppm
        Modules/Processor/AudioModel/RTGraphConverter.cppm
        Modules/Processor/Channels/AudioUIBridge.cppm
        Modules/Processor/Channels/BridgeCommands.cppm
        Modules/Processor/Channels/BridgeRecording.cppm
        Modules/Processor/Channels/CommandFifo.cppm
        Modules/Processor/Channels/ConsoleTextRing.cppm
        Modules/Processor/Channels/EditorCommands.cppm
        Modules/Processor/Channels/HostTestPort.cppm
        Modules/Processor/Channels/VirtualMidiOutput.cppm
        Modules/Processor/Document/Graph/ArrowBindingOps.cppm
        Modules/Processor/Document/Graph/Clipboard.cppm
        Modules/Processor/Document/Graph/EncapsulationOps.cppm
        Modules/Processor/Document/Graph/GraphState.cppm
        Modules/Processor/Document/Graph/NodeFactory.cppm
        Modules/Processor/Document/Graph/TraversalState.cppm
        Modules/Processor/Document/Ornaments/OrnamentFigure.cppm
        Modules/Processor/Document/Ornaments/OrnamentLibraries.cppm
        Modules/Processor/Document/Ornaments/OrnamentSymbol.cppm
        Modules/Processor/Document/Ornaments/PublishedLibraries.cppm
        Modules/Processor/Document/PluginDocument.cppm
        Modules/Processor/Document/RecentPatches.cppm
        Modules/Processor/Document/Rules/ProjectWorkspaceSync.cppm
        Modules/Processor/Document/Rules/TraversalRuleState.cppm
        Modules/Processor/Document/Rules/WorkspaceDirectory.cppm
        Modules/Processor/Document/Schema/StateJson.cppm
        Modules/Processor/Document/Schema/TypedProperties.cppm
        Modules/Processor/Document/Schema/ValueTreeIdentifiers.cppm
        Modules/Processor/Document/StateCopy.cppm
        Modules/Processor/Document/UnsavedChanges.cppm
        Modules/Processor/Playback/Dispatch/ChordScheduler.cppm
        Modules/Processor/Playback/Dispatch/CrossRootScheduler.cppm
        Modules/Processor/Playback/Dispatch/DispatchContext.cppm
        Modules/Processor/Playback/Dispatch/FlagScheduler.cppm
        Modules/Processor/Playback/Dispatch/NodeRowMap.cppm
        Modules/Processor/Playback/Dispatch/NoteDispatch.cppm
        Modules/Processor/Playback/Dispatch/NotePlan.cppm
        Modules/Processor/Playback/Dispatch/NoteScheduler.cppm
        Modules/Processor/Playback/Dispatch/ScriptReporter.cppm
        Modules/Processor/Playback/Dispatch/TraversalDispatcher.cppm
        Modules/Processor/Playback/Dispatch/TraversalDisplay.cppm
        Modules/Processor/Playback/Dispatch/TraversalStepper.cppm
        Modules/Processor/Playback/EventManager.cppm
        Modules/Processor/Playback/PlaybackEngine.cppm
        Modules/Processor/Playback/TraversalSession.cppm
        Modules/Processor/PluginProcessor.cppm
        Modules/Processor/Processor.cppm
)
sequencetree_juce_module(SequenceTreeProcessor)
target_link_libraries(SequenceTreeProcessor PUBLIC SequenceTreeCore SequenceTreeLibraries PRIVATE SequenceTreeDocs)

# SequenceTree.Editor: the plugin window - the canvas, its gestures, the bars, menus and panes.
add_library(SequenceTreeEditor STATIC)
target_sources(SequenceTreeEditor
        PRIVATE
        Modules/Editor/Arrows/Arrow.cpp
        Modules/Editor/Arrows/ArrowMenu.cpp
        Modules/Editor/Arrows/ArrowTraversalGate.cpp
        Modules/Editor/Arrows/BindPane.cpp
        Modules/Editor/Arrows/DurationArrowGestures.cpp
        Modules/Editor/Arrows/DurationArrowView.cpp
        Modules/Editor/Bars/BottomBar.cpp
        Modules/Editor/Bars/CanvasFrame.cpp
        Modules/Editor/Bars/PatchControls.cpp
        Modules/Editor/Bars/Titlebar.cpp
        Modules/Editor/Canvas/AudioCommandDrainer.cpp
        Modules/Editor/Canvas/Gestures/NodeController.cpp
        Modules/Editor/Canvas/Gestures/SelectionGestures.cpp
        Modules/Editor/Canvas/GraphDocument.cpp
        Modules/Editor/Canvas/NodeArrowCanvas.cpp
        Modules/Editor/Canvas/NodeCanvas.cpp
        Modules/Editor/EditorCommandManager.cpp
        Modules/Editor/EditorWorkspace.cpp
        Modules/Editor/Encapsulation/EncapsulationGestures.cpp
        Modules/Editor/Encapsulation/EncapsulationView.cpp
        Modules/Editor/Encapsulation/Encapsulator.cpp
        Modules/Editor/Menus/MenuArea.cpp
        Modules/Editor/Menus/MenuBar.cpp
        Modules/Editor/Nodes/Modulator.cpp
        Modules/Editor/Nodes/Node.cpp
        Modules/Editor/Nodes/NodeMenu.cpp
        Modules/Editor/Nodes/NodePropertyEditors.cpp
        Modules/Editor/Ornaments/Bar/OrnamentToolBar.cpp
        Modules/Editor/Ornaments/Builder/FigureDocument.cpp
        Modules/Editor/Ornaments/Builder/OrnamentBuildPanel.cpp
        Modules/Editor/Ornaments/Builder/OrnamentCanvas.cpp
        Modules/Editor/Ornaments/Builder/OrnamentFigureController.cpp
        Modules/Editor/Ornaments/Builder/OrnamentNode.cpp
        Modules/Editor/Ornaments/Builder/OrnamentSymbolEditor.cpp
        Modules/Editor/Ornaments/Library/OrnamentLibrarySection.cpp
        Modules/Editor/Ornaments/Library/OrnamentSelectionPanel.cpp
        Modules/Editor/Ornaments/Library/OrnamentTile.cpp
        Modules/Editor/Ornaments/Marks/OrnamentApplier.cpp
        Modules/Editor/Ornaments/Marks/OrnamentMarkView.cpp
        Modules/Editor/Ornaments/Marks/OrnamentMarks.cpp
        Modules/Editor/Ornaments/Marks/OrnamentPane.cpp
        Modules/Editor/Ornaments/OrnamentWindow.cpp
        Modules/Editor/Paint/PaintSettingsPane.cpp
        Modules/Editor/Paint/PaintToolSettings.cpp
        Modules/Editor/Paint/ValueField.cpp
        Modules/Editor/Paint/ValueFieldRenderer.cpp
        Modules/Editor/PluginEditor.cpp
        Modules/Editor/Rules/BottomPanel/ErrorLogPane.cpp
        Modules/Editor/Rules/BottomPanel/ProjectTerminalPane.cpp
        Modules/Editor/Rules/BottomPanel/RulesBottomPanel.cpp
        Modules/Editor/Rules/BottomPanel/RulesDebugSession.cpp
        Modules/Editor/Rules/BottomPanel/ScriptConsolePane.cpp
        Modules/Editor/Rules/RuleReorderGestures.cpp
        Modules/Editor/Rules/RuleTabBar.cpp
        Modules/Editor/Rules/RuleTreePanel.cpp
        Modules/Editor/Rules/RuleTreeView.cpp
        Modules/Editor/Rules/TraversalRulesWindow.cpp
        Modules/Editor/Traversals/DroppedNotesWarning.cpp
        Modules/Editor/Traversals/NodeLimitWarning.cpp
        Modules/Editor/Traversals/NotePreviewGestures.cpp
        Modules/Editor/Traversals/Roots/RootNode.cpp
        Modules/Editor/Traversals/Roots/RootRectangle.cpp
        Modules/Editor/Traversals/Roots/TraversalFlagFormat.cpp
        Modules/Editor/Traversals/Roots/TraversalFlagNode.cpp
        Modules/Editor/Traversals/TransportControls.cpp
        Modules/Editor/Traversals/TraversalMenu.cpp
        PUBLIC FILE_SET CXX_MODULES BASE_DIRS Modules/Editor FILES
        Modules/Editor/Arrows/Arrow.cppm
        Modules/Editor/Arrows/ArrowMenu.cppm
        Modules/Editor/Arrows/ArrowTraversalGate.cppm
        Modules/Editor/Arrows/BindPane.cppm
        Modules/Editor/Arrows/DurationArrowGestures.cppm
        Modules/Editor/Arrows/DurationArrowView.cppm
        Modules/Editor/Bars/BottomBar.cppm
        Modules/Editor/Bars/CanvasFrame.cppm
        Modules/Editor/Bars/PatchControls.cppm
        Modules/Editor/Bars/Titlebar.cppm
        Modules/Editor/Canvas/AudioCommandDrainer.cppm
        Modules/Editor/Canvas/Gestures/NodeController.cppm
        Modules/Editor/Canvas/Gestures/SelectionGestures.cppm
        Modules/Editor/Canvas/GraphDocument.cppm
        Modules/Editor/Canvas/NodeArrowCanvas.cppm
        Modules/Editor/Canvas/NodeCanvas.cppm
        Modules/Editor/Canvas/Tools/CanvasToolHandler.cppm
        Modules/Editor/Editor.cppm
        Modules/Editor/EditorCommandManager.cppm
        Modules/Editor/EditorWorkspace.cppm
        Modules/Editor/Encapsulation/EncapsulationGestures.cppm
        Modules/Editor/Encapsulation/EncapsulationView.cppm
        Modules/Editor/Encapsulation/Encapsulator.cppm
        Modules/Editor/Menus/MenuArea.cppm
        Modules/Editor/Menus/MenuBar.cppm
        Modules/Editor/Nodes/Modulator.cppm
        Modules/Editor/Nodes/Node.cppm
        Modules/Editor/Nodes/NodeMenu.cppm
        Modules/Editor/Nodes/NodePropertyEditors.cppm
        Modules/Editor/Ornaments/Bar/OrnamentToolBar.cppm
        Modules/Editor/Ornaments/Builder/FigureDocument.cppm
        Modules/Editor/Ornaments/Builder/OrnamentBuildPanel.cppm
        Modules/Editor/Ornaments/Builder/OrnamentCanvas.cppm
        Modules/Editor/Ornaments/Builder/OrnamentFigureController.cppm
        Modules/Editor/Ornaments/Builder/OrnamentNode.cppm
        Modules/Editor/Ornaments/Builder/OrnamentSymbolEditor.cppm
        Modules/Editor/Ornaments/Library/OrnamentLibrarySection.cppm
        Modules/Editor/Ornaments/Library/OrnamentSelectionPanel.cppm
        Modules/Editor/Ornaments/Library/OrnamentTile.cppm
        Modules/Editor/Ornaments/Marks/OrnamentApplier.cppm
        Modules/Editor/Ornaments/Marks/OrnamentMarkView.cppm
        Modules/Editor/Ornaments/Marks/OrnamentMarks.cppm
        Modules/Editor/Ornaments/Marks/OrnamentPane.cppm
        Modules/Editor/Ornaments/OrnamentWindow.cppm
        Modules/Editor/Paint/PaintSettingsPane.cppm
        Modules/Editor/Paint/PaintToolSettings.cppm
        Modules/Editor/Paint/ValueField.cppm
        Modules/Editor/Paint/ValueFieldRenderer.cppm
        Modules/Editor/PluginEditor.cppm
        Modules/Editor/Rules/BottomPanel/ErrorLogPane.cppm
        Modules/Editor/Rules/BottomPanel/ProjectTerminalPane.cppm
        Modules/Editor/Rules/BottomPanel/RulesBottomPanel.cppm
        Modules/Editor/Rules/BottomPanel/RulesDebugSession.cppm
        Modules/Editor/Rules/BottomPanel/ScriptConsolePane.cppm
        Modules/Editor/Rules/RuleReorderGestures.cppm
        Modules/Editor/Rules/RuleTabBar.cppm
        Modules/Editor/Rules/RuleTreePanel.cppm
        Modules/Editor/Rules/RuleTreeView.cppm
        Modules/Editor/Rules/TraversalRulesWindow.cppm
        Modules/Editor/Traversals/DroppedNotesWarning.cppm
        Modules/Editor/Traversals/NodeLimitWarning.cppm
        Modules/Editor/Traversals/NotePreviewGestures.cppm
        Modules/Editor/Traversals/Roots/RootNode.cppm
        Modules/Editor/Traversals/Roots/RootRectangle.cppm
        Modules/Editor/Traversals/Roots/TraversalFlagFormat.cppm
        Modules/Editor/Traversals/Roots/TraversalFlagNode.cppm
        Modules/Editor/Traversals/TransportControls.cppm
        Modules/Editor/Traversals/TraversalMenu.cppm
)
sequencetree_juce_module(SequenceTreeEditor)
target_link_libraries(SequenceTreeEditor PUBLIC SequenceTreeProcessor SequenceTreeInterface)

# SequenceTree.Plugin: SequenceTreePlugin and createPluginFilter, the one module that imports both
# the processor and the editor. The standalone application's window is plain JUCE code compiled
# into the standalone wrapper.
add_library(SequenceTreePlugin STATIC)
target_sources(SequenceTreePlugin
        PRIVATE
        Modules/Plugin/SequenceTreePlugin.cpp
        PUBLIC FILE_SET CXX_MODULES BASE_DIRS Modules/Plugin FILES
        Modules/Plugin/Plugin.cppm
        Modules/Plugin/SequenceTreePlugin.cppm
)
sequencetree_juce_module(SequenceTreePlugin)
target_link_libraries(SequenceTreePlugin PUBLIC SequenceTreeEditor)

target_sources(SequenceTree_Standalone PRIVATE
        Modules/Plugin/Standalone/StandaloneApp.cpp
        Modules/Plugin/Standalone/StandaloneWindow.cpp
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
        Tests/Integration/Processor/Channels/HostTestPortTests.cpp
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
