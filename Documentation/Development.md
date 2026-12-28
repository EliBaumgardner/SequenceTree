# SequenceTree development guide

Build the standalone app to check a change in the editor. Run the processor cases in `SequenceTree_ProcessorTests` to check the MIDI a graph produces. The [architecture guide](Architecture.md) follows the same graph from dragging a note to sending its MIDI messages to an instrument.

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

Skip this step for a directory already configured by CLion. JuceKit's toolchain finds Homebrew's LLVM, and Ninja on your path or CLion's copy.

```bash
cmake -S . -B cmake-build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
```

The [README](../README.md#building) gives the Release configuration. The only other build directory these checks need is the [RealtimeSanitizer build](#realtimesanitizer), which compiles with the sanitizer and installs nothing.

### Build on Linux

The [README](../README.md#linux) gives the Linux packages and the configure command. The app (`SequenceTree_Standalone`), the VST3 plugin (`SequenceTree_VST3`) and the three test programs build on Linux; the AU plugin is a macOS format. Building `SequenceTree_VST3` copies the plugin to `~/.vst3`.

- The compiler is clang 23 or later with its own C++ library. Ubuntu's clang 21 and clang 22 refuse a library header that follows `import std;` in an imported header, and GCC cannot read the project's module interfaces. JuceKit's `Toolchain.cmake` picks the newest clang, adds `-stdlib=libc++`, which selects LLVM's library over GCC's, and finds the file that says where that library keeps the source of its `std` module.
- CMake configures JUCE even for the core tests, so JUCE's development packages are installed for every target.
- The linker is GNU `ld`, which reads each static library once. JuceKit's `jucekit_link_plugin` therefore links the plugin's library and the module libraries as one group (the `SequenceTreeProgram` target the programs link), since the module libraries call the JUCE and KitUI code compiled into the plugin's library.

The Linux job in [tests.yml](../.github/workflows/tests.yml) builds and runs the core tests in a Debug tree, the README's configure command with `-DCMAKE_BUILD_TYPE=Debug`, and then builds the app in the same tree. One test reads numbers under a locale that writes a decimal comma, so it needs `de_DE.UTF-8`.

```bash
sudo apt-get install -y locales
sudo locale-gen de_DE.UTF-8
cmake --build build --target SequenceTree_Tests
build/SequenceTree_Tests
```

`SequenceTree_ProcessorTests` and `SequenceTree_GraphTests` build on Linux too. CI runs the processor tests tagged `[publisher]` there under ThreadSanitizer: the snapshot hand-over and a patch edited, published and saved while blocks play. It runs both programs in full on macOS only, built with AddressSanitizer and UndefinedBehaviorSanitizer, and they are not yet known to pass on Linux: the five virtual MIDI port tests need the ALSA sequencer, and the editor tests need a display with a window manager.

### Working with JuceKit

CMake reads `JUCEKIT_PATH` to locate JuceKit, which holds what this plugin shares with Kit-Cat and the build tooling. The default is the pinned [JuceKit submodule](../External/JuceKit). Its `Tools/` folder holds the toolchain file (`Toolchain.cmake`), the build functions (`JuceKit.cmake` includes them all; the root `CMakeLists.txt` calls `jucekit_plugin`, `jucekit_project`, which reads `JuceKit.json`, and `jucekit_test`) and the layer and header checks. Its `Core/` folder is the module `JuceKit.Core`, which a file takes with `import JuceKit.Core;`. `JuceKit.json` names that module without a folder, so `jucekit_project` builds it from JuceKit's with this project's settings. The namespace says which side of the plugin a part is for: `KitUI` holds the components a window is built from, and `JuceKit` holds what the processor uses without a window, such as the queues between threads, patch files and the undo history. SequenceTree supplies JUCE, so initializing the submodule's own JUCE checkout is unnecessary.

Make library changes in the JuceKit repository. To try a sibling checkout with the existing Debug configuration, set the path explicitly. The toolchain file is read only when a build directory is first configured, so a directory that already exists keeps the toolchain it was configured with.

```bash
cmake -S . -B cmake-build-debug -DJUCEKIT_PATH="$PWD/../JuceKit"
cmake --build cmake-build-debug --target SequenceTree_Standalone
```

To return to the submodule, run `cmake -S . -B cmake-build-debug -U JUCEKIT_PATH`. After the library change is available in its repository, update the submodule revision and verify the build against that revision. A sibling checkout can hide a missing submodule update.

### Header units: libraries and macros

The project's modules never include a library header. They import a header as a header unit, a header the build compiles once on its own. JUCE comes from two headers JuceKit provides:

| Header | Import it in | Holds |
|---|---|---|
| `JuceKit/JuceProcessor.h` | the processor and its tests | the JUCE modules a processor uses (core, events, data structures, graphics and the audio modules); JUCE's audio processor module includes its window modules, so the layer check denies the processor their class names (`juce::Component` and the rest, in `JuceKit.json`) |
| `JuceKit/JuceInterface.h` | the editor, the plugin and the tests that open a window | everything in `JuceProcessor.h`, which it imports, plus `juce_gui_basics` and `juce_gui_extra` |

The import gives the unit JUCE's declarations and also its macros (`jassert`, `JUCE_WINDOWS`, `JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR`) and its constants with internal linkage (`juce::Colours`), which a named module cannot carry. KitUI is not in either header: it is part of the module `JuceKit.Core`. When the processor or the editor needs another JUCE module, such as `juce_dsp`, add its `#include` to the header that should hold it, in JuceKit's `Core/Include/JuceKit/`.

The other headers imported this way are:

| Header | Holds | Imported by |
|---|---|---|
| `Libraries/Scripting.h` | Luau's C interface, compiler and type checker, and the TLSF allocator | the script compiler and runtime, `ScriptMemoryPool`, their tests |
| `Libraries/JuceStandalone.h` | `JuceInterface.h` plus JUCE's standalone window | the standalone application |
| `SequenceTreeDocs.h` | the scripting guide's text; the build writes this header from `Documentation/ScriptingLanguage.md` | `WorkspaceFiles` |
| `JuceKit/System.h` | the operating system's own calls: POSIX and, on macOS, CoreFoundation and the C locale calls | `ScriptMemoryPool`, the text formatter, the terminal and virtual MIDI tests |
| `JuceKit/TrustedNonblocking.h` | the macro that marks a call the compiler cannot prove safe on the audio thread | the audio-thread code |
| `JuceKit/InlineVector.h` | a vector with a fixed capacity and no allocation | the script runtime and the display queues |
| `JuceKit/Catch2.h` | Catch2's macros, generators and session | every test file |
| `JuceKit/StandardMacros.h` | the standard library's macros (`assert`, `errno`, `INT_MAX`, `LC_NUMERIC`), which `import std;` cannot carry | any file that uses one |

Using a header this way is writing its import. JuceKit reads the files' imports when CMake runs, finds each header as the compiler would (beside the file, then on the target's include path), and compiles it once with the settings of the lowest target that imports it, so `Scripting.h` finds Luau through what `SequenceTreeCore` links. Nothing in `CMakeLists.txt` names a header unit. The first import of a header that no file imported before is found when CMake runs again.

A header is imported only where the layer may use it. The layer check holds a file to the library headers that the headers it imports reach: a processor file that imports `JuceInterface.h` fails `SourceLayers`, which the `"layers"` section of `JuceKit.json` denies the processor. The same section denies the processor every `KitUI::` name: what the processor shares with the window (`CanvasIdentifiers`, `InterfaceIdentifiers`, `SymbolStroke`) is in namespace `JuceKit`. A file names JUCE only after its import: a condition such as `#if JUCE_MAC` above the imports is never true, so a platform test there uses the compiler's own macro (`__APPLE__`). The same happens in a file that never imports the header: no module import carries a macro, and the compiler leaves the code out without a word. The `JuceConditions` test fails on any file under `Source/` or `Tests/` that tests a `JUCE_` macro with no JUCE import above it.

A header in `Source/Libraries/` declares nothing itself, but the two there cannot be replaced by importing the library's own headers. A header that includes the standard library must import `std` before its includes, which Luau's and JUCE's headers do not do. Without that, clang keeps the header unit's own copy of `std::string` and the rest of the standard library, and a file that imports `std` but reaches the unit only through another module is refused their definitions.

## Tests

Build the unit and integration test executables before asking CTest to discover and run them.

```bash
cmake --build cmake-build-debug --target SequenceTree_Tests SequenceTree_ProcessorTests SequenceTree_GraphTests
ctest --test-dir cmake-build-debug --parallel --output-on-failure
```

A failed JUCE assertion fails the test that raised it, and so does an object JUCE finds leaked when the test program ends. The two programs that start JUCE count the assertion lines through JuceKit's `AssertionLog`, which the Debug build's `JUCE_LOG_ASSERTIONS=1` in the root `CMakeLists.txt` sends there. A Release build compiles assertions out, so only a Debug run checks them.

### Choose a test target

| If the change affects | Target | Where to look |
|---|---|---|
| Traversal choices, counts or Luau behavior | `SequenceTree_Tests` | [Unit tests](../Tests/Unit) construct graphs directly and run Core without JUCE. |
| Converting a document to playback data, saving a patch or scheduling MIDI | `SequenceTree_ProcessorTests` | [Processor integration tests](../Tests/Integration/Processor) build a document through the processor and inspect playback. |
| Canvas gestures, menus, windows or interactions with the processor | `SequenceTree_GraphTests` | [Editor integration tests](../Tests/Integration/Editor) create the plugin and editor. |

For example, if a count limit of four selects the wrong branch, start with [`WalkTests.cpp`](../Tests/Unit/Traversal/WalkTests.cpp). If the same shape should behave identically as a modulator, check `ModulatorWalkTests.cpp` too. If the choice is right but the sound comes late, check [`PlaybackTests.cpp`](../Tests/Integration/Processor/Playback/PlaybackTests.cpp) for the MIDI sample positions.

### Add a test

Choose the smallest test that exposes the decision, regression or invariant. Confirm that the test fails when the behavior it protects breaks. Keep setup, action and expected result visible in that order. Check visual placement in the running editor.

1. Add the case to the feature's existing file. For a new file, mirror the feature's path in the appropriate test directory. The root `CMakeLists.txt` finds test files by folder (`Tests/Unit/` for `SequenceTree_Tests`, `Tests/Integration/Editor/` for `SequenceTree_GraphTests` and `Tests/Integration/Processor/` for `SequenceTree_ProcessorTests`), so the next build compiles the new file.
2. Reuse [`Tests/Support`](../Tests/Support) for setup needed by multiple files. `TraversalShapes` builds small graphs, `ScriptFixture` supplies a script context, and `ProcessorHarness` and `EditorHarness` construct larger fixtures. Saved inputs live in `Tests/Fixtures` and are located through `SEQUENCETREE_TEST_FIXTURES`.
3. For a hand-built node, set `subLoopCountLimit` and `switchCountLimit` to 1 to match the document defaults. A zero sub-loop limit would repeat the branch indefinitely. [`walkPrimary`](../Tests/Support/TraversalWalks.cpp) shows how to bind the count table to a `NodeRowSlab` before starting a traversal. The storage must outlive the traversal using it.

### Check headers and includes

```bash
python3 External/JuceKit/Tools/CheckHeaderOverviews.py Source Tests
python3 External/JuceKit/Tools/CheckConditions.py Source Tests
python3 External/JuceKit/Tools/CheckLayers.py --check
```

The layer check scans the test folders in the same tree as the source folders (`testRoots` in `JuceKit.json`), so two test folders that depend on each other fail it. Test files may use `testOnly` names. The third check reports a condition on a JUCE macro in a file that has not imported JUCE, where the condition is silently false. CTest runs the three checks (`SourceLayers`, `HeaderOverviews`, `JuceConditions`). For a dependency cycle, `python3 External/JuceKit/Tools/CheckLayers.py --json` reports the include sites. A clean scan verifies the literal include paths. The compiler and linker still need to check the build.

### RealtimeSanitizer

Use a separate directory outside the checkout. Homebrew's LLVM, which the toolchain picks, supports `-fsanitize=realtime`.

```bash
rt_build="${TMPDIR:-/tmp}/SequenceTree-realtime"
cmake -S . -B "$rt_build" -G Ninja -DCMAKE_BUILD_TYPE=Debug -DSEQUENCETREE_REALTIME_SANITIZER=ON
cmake --build "$rt_build" --target SequenceTree_RealtimeTests
"$rt_build/SequenceTree_RealtimeTests"
```

Every build, not only this one, refuses at compile time a function marked `[[clang::nonblocking]]` that calls one that may block (`-Werror=function-effects`). A call that was checked by hand is wrapped in `TRUSTED_NONBLOCKING`, and a helper the audio thread calls carries the attribute itself.

This configuration disables plugin copying and assertions. A simulated host plays a sequence, moves notes, changes tempo, jumps to a new song position and stops. A report identifies a potentially blocking operation such as a system allocation or lock. Keep the call stack with the failing scenario.

### Check in a host

Load the intended format in a DAW and [connect the virtual port](../README.md#getting-started) to an instrument. Play a short branch, change its timing, move the host playhead and stop. Listen for notes that start late or fail to release. Close and reopen the editor during playback, then save and reopen the project. Check the restored graph, window size and display scaling. The test executables do not exercise a DAW's routing and window management.

## Code Overview

### Directory Responsibilities

Choose the owner by asking what must still work with the editor closed. [Modules](Modules.md) explains the boundaries. [JuceKit.json](../JuceKit.json) pairs each module with a source folder. Inside that folder the module declaration determines which files belong to the target. A file with the wrong declaration can be left out of the build even if it sits beside the right class.

`Source/Libraries/` contains the headers for Luau and JUCE's standalone window. JuceKit supplies the system header. CMake generates the scripting guide header. See [Header units](#header-units-libraries-and-macros).

### Add a class

Put the interface and implementation beside the system they serve. For example, `GraphState.cppm` declares `export module SequenceTree.Processor:GraphState;`, imports its dependencies and carries the overview. The next build discovers the partition and generates the primary module interface. Declaring the primary interface by hand stops configuration.

`GraphState.cpp` starts with `module SequenceTree.Processor;`. It already sees the imports of the module's interface partitions. Repeat a header-unit import when the implementation needs a macro such as `jassert`. Import an internal partition or another module if the interface does not supply it. The layer check reports redundant module imports. Rerun CMake when changing a file's module declaration or switching a partition from internal to exported.

Mark a declaration `export` only when another module names it. Inside the module every declaration is visible to any unit that imports its partition (`import :GraphState;`). Another module imports the primary interface (`import SequenceTree.Processor;`) and sees only the exported declarations. A declaration exported only so tests can reach it is listed under `testOnly` in the `"layers"` section of `JuceKit.json`, and the layer check refuses it to every other module.

A partition that only the module's own `.cpp` files use is internal: it declares `module SequenceTree.Processor:Detail;`, without `export`, and is not re-exported. Each implementation unit that needs it imports it by name (`import :Detail;`).

The standard library comes from `import std;`, the module the C++ library itself provides, never from `#include <vector>` in the unit. A unit sees only the names its own `module;` section includes, never those a module it imports includes, so without the module every unit would repeat its own standard includes. A unit that uses a standard macro imports `"JuceKit/StandardMacros.h"`, which holds `assert`, `LC_NUMERIC` and the rest. `jucekit_standard_library` builds the module from the source the C++ library ships, which it finds through `CMAKE_CXX_STDLIB_MODULES_JSON`: JuceKit's `Toolchain.cmake` sets that on macOS and Linux, and a build with another toolchain passes the path of its `libc++.modules.json`.

No two directories may depend on each other, directly or through other directories. The order a reader sees in the folders follows from that: `Editor/Canvas/Gestures` can use `Editor/Canvas`, so `Editor/Canvas` cannot use it back, and a canvas that needs to call the active tool uses the `CanvasToolHandler` interface in `Editor/Canvas/Tools`. `python3 External/JuceKit/Tools/CheckLayers.py --check` reports a cycle with the include sites that close it. The `"layers"` section of `JuceKit.json` names the folders to scan, the libraries each folder may not use, the calls only certain folders may make and the declarations exported only for tests.

### Find the code that makes a decision

**A node has the wrong value.** First establish whether the problem appears on creation, reload or playback. [NodeFactory](../Source/Processor/Document/Graph/NodeFactory.cppm) applies inherited values. The types in [TypedProperties](../Source/Processor/Document/Schema/TypedProperties.cppm) supply defaults for missing fields in older patches. A freshly drawn node and an older one with a missing field can legitimately start differently.

**A new setting saves but the music stays the same.** A saved value has several independent obligations.

1. Keep its on-disk name stable in `ValueTreeIdentifiers`. Bind the typed value and its fallback in `TypedProperties`. Put its musical limits in `Core/Model`.
2. For a new node setting, decide whether to initialise it and whether a child should inherit it. Those decisions live in `DocumentSchema::nodeRows`.
3. Check which properties need to reach the audio thread. `DocumentSchema::playbackRows` tells the builder how each property affects playback. Changing the interval on an arrow can reuse the notes. Changing a pitch requires fresh node data. [PublishedGraphTests](../Tests/Integration/Processor/AudioModel/PublishedGraphTests.cpp) checks each property independently because a later rebuild could conceal a missed update.

**Undo takes two presses.** Start the transaction at the user action. A helper that is part of that action joins the caller's `JuceKit::Edit`. A paste may create many notes but the user expects to undo it in one step.

**A note ends early.** Compare the next start and the current release separately. If the next start is wrong, check the arrow's time binding and any explicit interval. If only the release moved, check the sounding fraction in [NotePlan](../Source/Processor/Playback/Dispatch/NotePlan.cppm). [DurationRatioPlaybackTests](../Tests/Integration/Processor/Playback/DurationRatioPlaybackTests.cpp) checks both times.

**A rule checks but fails in playback.** The type checker reads `ScriptDeclarations.cpp` and the interpreter uses `ScriptBindings.cpp`. When adding a property, change both, [the reference](ScriptingLanguage.md) and [the agreement tests](../Tests/Unit/Script/ScriptTypeCheckTests.cpp). CMake embeds the reference in the binary. `WorkspaceFiles` writes it into the patch workspace, so its links must work outside the repository.

**Changing the Luau runtime.** [CMakeLists.txt](../CMakeLists.txt) redirects numeric parsing and text formatting to avoid locale locks during playback. Check `ScriptTextFormatTests.cpp` and the sanitizer target when changing those calls.

**An older patch fails to load.** Check the file representation in `StateJson`, the processor's validation and the conversion in `LegacySpaces`. Test the older input directly. A round trip through the current writer cannot reveal a field that only an older writer omitted.

### Editor components

Window-wide commands and warnings live directly under `Source/Editor/`. Put a control in `Bars/` or `Menus/` according to where the user sees it.

For a new gesture, separate the decision about which action owns the press from the action itself. The mouse controller lives in `Canvas/Gestures/`. A Control-drag on a duration arrow belongs in `Arrows/`, while selecting the ends of a group belongs in `Encapsulation/`. A tool that needs to intercept mouse events implements the interface in `Canvas/Tools/`.

In the ornament window, `Ornaments/Library/` handles the list of phrases. Drawing notes and symbols belongs in `Ornaments/Builder/`. Attaching an ornament to a note on the main graph belongs in `Ornaments/Marks/`. The rules editor lives in `Rules/` and its console, error log and terminal live in `Rules/Console/`.

### How components get what they need

Pass the narrowest object a component uses by reference. A component that only reads the graph takes `GraphState&`. A component that already has `GraphDocument` can reach its graph and undo manager there. A container that only arranges components takes those components already built. `EditorWorkspace` constructs the two menus and passes them to `MenuArea`.

Put a window with the object that can supply its dependencies. The editor opens the rules window through `MenuArea::onRulesOpened`. The menu only needs to signal the request. `ArrowMenu` already has the graph and undo manager, so it can open `ArrowTraversalGate` itself.

Write library types with their namespace, such as `KitUI::Theme`. Import the module that declares it. Avoid forward declarations of library types and `using namespace` directives.

The editor installs `KitUI::CustomLookAndFeel` and JUCE passes it to child components. Call `CustomLookAndFeel::get` only after the component has a parent with the right look and feel or has set its own. A popup root needs an explicit look and feel. A component that needs colors during construction can take a theme reference.

### Header documentation

Follow [Writing C++ header overviews](HeaderOverviews.md) when adding a header or changing the behavior it explains. Check the responsible header even when only the implementation changed. The same standard applies to test helpers.

### Data Flow

To trace a problem across threads, start with [snapshot publication, script compilation and display updates](Architecture.md#4-how-the-parts-talk). For a display problem, compare the document with the canvas listener's updates. For a playback problem, inspect the published snapshot and the MIDI events the processor produced from it.
