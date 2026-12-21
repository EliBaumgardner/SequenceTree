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
- The linker is GNU `ld`, which reads each static library once. The root `CMakeLists.txt` therefore links the plugin's library and the module libraries as one group (`plugin_libraries`), since the module libraries call the JUCE and KitUI code compiled into the plugin's library.

The Linux job in [tests.yml](../.github/workflows/tests.yml) builds and runs the core tests in a Debug tree, the README's configure command with `-DCMAKE_BUILD_TYPE=Debug`, and then builds the app in the same tree. One test reads numbers under a locale that writes a decimal comma, so it needs `de_DE.UTF-8`.

```bash
sudo apt-get install -y locales
sudo locale-gen de_DE.UTF-8
cmake --build build --target SequenceTree_Tests
build/SequenceTree_Tests
```

clang 21 and clang 22 sometimes crashed while compiling a module interface whose `module;` section included JUCE, the way the project took JUCE before its header units: a segmentation fault during code generation, in about one compile of such a file in twenty. Whether the header units meet the same crash on Linux is not yet known. If a build stops with a segmentation fault, run the build command again; it continues from the file that failed. The Linux job builds the app up to three times for the same reason. Homebrew's clang 23 on macOS has not shown the crash.

`SequenceTree_ProcessorTests` and `SequenceTree_GraphTests` build on Linux too. CI runs them on macOS only, and they are not yet known to pass on Linux: the two virtual MIDI port tests need the ALSA sequencer, and the editor tests need a display with a window manager.

### Working with JuceKit

CMake reads `JUCEKIT_PATH` to locate JuceKit, the shared library that holds the KitUI components and the build tooling. The default is the pinned [JuceKit submodule](../External/JuceKit). Its `Tools/` folder holds the toolchain file (`Toolchain.cmake`), the build functions (`JuceKit.cmake` includes them all; the root `CMakeLists.txt` calls `jucekit_project`, which reads `JuceKit.json`) and the layer and header checks; its `UI/` folder holds the KitUI components. The two are taken separately: `add_subdirectory(${JUCEKIT_PATH}/UI)` adds the KitUI target, and `include(${JUCEKIT_PATH}/Tools/JuceKit.cmake)` loads the tooling. SequenceTree supplies JUCE, so initializing the submodule's own JUCE checkout is unnecessary.

Make library changes in the JuceKit repository. To try a sibling checkout with the existing Debug configuration, set the path explicitly. The toolchain file is read only when a build directory is first configured, so a directory that already exists keeps the toolchain it was configured with.

```bash
cmake -S . -B cmake-build-debug -DJUCEKIT_PATH="$PWD/../JuceKit"
cmake --build cmake-build-debug --target SequenceTree_Standalone
```

To return to the submodule, run `cmake -S . -B cmake-build-debug -U JUCEKIT_PATH`. After the library change is available in its repository, update the submodule revision and verify the build against that revision. A sibling checkout can hide a missing submodule update.

### Header units: libraries and macros

The project's modules never include a library header. They import a header as a header unit, a header the build compiles once on its own. JUCE and KitUI come from two headers in `Source/Libraries/`:

| Header | Import it in | Holds |
|---|---|---|
| `JuceProcessor.h` | the processor and its tests | the JUCE modules the processor uses (core, events, data structures, graphics, audio basics, audio devices, audio processors) and the three KitUI identifier headers |
| `JuceInterface.h` | the editor, the plugin and the tests that open a window | everything in `JuceProcessor.h`, which it imports, plus `juce_gui_basics`, `juce_gui_extra` and every KitUI header |

A header unit is a header compiled on its own, once, and imported with `import "Libraries/JuceProcessor.h";`. The import gives the unit JUCE's declarations and also its macros (`jassert`, `JUCE_WINDOWS`, `JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR`) and its constants with internal linkage (`juce::Colours`), which a named module cannot carry. Nothing is generated: when the processor or the editor needs another JUCE module, such as `juce_dsp`, or JuceKit gains a header, add its `#include` to the header that should hold it.

The other headers imported this way are:

