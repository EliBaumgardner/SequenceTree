cmake_minimum_required(VERSION 3.22)

project(SequenceTree VERSION 1.0.0)

option(SEQUENCETREE_REALTIME_SANITIZER "Build everything with -fsanitize=realtime and assertions compiled out, fail the build when a function the audio thread reaches may block, and add SequenceTree_RealtimeTests; needs upstream clang 20 or later" OFF)

set(SEQUENCETREE_COPY_PLUGIN TRUE)

if(SEQUENCETREE_REALTIME_SANITIZER)
    add_compile_options(-fsanitize=realtime -fdelayed-template-parsing -Wno-delayed-template-parsing-in-cxx20)
    add_compile_definitions(NDEBUG JUCE_DISABLE_ASSERTIONS=1 JUCE_LOG_CURRENT_ASSERTION=)
    add_link_options(-fsanitize=realtime)
    set(SEQUENCETREE_COPY_PLUGIN FALSE)
endif()

# Add JUCEIO
add_subdirectory(JUCE)

set(ARSNOVAUI_PATH "${CMAKE_CURRENT_SOURCE_DIR}/ArsNovaUI" CACHE PATH "Checkout of the ArsNovaUI library")
add_subdirectory(${ARSNOVAUI_PATH} ${CMAKE_CURRENT_BINARY_DIR}/ArsNovaUI)

