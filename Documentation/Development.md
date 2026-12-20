# SequenceTree development guide

Build the standalone app to check a change in the editor. Run the processor cases in `SequenceTree_GraphTests` to check the MIDI a graph produces. The [architecture guide](Architecture.md) follows the same graph from an edit to the receiving instrument.

## Build Commands

For a new checkout, follow the [prerequisites](../README.md#building) and initialize the five submodules with `git submodule update --init`. SequenceTree builds on macOS and Linux. The commands in this section are for macOS; [Build on Linux](#build-on-linux) covers the Linux build. Run the commands below from the repository root. CMake needs Python 3.9 or later even when building just the app.

### Build an existing checkout

```bash
cmake --build cmake-build-debug --target SequenceTree_Standalone
open cmake-build-debug/SequenceTree_artefacts/Debug/Standalone/SequenceTree.app
```

Use `cmake-build-debug` for Debug and `cmake-build-release` for Release. CLion and command-line builds share these directories. With Ninja, the configuration comes from the directory you configured.

**A full build installs the plugin formats.** [CMakeLists.txt](../CMakeLists.txt) sets `COPY_PLUGIN_AFTER_BUILD` on `juce_add_plugin`. Building AU or VST3 can replace an installed copy that a DAW loads. Keep the installation setting on the plugin target so JUCE applies it to the wrappers. Build the intended configuration before testing in a host.

```bash
cmake --build cmake-build-debug
cmake --build cmake-build-release
```

### Configure a fresh checkout

Skip this step for a directory already configured by CLion. For a fresh Debug directory with Ninja on your path, run the following command.

```bash
cmake -S . -B cmake-build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
```

If you use CLion's bundled Ninja on Apple silicon, supply its path when configuring the directory.

```bash
cmake -S . -B cmake-build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_MAKE_PROGRAM=/Applications/CLion.app/Contents/bin/ninja/mac/aarch64/ninja
```

The [README](../README.md#building) gives the Release configuration. The only separate build directory needed for these checks is the [RealtimeSanitizer build](#realtimesanitizer), which uses another compiler and disables installation.

### Build on Linux

The [README](../README.md#linux) gives the Linux packages and the configure command. The app (`SequenceTree_Standalone`), the VST3 plugin (`SequenceTree_VST3`) and the three test programs build on Linux; the AU plugin is a macOS format. Building `SequenceTree_VST3` copies the plugin to `~/.vst3`.

- The compiler is clang with its own C++ library. GCC cannot read the project's module interfaces, and `-stdlib=libc++` selects LLVM's library over GCC's.
- `CMAKE_CXX_STDLIB_MODULES_JSON` names the file that tells the build where that library keeps the source of its `std` module.
- CMake configures JUCE even for the core tests, so JUCE's development packages are installed for every target.
- The linker is GNU `ld`, which reads each static library once. The root `CMakeLists.txt` therefore links the plugin's library and the module libraries as one group (`plugin_libraries`), since the module libraries call the JUCE and ArsNovaUI code compiled into the plugin's library.

The Linux job in [tests.yml](../.github/workflows/tests.yml) builds and runs the core tests in a Debug tree, the README's configure command with `-DCMAKE_BUILD_TYPE=Debug`, and then builds the app in the same tree. One test reads numbers under a locale that writes a decimal comma, so it needs `de_DE.UTF-8`.

```bash
sudo apt-get install -y locales
sudo locale-gen de_DE.UTF-8
cmake --build build --target SequenceTree_Tests
build/SequenceTree_Tests
```

clang 21 and clang 22 sometimes crash while compiling a module interface that includes a JUCE header, such as `Source/Libraries/Libraries.cppm`: a segmentation fault during code generation, in about one compile of such a file in twenty. The file is not at fault and the next attempt usually succeeds, so run the build command again; it continues from the file that failed. The Linux job builds the app up to three times for the same reason. Homebrew's clang 23 on macOS has not shown the crash.

`SequenceTree_ProcessorTests` and `SequenceTree_GraphTests` build on Linux too. CI runs them on macOS only, and they are not yet known to pass on Linux: the two virtual MIDI port tests need the ALSA sequencer, and the editor tests need a display with a window manager.

### Working with ArsNovaUI

CMake reads `ARSNOVAUI_PATH` to locate the shared UI library. The default is the pinned [ArsNovaUI submodule](../External/ArsNovaUI). SequenceTree supplies JUCE, so initializing the submodule's own JUCE checkout is unnecessary.

Make library changes in the ArsNovaUI repository. To try a sibling checkout with the existing Debug configuration, set the path explicitly.

```bash
cmake -S . -B cmake-build-debug -DARSNOVAUI_PATH="$PWD/../ArsNovaUI"
cmake --build cmake-build-debug --target SequenceTree_Standalone
```

To return to the submodule, run `cmake -S . -B cmake-build-debug -U ARSNOVAUI_PATH`. After the library change is available in its repository, update the submodule revision and verify the build against that revision. A sibling checkout can hide a missing submodule update.

## Tests

Build the unit and integration test executables before asking CTest to discover and run them.

```bash
cmake --build cmake-build-debug --target SequenceTree_Tests SequenceTree_GraphTests
ctest --test-dir cmake-build-debug --output-on-failure
```

### Choose a test target

| If the change affects | Target | Where to look |
|---|---|---|
| Traversal choices, counts or Luau behavior | `SequenceTree_Tests` | [Unit tests](../Tests/Unit) construct graphs directly and run Core without JUCE. |
| Converting a document to playback data, saving a patch or scheduling MIDI | `SequenceTree_GraphTests` | [Processor integration tests](../Tests/Integration/Processor) build a document through the processor and inspect playback. |
| Canvas gestures, menus, windows or interactions with the processor | `SequenceTree_GraphTests` | [Editor integration tests](../Tests/Integration/Editor) create the plugin and editor. `CanvasSettingsTests.cpp` exercises the editor's graph adapter. |

For example, if a count limit of four selects the wrong branch, start with [`WalkTests.cpp`](../Tests/Unit/Traversal/WalkTests.cpp). If the same shape should behave identically as a modulator, check `ModulatorWalkTests.cpp` too. If the choice is right but the sound comes late, check [`PlaybackTests.cpp`](../Tests/Integration/Processor/Playback/PlaybackTests.cpp) for the MIDI sample positions.

### Add a test

Choose the smallest test that exposes the decision, regression or invariant. Confirm that the test fails when the behavior it protects breaks. Keep setup, action and expected result visible in that order. Check visual placement in the running editor.

1. Add the case to the feature's existing file. For a new file, mirror the feature's path in the appropriate test directory and register the file on its target in the root `CMakeLists.txt`.
2. Reuse [`Tests/Support`](../Tests/Support) for setup needed by multiple files. `TraversalShapes` builds small graphs, `ScriptFixture` supplies a script context, and `ProcessorHarness` and `EditorHarness` construct larger fixtures. Saved inputs live in `Tests/Fixtures` and are located through `SEQUENCETREE_TEST_FIXTURES`.
3. For a hand-built node, set `subLoopCountLimit` and `switchCountLimit` to 1 to match the document defaults. A zero sub-loop limit would repeat the branch indefinitely. [`walkPrimary`](../Tests/Support/TraversalWalks.cpp) shows how to bind the count table to a `NodeRowSlab` before starting a traversal. The storage must outlive the traversal using it.

### Check headers and includes

```bash
python3 CMake/CheckHeaderOverviews.py
python3 CMake/CheckLayers.py --check
```

CTest runs both checks and their fixture tests. For a dependency cycle, `python3 CMake/CheckLayers.py --json` reports the include sites. A clean scan verifies the literal include paths. The compiler and linker still need to check the build.

### RealtimeSanitizer

Use a separate directory outside the checkout for a compiler with `-fsanitize=realtime` support. The example uses Homebrew LLVM on Apple silicon and Ninja on your path. Set `CMAKE_MAKE_PROGRAM` as above if you use CLion's Ninja.

```bash
rt_build="${TMPDIR:-/tmp}/SequenceTree-realtime"
cmake -S . -B "$rt_build" -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_C_COMPILER=/opt/homebrew/opt/llvm/bin/clang \
  -DCMAKE_CXX_COMPILER=/opt/homebrew/opt/llvm/bin/clang++ \
  -DSEQUENCETREE_REALTIME_SANITIZER=ON
cmake --build "$rt_build" --target SequenceTree_RealtimeTests
"$rt_build/SequenceTree_RealtimeTests"
```

This configuration disables plugin copying and assertions. It checks calls reached from `processBlock` while a simulated host plays, edits, retimes, seeks and stops. A report identifies a potentially blocking operation such as a system allocation or lock. Keep the call stack with the failing scenario.

### Check in a host

Load the intended format in a DAW and [connect the virtual port](../README.md#getting-started) to an instrument. Play a short branch, change its timing, move the host playhead and stop. Listen for notes that start late or fail to release. Close and reopen the editor during playback, then save and reopen the project. Check the restored graph, window size and display scaling. The test executables do not exercise a DAW's routing and window management.

## Code Overview

### Directory Responsibilities

Each folder under `Source/` is a C++20 named module with its own static library. The root `CMakeLists.txt` lists every file explicitly: a class's interface file (`.cppm`) under its library's `FILE_SET CXX_MODULES`, and its `.cpp` as a private source of the same library. A file left out of the list is left out of the build.

| Directory | What belongs here |
|---|---|
| `Source/Core` | `SequenceTree.Core` holds the graph model, traversal decisions and Luau runtime. It runs without JUCE. |
| `Source/Processor` | `SequenceTree.Processor` owns the document, builds snapshots, schedules MIDI events and communicates with the editor. `PluginProcessor.cppm` declares the processor. |
| `Source/Editor` | `SequenceTree.Editor` draws the graph and translates gestures into document edits. `PluginEditor.cppm` declares the editor window. |
| `Source/Plugin` | `SequenceTree.Plugin` holds `SequenceTreePlugin`, the processor that creates the editor, and `createPluginFilter`. `Standalone/` holds the standalone application and its window. |
| `Source/Libraries` | `SequenceTree.Libraries` and `SequenceTree.Interface` export JUCE and ArsNovaUI to the other modules. `GenerateLibraryModules.py` in `CMake/` writes them. |

### Add a class

A class is two files in the folder of the system it serves. `GraphState.cppm` is the interface: it declares `export module SequenceTree.Processor:GraphState;`, imports what it needs (`import std;` for the standard library) and then carries the overview block. A `module;` section before the declaration holds only the headers that bring macros. `GraphState.cpp` starts with `module SequenceTree.Processor;` and defines the functions. Add `export import :GraphState;` to the module's primary interface, `Processor.cppm` at the top of the module's folder, and list both files in CMake.

Mark a declaration `export` only when another module names it. Inside the module every declaration is visible to any unit that imports its partition (`import :GraphState;`). Another module imports the whole module (`import SequenceTree.Processor;`) and sees only the exported declarations. A declaration exported only so tests can reach it is listed under `testOnly` in `CMake/layers.json`, and the layer check refuses it to every other module.

JUCE and ArsNovaUI come from `import SequenceTree.Libraries;`, or `import SequenceTree.Interface;` in the editor, never from an `#include` in the unit. An include would copy the library into the unit, and every importer of the unit would load the copy. Macros do not cross an import, so a unit that uses `jassert` or another JUCE macro includes `"Libraries/JuceMacros.h"`. A unit that names a `juce::Colours` constant also includes `<juce_graphics/juce_graphics.h>`: JUCE gives those constants internal linkage, and no module can export them. After moving JUCE or ArsNovaUI, run `python3 CMake/GenerateLibraryModules.py` to rewrite the library modules. The script reads the headers as they compile on the machine it runs on. A name JUCE declares only under a platform condition, such as `NSViewComponent` under `JUCE_MAC`, is exported under the same `#if`, so the modules written on macOS compile on Linux.

The standard library comes from `import std;`, the module the C++ library itself provides, never from `#include <vector>` in the unit. A unit sees only the names its own `module;` section includes, never those a module it imports includes, so without the module every unit would repeat its own standard includes. `import std;` gives every standard name, so nothing is listed or regenerated when code names a new one. A unit that uses a standard macro still includes the header that defines it: `<cassert>` for `assert`, `<clocale>` for `LC_NUMERIC`. The root `CMakeLists.txt` builds the module from the source the C++ library ships, which it finds through `CMAKE_CXX_STDLIB_MODULES_JSON`: `CMake/LLVMToolchain.cmake` sets that on macOS, and a build with another toolchain passes the path of its `libc++.modules.json`. CMake 4.5 and later build the module themselves from the same file, so the project's own `SequenceTreeStandard` target is built only by older CMake.

Read `CMake/layers.json` from top to bottom. A unit can import a partition in the same directory or in a directory on a later row, and another module only when that module ranks below it. Distinct directories on the same row are independent. Give each new directory its own place in the list, including subdirectories. `python3 CMake/CheckLayers.py --check` reports a violation.

For example, `Editor/Canvas/Gestures` can use `Editor/Canvas`. A canvas that needs to call the active tool can use the `CanvasToolHandler` interface in `Editor/Canvas/Tools`. This keeps the canvas independent of the gesture router.

### Find the code that makes a decision

- **Creating a node.** `GraphDocument` translates a gesture into a document edit. `NodeFactory` supplies starting values and inheritance. `GraphState` writes the graph. Look in `Processor/Document/Schema` for property names, typed access and the defaults used when loading old patches.
- **Changing timing.** `ArrowInfo::Settings` defines how distance becomes time. `RTGraphConverter` applies that calculation to a connection. `NotePlan` separates step time from sounding time. `NoteScheduler` writes the resulting MIDI events. See [one playback step](Architecture.md#23-playback).
- **Changing a rule.** `ScriptDeclarations.h` defines the names and types the checker sees. `ScriptBindings.cpp` implements them at runtime. Update both, [the language reference](ScriptingLanguage.md) and `ScriptTypeCheckTests.cpp` together when adding a property. `SequenceTreeDocs` embeds the reference in the binary. `ProjectWorkspaceSync::writeGuide` copies it into the workspace, so keep its links usable outside the repository.
- **Changing the Luau runtime.** [CMakeLists.txt](../CMakeLists.txt) configures number parsing and formatting for Luau. `ScriptTextFormat` avoids locale locks during playback. Check `ScriptTextFormatTests.cpp` and the sanitizer target when changing those calls.
- **Saving a patch.** `PluginDocument::createState` collects the saved trees. `StateJson` handles the file representation. `SequenceTreeAudioProcessor::acceptsRestoredTree` checks the schema before restore. Test older files as well as a round trip through the current writer.

### Editor components

Start in `Source/Editor/`. The window, keyboard commands and warnings live at this level. `Bars/` holds the title bar, the bottom bar, the canvas frame and the panes and controls they show (`BindPane`, `OrnamentPane`, `PaintSettingsPane`, `PatchControls`, `TransportControls`). `Menus/` holds the side `MenuBar`, the `MenuArea` panel it opens and the menus shown there (`NodeMenu` with `NodePropertyEditors`, `TraversalMenu`).

`Canvas/` contains the graph view and its document adapter. `Canvas/Gestures/` contains `NodeController`, `SelectionGestures` and `NotePreviewGestures`. The interface in `Canvas/Tools/CanvasToolHandler.h` defines how each tool handles activation and mouse events.

A system folder holds what lives on or acts on the canvas for that system. For example, `Nodes/` contains the node, modulator, root and traversal flag components, and `Arrows/` contains the arrow, its right-click menu and duration gestures. `Encapsulation/` owns the grouping gestures and view. `Paint/` holds the field and its settings.

In `Ornaments/`, look in `Library/` for selecting a figure and the toolbar beside the list, `Builder/` for editing one and `Marks/` for applying the figure to the graph. `Rules/` holds the script editor and `Rules/Console/` holds the console, error log and project terminal.

### How components get what they need

Pass the narrowest object a component uses by reference. A component that only reads the graph takes `GraphState&`. A component that already has `GraphDocument` can reach its graph and undo manager there. A container that only arranges components takes those components already built. `EditorWorkspace` constructs the two menus and passes them to `MenuArea`.

Put a window with the object that can supply its dependencies. The editor opens the rules window through `MenuArea::onRulesOpened`. The menu only needs to signal the request. `ArrowMenu` already has the graph and undo manager, so it can open `ArrowTraversalGate` itself.

Write library types with their namespace, such as `ArsNovaUI::Theme`. Include the defining header. Avoid forward declarations of library types and `using namespace` directives.

The editor installs `ArsNovaUI::CustomLookAndFeel` and JUCE passes it to child components. Call `CustomLookAndFeel::get` only after the component has a parent with the right look and feel or has set its own. A popup root needs an explicit look and feel. A component that needs colors during construction can take a theme reference.

### Header documentation

Follow [Writing C++ header overviews](HeaderOverviews.md) when adding a header or changing the behavior it explains. Check the responsible header even when only the implementation changed. The same standard applies to test helpers.

### Data Flow

To trace a problem across threads, start with [snapshot publication, script compilation and display updates](Architecture.md#4-how-the-parts-talk). For a display problem, compare the document with the canvas listener's updates. For a playback problem, inspect the published snapshot and the MIDI events the processor produced from it.