| Header | Holds | Imported by |
|---|---|---|
| `Libraries/Scripting.h` | Luau's C interface, compiler and type checker, and the TLSF allocator | the script compiler and runtime, `ScriptMemoryPool`, their tests |
| `Libraries/System.h` | the POSIX calls and, on macOS, CoreFoundation and the C locale calls made directly | `ScriptMemoryPool`, `HostTestPort`, the text formatter, the terminal and virtual MIDI tests |
| `Libraries/JuceStandalone.h` | `JuceInterface.h` plus JUCE's standalone window | the standalone application |
| `Libraries/EmbeddedDocs.h` | the scripting guide's text, which the build generates | `ProjectWorkspaceSync` |
| `Core/TrustedNonblocking.h` | the macro that marks a call the compiler cannot prove safe on the audio thread | the audio-thread code |
| `Tests/Support/Catch2.h` | Catch2's macros, generators and session | every test file |
| `JuceKit/StandardMacros.h` | the standard library's macros (`assert`, `errno`, `INT_MAX`, `LC_NUMERIC`), which `import std;` cannot carry | any file that uses one |

Using a header this way is writing its import. JuceKit reads the files' imports when CMake runs, finds each header as the compiler would (beside the file, then on the target's include path), and compiles it once with the settings of the lowest target that imports it, so `Scripting.h` finds Luau through what `SequenceTreeCore` links. Nothing in `CMakeLists.txt` names a header unit. The first import of a header that no file imported before is found when CMake runs again.

A header is imported only where the layer may use it. The layer check holds a file to the library headers that the headers it imports reach: a processor file that imports `JuceInterface.h` fails `SourceLayers`, because `JuceInterface.h` includes `juce_gui_basics` and KitUI, which `CMake/layers.json` denies the processor. A file names JUCE only after its import: a condition such as `#if JUCE_MAC` above the imports is never true, so a platform test there uses the compiler's own macro (`__APPLE__`).

Each of these headers imports `std` before its includes. Without that, clang keeps the header unit's own copy of `std::string` and the rest of the standard library, and a file that imports `std` but reaches the unit only through another module is refused their definitions.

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

1. Add the case to the feature's existing file. For a new file, mirror the feature's path in the appropriate test directory. The root `CMakeLists.txt` finds test files by folder (`Tests/Unit/` for `SequenceTree_Tests`, `Tests/Integration/Editor/` for `SequenceTree_GraphTests` and `Tests/Integration/Processor/` for `SequenceTree_ProcessorTests`), so the next build compiles the new file.
2. Reuse [`Tests/Support`](../Tests/Support) for setup needed by multiple files. `TraversalShapes` builds small graphs, `ScriptFixture` supplies a script context, and `ProcessorHarness` and `EditorHarness` construct larger fixtures. Saved inputs live in `Tests/Fixtures` and are located through `SEQUENCETREE_TEST_FIXTURES`.
3. For a hand-built node, set `subLoopCountLimit` and `switchCountLimit` to 1 to match the document defaults. A zero sub-loop limit would repeat the branch indefinitely. [`walkPrimary`](../Tests/Support/TraversalWalks.cpp) shows how to bind the count table to a `NodeRowSlab` before starting a traversal. The storage must outlive the traversal using it.

### Check headers and includes

```bash
python3 External/JuceKit/Tools/CheckHeaderOverviews.py Source Tests
python3 External/JuceKit/Tools/CheckLayers.py --check --layers CMake/layers.json
```

CTest runs both checks and their fixture tests. For a dependency cycle, `python3 External/JuceKit/Tools/CheckLayers.py --json --layers CMake/layers.json` reports the include sites. A clean scan verifies the literal include paths. The compiler and linker still need to check the build.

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

Each folder under `Source/` is a C++20 named module with its own static library. [JuceKit.json](../JuceKit.json) lists each module with its folder and the libraries it links, and `jucekit_project` in the root `CMakeLists.txt` declares them. A module is named by its folder, not its files: JuceKit collects every `.cppm` and `.cpp` under the folder whose module line names the module, so a new file is in the next build and a file whose first module line names another module, or no module, is left out.