set(LUAU_BUILD_CLI   OFF CACHE BOOL "" FORCE)
set(LUAU_BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(Luau EXCLUDE_FROM_ALL)
target_compile_definitions(Luau.VM PUBLIC LUA_USE_LONGJMP=1)

# Luau's VM writes every error message, lua_pushfstring and string.format with the C library's
# vsnprintf and snprintf, which lock the process's locale on macOS, so a script that faults or formats
# text during playback would take a lock on the audio thread. The VM alone is compiled with those two
# names pointed at SequenceTree's lock-free formatter (Source/Core/Script/ScriptTextFormat.cpp);
# Luau's own source is left unchanged. _FORTIFY_SOURCE is off for the VM because the fortified
# headers redefine vsnprintf and would undo the redirect in optimised builds.
add_library(SequenceTreeLuauFormat STATIC Source/Core/Script/ScriptTextFormat.cpp)
target_compile_features(SequenceTreeLuauFormat PRIVATE cxx_std_23)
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
set_target_properties(Luau.Common Luau.Ast Luau.Bytecode Luau.Compiler Luau.VM Luau.Inliner Luau.Config Luau.Analysis PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tlsf STATIC tlsf/tlsf.c)
target_include_directories(tlsf PUBLIC tlsf)
set_target_properties(tlsf PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Add your plugin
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

target_compile_features(SequenceTree PRIVATE cxx_std_23)

if(MSVC)
    target_compile_options(SequenceTree PRIVATE /W4)
else()
    target_compile_options(SequenceTree PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

target_compile_definitions(SequenceTree PRIVATE
        JUCE_IGNORE_VST3_MISMATCHED_PARAMETER_ID_WARNING=1
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_compile_definitions(SequenceTree PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

add_library(SequenceTreeCore STATIC
        Source/Core/Script/ScriptCompiler.cpp
        Source/Core/Script/ScriptMemoryPool.cpp
        Source/Core/Script/ScriptProgram.cpp
        Source/Core/Script/ScriptTypeChecker.cpp
        Source/Core/Traversal/ChildSelector.cpp
        Source/Core/Traversal/ModulatorWalk.cpp
        Source/Core/Traversal/Choice/NodeRowSlab.cpp
        Source/Core/Traversal/Choice/NodeStateTable.cpp
        Source/Core/Script/ScriptBindings.cpp
        Source/Core/Script/ScriptRun.cpp
        Source/Core/Traversal/TraversalLogic.cpp
        Source/Core/Traversal/TraversalPool.cpp
        Source/Core/Traversal/Choice/TraversalRule.cpp
        Source/Core/Traversal/Choice/WeightedPick.cpp
)

target_compile_features(SequenceTreeCore PUBLIC cxx_std_23)
target_include_directories(SequenceTreeCore PUBLIC Source)
target_include_directories(SequenceTreeLuauFormat PUBLIC Source)
set_target_properties(SequenceTreeCore PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)

if(MSVC)
    target_compile_options(SequenceTreeCore PRIVATE /W4)
else()
    target_compile_options(SequenceTreeCore PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

target_link_libraries(SequenceTreeCore PUBLIC Luau.VM Luau.Compiler Luau.Ast tlsf)
target_link_libraries(SequenceTreeCore PRIVATE Luau.Analysis Luau.Config)

target_link_libraries(SequenceTreeCore PRIVATE
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
)

set(SEQUENCETREE_SOURCES
        Source/Processor/PluginProcessor.cpp
        Source/Processor/Document/PluginDocument.cpp
        Source/Processor/Document/RecentPatches.cpp
        Source/Processor/Document/UnsavedChanges.cpp
        Source/Processor/Document/StateCopy.cpp
        Source/Processor/Document/StateJson.cpp
        Source/Processor/Document/Rules/TraversalRuleState.cpp
        Source/Processor/Document/Schema/TypedProperties.cpp
        Source/Processor/Document/Schema/ValueTreeIdentifiers.cpp
        Source/Processor/Document/Graph/ArrowBindingOps.cpp
        Source/Processor/Document/Graph/Clipboard.cpp
        Source/Processor/Document/Graph/EncapsulationOps.cpp
        Source/Processor/Document/Graph/GraphState.cpp
        Source/Processor/Document/Graph/NodeFactory.cpp
        Source/Processor/Document/Graph/TraversalState.cpp
        Source/Processor/Document/Ornaments/OrnamentFigure.cpp
        Source/Processor/Document/Ornaments/OrnamentLibraries.cpp
        Source/Processor/Document/Ornaments/PublishedLibraries.cpp
        Source/Processor/Document/Ornaments/OrnamentSymbol.cpp
        Source/Processor/AudioModel/AudioSnapshotPublisher.cpp
        Source/Processor/AudioModel/RTGraphBuilder.cpp
        Source/Processor/AudioModel/RTGraphConverter.cpp
        Source/Processor/Playback/EventManager.cpp
        Source/Processor/Playback/Dispatch/ChordScheduler.cpp
        Source/Processor/Playback/Dispatch/CrossRootScheduler.cpp
        Source/Processor/Playback/Dispatch/FlagScheduler.cpp
        Source/Processor/Playback/Dispatch/NodeRowMap.cpp
        Source/Processor/Playback/Dispatch/NotePlan.cpp
        Source/Processor/Playback/Dispatch/TraversalDispatcher.cpp
        Source/Processor/Playback/Dispatch/TraversalDisplay.cpp
        Source/Processor/Playback/Dispatch/ScriptReporter.cpp
        Source/Processor/Playback/Dispatch/TraversalStepper.cpp
        Source/Processor/Playback/Dispatch/NoteScheduler.cpp
        Source/Processor/Playback/PlaybackEngine.cpp

        Source/Processor/Playback/TraversalSession.cpp
        Source/Processor/Channels/AudioUIBridge.cpp
        Source/Processor/Channels/ConsoleTextRing.cpp
        Source/Processor/Channels/VirtualMidiOutput.cpp
        Source/Processor/Channels/HostTestPort.cpp
        Source/Editor/PluginEditor.cpp
        Source/Editor/EditorWorkspace.cpp
        Source/Editor/EditorCommandManager.cpp
        Source/Editor/Arrows/Arrow.cpp
        Source/Editor/Arrows/ArrowMenu.cpp
        Source/Editor/Arrows/ArrowTraversalGate.cpp
        Source/Editor/Arrows/BindPane.cpp
        Source/Editor/Arrows/DurationArrowGestures.cpp
        Source/Editor/Arrows/DurationArrowView.cpp
        Source/Editor/Bars/BottomBar.cpp
        Source/Editor/Bars/PatchControls.cpp

        Source/Editor/Bars/Titlebar.cpp
        Source/Editor/Canvas/AudioCommandDrainer.cpp
        Source/Editor/Bars/CanvasFrame.cpp
        Source/Editor/Canvas/GraphDocument.cpp
        Source/Editor/Canvas/NodeArrowCanvas.cpp
        Source/Editor/Canvas/NodeCanvas.cpp
        Source/Editor/NodeLimitWarning.cpp
        Source/Editor/DroppedNotesWarning.cpp
        Source/Editor/Canvas/Gestures/NodeController.cpp
        Source/Editor/Canvas/Gestures/NotePreviewGestures.cpp
        Source/Editor/Canvas/Gestures/SelectionGestures.cpp
        Source/Editor/Encapsulation/EncapsulationGestures.cpp
        Source/Editor/Encapsulation/EncapsulationView.cpp
        Source/Editor/Encapsulation/Encapsulator.cpp
        Source/Editor/Menus/MenuArea.cpp
        Source/Editor/Menus/MenuBar.cpp
        Source/Editor/Menus/NodeMenu.cpp
        Source/Editor/Menus/TraversalMenu.cpp
        Source/Editor/Nodes/Modulator.cpp
        Source/Editor/Nodes/Node.cpp
        Source/Editor/Nodes/RootNode.cpp
        Source/Editor/Nodes/RootRectangle.cpp
        Source/Editor/Nodes/TraversalFlagFormat.cpp
        Source/Editor/Nodes/TraversalFlagNode.cpp
        Source/Editor/Ornaments/OrnamentWindow.cpp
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
        Source/Editor/Paint/PaintSettingsPane.cpp
        Source/Editor/Paint/PaintToolSettings.cpp
        Source/Editor/Paint/ValueField.cpp
        Source/Editor/Rules/RuleReorderGestures.cpp
        Source/Editor/Rules/RuleTabBar.cpp
        Source/Editor/Rules/RuleTreePanel.cpp
        Source/Editor/Rules/RuleTreeView.cpp
        Source/Editor/Rules/TraversalRulesWindow.cpp
        Source/Editor/Rules/BottomPanel/ErrorLogPane.cpp
        Source/Editor/Rules/BottomPanel/RulesBottomPanel.cpp
        Source/Editor/Rules/BottomPanel/RulesDebugSession.cpp
        Source/Editor/Rules/BottomPanel/ScriptConsolePane.cpp
        Source/Editor/Rules/BottomPanel/ProjectTerminalPane.cpp
        Source/Processor/Document/Rules/ProjectWorkspaceSync.cpp
)

target_sources(SequenceTree PRIVATE ${SEQUENCETREE_SOURCES})

target_include_directories(SequenceTree PRIVATE Source)

target_sources(SequenceTree_Standalone PRIVATE
        Source/Editor/Standalone/StandaloneApp.cpp
        Source/Editor/Standalone/StandaloneWindow.cpp
)

target_compile_features(SequenceTree_Standalone PRIVATE cxx_std_23)

target_compile_definitions(SequenceTree_Standalone PRIVATE JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)

juce_add_binary_data(SequenceTreeDocs
        HEADER_NAME SequenceTreeDocs.h
        NAMESPACE SequenceTreeDocs
        SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/Documentation/ScriptingLanguage.md
)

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
        SequenceTreeCore
        SequenceTreeDocs
        PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
)

add_subdirectory(Catch2)
list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/Catch2/extras)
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

add_executable(SequenceTree_Tests
        Tests/Support/TraversalShapes.cpp
        Tests/Support/TraversalWalks.cpp
        Tests/Support/ScriptFixture.cpp
        Tests/Unit/Traversal/WalkTests.cpp
        Tests/Unit/Traversal/PeekTests.cpp
        Tests/Unit/Traversal/TreeConnectionTests.cpp
        Tests/Unit/Traversal/ModulatorWalkTests.cpp
        Tests/Unit/Traversal/ProbabilityTests.cpp
        Tests/Unit/Traversal/ScriptedWalkTests.cpp
        Tests/Unit/Traversal/PreviewWalkTests.cpp
        Tests/Unit/Traversal/NodeStateTableTests.cpp
        Tests/Unit/Script/ScriptCompileTests.cpp
        Tests/Unit/Script/ScriptMemoryPoolTests.cpp
        Tests/Unit/Script/ScriptRunTests.cpp
        Tests/Unit/Script/ScriptLimitTests.cpp
        Tests/Unit/Script/ScriptConsoleTests.cpp
        Tests/Unit/Script/ScriptTypeCheckTests.cpp
        Tests/Unit/Script/ScriptTextFormatTests.cpp
)

target_compile_features(SequenceTree_Tests PRIVATE cxx_std_23)
if(MSVC)
    target_compile_options(SequenceTree_Tests PRIVATE /W4)
else()
    target_compile_options(SequenceTree_Tests PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()
target_include_directories(SequenceTree_Tests PRIVATE Tests)

target_link_libraries(SequenceTree_Tests PRIVATE SequenceTreeCore Catch2::Catch2WithMain)

catch_discover_tests(SequenceTree_Tests)

add_executable(SequenceTree_GraphTests
        Tests/Support/JuceTestMain.cpp
        Tests/Support/ProcessorHarness.cpp
        Tests/Support/GraphBuilders.cpp
        Tests/Support/TemporaryFolder.cpp
        Tests/Support/OrnamentFigures.cpp
        Tests/Support/EditorHarness.cpp
        Tests/Support/GestureCanvas.cpp
        Tests/Integration/Processor/Document/Graph/NodeGeometryTests.cpp
        Tests/Integration/Processor/Document/Graph/NodeColourTests.cpp
        Tests/Integration/Processor/Document/Graph/ClipboardTests.cpp
        Tests/Integration/Processor/Document/Graph/GraphUndoTests.cpp
        Tests/Integration/Processor/Document/Graph/EncapsulatorTests.cpp
        Tests/Integration/Processor/Document/Graph/CanvasSettingsTests.cpp
        Tests/Integration/Processor/Document/Ornaments/OrnamentFigureTests.cpp
        Tests/Integration/Processor/Document/Ornaments/OrnamentLibraryTests.cpp
        Tests/Integration/Processor/Document/Ornaments/OrnamentSymbolTests.cpp
        Tests/Integration/Processor/Document/SavedStateTests.cpp
        Tests/Integration/Processor/Channels/HostTestPortTests.cpp
        Tests/Integration/Processor/Channels/VirtualMidiOutputTests.cpp
        Tests/Integration/Processor/Document/PatchFileTests.cpp
        Tests/Integration/Processor/HostNotificationTests.cpp
        Tests/Integration/Processor/Document/RuleFolderTests.cpp
        Tests/Integration/Processor/Document/RulePublishingTests.cpp
        Tests/Integration/Processor/AudioModel/PublishedGraphTests.cpp
        Tests/Integration/Processor/Playback/PlaybackTests.cpp
        Tests/Integration/Processor/Playback/DurationRatioPlaybackTests.cpp
        Tests/Integration/Processor/Playback/PreviewPlaybackTests.cpp
        Tests/Integration/Processor/Playback/ScriptPlaybackTests.cpp
        Tests/Integration/Processor/Playback/OrnamentPlaybackTests.cpp
        Tests/Integration/Processor/Playback/NoteBudgetTests.cpp
        Tests/Integration/Editor/EditorOpeningTests.cpp

        Tests/Integration/Editor/Bars/PatchDialogTests.cpp
        Tests/Integration/Editor/Arrows/ArrowTraversalGateTests.cpp
        Tests/Integration/Editor/Arrows/DurationArrowGestureTests.cpp
        Tests/Integration/Editor/Canvas/CanvasTests.cpp
        Tests/Integration/Editor/Canvas/Gestures/NotePreviewGestureTests.cpp
        Tests/Integration/Editor/Canvas/Gestures/SelectionGestureTests.cpp
        Tests/Integration/Editor/Canvas/Gestures/NodeDragBenchmarks.cpp
        Tests/Integration/Editor/Encapsulation/EncapsulationGestureTests.cpp
        Tests/Integration/Editor/Menus/MenuLayoutTests.cpp
        Tests/Integration/Editor/Menus/MenuEditTests.cpp
        Tests/Integration/Editor/Nodes/RootTraversalTests.cpp
        Tests/Integration/Editor/Ornaments/FigureCanvasTests.cpp
        Tests/Integration/Editor/Ornaments/OrnamentWindowTests.cpp
        Tests/Integration/Editor/Paint/PaintToolTests.cpp
        Tests/Integration/Editor/Rules/RulesWindowTests.cpp
        Tests/Integration/Editor/Rules/BottomPanel/BottomDrawerTests.cpp
        Tests/Integration/Editor/Rules/BottomPanel/LogConsoleViewTests.cpp
        Tests/Integration/Editor/Rules/BottomPanel/ErrorLogPaneTests.cpp
        Tests/Integration/Editor/Rules/BottomPanel/RulesBottomPanelTests.cpp
        Tests/Integration/Editor/Rules/BottomPanel/TerminalEmulatorTests.cpp
        Tests/Integration/Editor/Rules/BottomPanel/PtySessionTests.cpp
        Tests/Integration/Processor/Document/ProjectWorkspaceSyncTests.cpp
)

target_compile_features(SequenceTree_GraphTests PRIVATE cxx_std_23)
if(MSVC)
    target_compile_options(SequenceTree_GraphTests PRIVATE /W4)
else()
    target_compile_options(SequenceTree_GraphTests PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

target_include_directories(SequenceTree_GraphTests PRIVATE Source Tests JUCE/modules ${ARSNOVAUI_PATH})

target_compile_definitions(SequenceTree_GraphTests PRIVATE SEQUENCETREE_TEST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/Tests/Fixtures")

target_link_libraries(SequenceTree_GraphTests PRIVATE SequenceTree SequenceTreeCore ArsNovaUIVterm Catch2::Catch2)

catch_discover_tests(SequenceTree_GraphTests DISCOVERY_MODE PRE_TEST)

if(SEQUENCETREE_REALTIME_SANITIZER)
    set_source_files_properties(${SEQUENCETREE_SOURCES} PROPERTIES COMPILE_OPTIONS "-Werror=function-effects")
    target_compile_options(SequenceTreeCore PRIVATE -Werror=function-effects)

    add_executable(SequenceTree_RealtimeTests
            Tests/Support/JuceTestMain.cpp
            Tests/Support/TemporaryFolder.cpp
            Tests/Support/ProcessorHarness.cpp
            Tests/Support/GraphBuilders.cpp
            Tests/Realtime/ProcessBlockRealtimeTests.cpp
    )

    target_compile_features(SequenceTree_RealtimeTests PRIVATE cxx_std_23)
    target_compile_options(SequenceTree_RealtimeTests PRIVATE -Wall -Wextra -Wno-unused-parameter)

    target_include_directories(SequenceTree_RealtimeTests PRIVATE Source Tests JUCE/modules ${ARSNOVAUI_PATH})

    target_link_libraries(SequenceTree_RealtimeTests PRIVATE SequenceTree SequenceTreeCore ArsNovaUIVterm Catch2::Catch2)

    catch_discover_tests(SequenceTree_RealtimeTests DISCOVERY_MODE PRE_TEST)
endif()