| Directory | What belongs here |
|---|---|
| `Source/Core` | `SequenceTree.Core` holds the graph model, traversal decisions and Luau runtime. It runs without JUCE. |
| `Source/Processor` | `SequenceTree.Processor` owns the document, builds snapshots, schedules MIDI events and communicates with the editor. `PluginProcessor.cppm` declares the processor. |
| `Source/Editor` | `SequenceTree.Editor` draws the graph and translates gestures into document edits. `PluginEditor.cppm` declares the editor window. |
| `Source/Plugin` | `SequenceTree.Plugin` holds `SequenceTreePlugin`, the processor that creates the editor, and `createPluginFilter`. `Standalone/` holds the standalone application and its window. |
| `Source/Libraries` | the headers the build compiles as header units to give the modules JUCE, KitUI, Luau, the operating system's calls and the generated scripting guide: see [Header units: libraries and macros](#header-units-libraries-and-macros). |

### Add a class

A class is two files in the folder of the system it serves. `GraphState.cppm` is the interface: it declares `export module SequenceTree.Processor:GraphState;`, imports what it needs (`import "Libraries/JuceProcessor.h";` for JUCE, `import std;` for the standard library) and then carries the overview block. `GraphState.cpp` starts with `module SequenceTree.Processor;` and defines the functions. Nothing else names the files: the next build finds them, and the module's primary interface (`Processor.cppm`) re-exports every interface partition through `export import :Exports;`, a partition the build writes from the module lines it finds. A file whose module line changes to another module, or from an internal partition to an exported one, is picked up when CMake runs again.

Mark a declaration `export` only when another module names it. Inside the module every declaration is visible to any unit that imports its partition (`import :GraphState;`). Another module imports the whole module (`import SequenceTree.Processor;`) and sees only the exported declarations. A declaration exported only so tests can reach it is listed under `testOnly` in `CMake/layers.json`, and the layer check refuses it to every other module.

A partition that only the module's own `.cpp` files use is internal: it declares `module SequenceTree.Processor:Detail;`, without `export`, and is not re-exported. Each implementation unit that needs it imports it by name (`import :Detail;`).

The standard library comes from `import std;`, the module the C++ library itself provides, never from `#include <vector>` in the unit. A unit sees only the names its own `module;` section includes, never those a module it imports includes, so without the module every unit would repeat its own standard includes. A unit that uses a standard macro imports `"JuceKit/StandardMacros.h"`, which holds `assert`, `LC_NUMERIC` and the rest. `jucekit_standard_library` builds the module from the source the C++ library ships, which it finds through `CMAKE_CXX_STDLIB_MODULES_JSON`: JuceKit's `Toolchain.cmake` sets that on macOS and Linux, and a build with another toolchain passes the path of its `libc++.modules.json`.

No two directories may depend on each other, directly or through other directories. The order a reader sees in the folders follows from that: `Editor/Canvas/Gestures` can use `Editor/Canvas`, so `Editor/Canvas` cannot use it back, and a canvas that needs to call the active tool uses the `CanvasToolHandler` interface in `Editor/Canvas/Tools`. `python3 External/JuceKit/Tools/CheckLayers.py --check --layers CMake/layers.json` reports a cycle with the include sites that close it. `CMake/layers.json` names the folders to scan, the library headers each folder may not include and the declarations exported only for tests.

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

Write library types with their namespace, such as `KitUI::Theme`. Include the defining header. Avoid forward declarations of library types and `using namespace` directives.

The editor installs `KitUI::CustomLookAndFeel` and JUCE passes it to child components. Call `CustomLookAndFeel::get` only after the component has a parent with the right look and feel or has set its own. A popup root needs an explicit look and feel. A component that needs colors during construction can take a theme reference.

### Header documentation

Follow [Writing C++ header overviews](HeaderOverviews.md) when adding a header or changing the behavior it explains. Check the responsible header even when only the implementation changed. The same standard applies to test helpers.

### Data Flow

To trace a problem across threads, start with [snapshot publication, script compilation and display updates](Architecture.md#4-how-the-parts-talk). For a display problem, compare the document with the canvas listener's updates. For a playback problem, inspect the published snapshot and the MIDI events the processor produced from it.
