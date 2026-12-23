# SequenceTree architecture

When you drag a note, the editor moves a shape on the canvas and playback changes the music. Both results come from the same edit to the graph. The editor reads the editable graph directly. Playback reads a **snapshot**, a version of the graph and its traversal rule that stays available for one complete audio block.

This guide follows that edit from the canvas to a receiving instrument. For gestures, see [Drawing a graph](UserGuide.md#drawing-a-graph) in the user guide. For build commands and file placement, see the [development guide](Development.md).

## 1. The two roots

The processor owns what a plugin instance needs to keep playing with its window closed. The editor owns what the user sees and interacts with while the window is open.

In `Source/Processor/PluginProcessor.cpp`, `createPluginFilter` creates a `SequenceTreeAudioProcessor`. When the host needs a window, it calls `SequenceTreeAudioProcessor::createEditor`. The implementation lives in `Source/Editor/PluginEditor.cpp`, where it can construct a `SequenceTreeAudioProcessorEditor` without introducing an editor include in the processor directory.

The processor also owns `projectTerminal`. Each editor can open the rules window on the same terminal session. Closing the editor releases the views while the processor retains the document, undo history, terminal session and playback state.

![The processor retains the document, playback and output channels. The editor owns the workspace and auxiliary windows.](media/architecture-ownership.svg)

## 2. The processor

### 2.1 Document

The **message thread** handles user input and edits. `PluginDocument` holds the patch and the undo history. Its `GraphState` stores nodes and their connections in `nodeMap`, a JUCE `ValueTree`. A `ValueTree` represents data as named properties and child trees. When a property changes, registered listeners can react to it.

For example, moving a child changes its position. `ArrowBindingOps::syncPitchBindings` updates pitches that depend on the movement. `TraversalState` supplies the settings of the voices assigned to roots. `EncapsulationOps` tracks which nodes belong to a group. The document owns the clipboard, so copied nodes remain available after the editor closes.

Two other parts of the patch affect what a node plays.

- `TraversalRuleState` stores rule source, folders and the active rule ID. `ProjectWorkspaceSync` writes the rules to a workspace and imports external edits as undoable changes.
- `OrnamentLibraries` stores the patch's figures. The playback graph can use a completed figure as soon as the user edits it. `PublishedLibraries` reads the separate copies on disk and writes a chosen figure when the user publishes it.

The processor keeps host parameters such as transpose and tempo in `valueTreeState`. `PluginDocument::createState` combines the patch data and parameter state for saving. `StateJson` converts the tree's XML representation to the JSON stored in a `.sqtree` file.

A host can request a save on a different thread. `StateCopy` builds a complete copy on the message thread after edits pause. If the copy is stale, the requesting thread can wait briefly for a refresh. If that wait expires, the host receives the last complete copy.

### 2.2 Audio model

The **audio thread** has a deadline for each call to `SequenceTreeAudioProcessor::processBlock`. The short interval covered by one call is an **audio block**. Converting the editable document on the message thread lets playback work with prepared data for that interval.

1. `RTGraphBuilder::handleAsyncUpdate` collects the trees affected by edits. A change confined to timing can refresh durations without rebuilding every node.
2. `RTGraphConverter` reads the document and builds playback nodes and connections. `ArrowInfo::Settings::durationFromDelta` converts the distance along each time-bound axis to milliseconds. A fixed interval overrides that calculation.
3. `AudioSnapshotPublisher::publishGraphs` merges replacements with unchanged nodes in a `GraphSnapshot::NodeMap`. It chooses the starting root and publishes a snapshot that retains the current `ScriptProgram`. Moving a node therefore preserves the script's variables.

A rule edit can replace the program while retaining the graph. The [threading section](#4-how-the-parts-talk) explains when playback sees either change.

### 2.3 Playback

`SequenceTreeAudioProcessor::processBlock` reads the snapshot, host playhead and parameter values. It clears the audio and MIDI buffers and passes the block information to `PlaybackEngine::processBlock`. SequenceTree generates MIDI events. A connected instrument turns those events into sound.

**Starting a voice.** `TraversalSession::startTraversalsFromFirstRoot` starts the traversals assigned to the root identified by `startRootId`. `AudioSnapshotPublisher::findStartRootId` chooses the first root in node ID order without an incoming connection. If all roots have incoming connections, it chooses the first root in that order.

**Choosing the next node.** Each running voice has a `TraversalLogic` in a `TraversalPool`. Its `ChildSelector` keeps the voice's counts in a `NodeStateTable`. When a step ends, `EventManager` calls `TraversalDispatcher::handleExpiredNote`. The dispatcher can repeat the current note or ask `TraversalStepper` to advance.

- For the built-in choice, `RuleContext::eligibleChild` excludes unavailable connections. `TraversalRule::selectChild` checks each positive count limit against the parent's departure count. `WeightedPick` applies probability weights among the highest qualifying limits.
- For a [scripted choice](ScriptingLanguage.md#script-structure), `ScriptRun` calls the rule's functions. `TraversalStepper` handles the script's requests to advance and play a note. A trial call can find the next destination without committing changes to the voice's counts.
- `ModulatorWalk` tracks a second path through the modulators attached to a branch. Its current node can change the pitch and timing of the main voice.

**Scheduling a note.** `TraversalDispatcher::pushNote` coordinates the note with chords, flags and connections to other roots. `NotePlan` determines the pitch and timing from the graph, active alternative, script and modulator. The interval until the next step and the length of the sounding note can differ. For a 500 ms step with a duration ratio of 0.5 at normal speed, `NoteScheduler` releases the note after 250 ms. The traversal still advances at 500 ms.

**Following the host.** When playhead sync is enabled and the host jumps, `TraversalSession::beginReplay` reconstructs the walks at the new position. Replay proceeds from the first root in short intervals. A long jump can take several audio blocks. Playback suppresses intervening notes and `AudioUIBridge` records the resulting display changes so the editor can show the final state.

### 2.4 Output channels

`NoteScheduler` writes MIDI note-on and note-off messages into the block's `juce::MidiBuffer`. The plugin build sets `NEEDS_MIDI_OUTPUT FALSE`, so a host may offer no plugin MIDI output bus.

For real-time playback and previews, `processBlock` also calls `VirtualMidiOutput::mirrorBlock`. Each event has a sample position within the block. The method converts that position to a scheduled time and queues the message. Each instance claims a port name no other port in the process holds, since CoreMIDI lists a new port only later. A dedicated sender thread sends due messages through the virtual MIDI port to applications that selected it as an input. Offline rendering skips this port.

`AudioUIBridge` carries playback information to the editor. `AudioCommandDrainer` reads highlights, arrow progress and counts for the canvas. `RulesBottomPanel` reads script output and faults. `PlaybackWarnings` tells the user when playback had to omit something, such as notes, traversals or node counts, and when an opened patch's rule does not compile. On the audio thread, `BridgeWriter` writes the messages of playback or of a preview into the bridge.

## 3. The editor

`SequenceTreeAudioProcessorEditor` applies pending restored state and builds the canvas before subscribing to `onStateRestored`. A later load lets the processor notify the open editor to rebuild. The editor clears the callback before releasing its windows and listeners.

`EditorWorkspace` constructs `NodeCanvas`, `NotePreviewGestures` and `NodeController` in that order. C++ destroys them in reverse order, so the controller can stop a preview or finish a paint stroke while the objects it uses still exist.

### 3.1 `NodeCanvas`

`NodeCanvas` displays the graph. It inherits the shared drawing and editing behavior of `NodeArrowCanvas` and `KitUI::EditCanvas`. `CanvasTreeListener` queues changes to the document. When `NodeCanvas::handleAsyncUpdate` runs, it drains playback commands and applies pending changes through the canvas's node and arrow managers. Undo and redo update the screen through the same listener.

### 3.2 `NodeController`

`NodeController` routes canvas input to the active tool or gesture. For example, when the user Shift-drags a child from a note, `KitUI::CanvasController` routes the drag to `NodeGestures`. `GraphDocument::addChildNode` calls `NodeFactory::create` to add the child to `GraphState`. The canvas listener and playback graph builder both see that change.

Holding Control and dragging the duration arrow takes a different path. `DurationArrowGestures::dragTo` changes the sounding fraction used by `NotePlan`. The next node stays in place, so its start time stays the same.

### 3.3 Bars and menus

`Titlebar` provides the creation modes, transport, patches and note preview. `BottomBar` provides tools including paint, grouping and ornaments. `MenuArea` displays the traversal and node menus that the workspace builds.

The editor opens `TraversalRulesWindow` for the rule selected in the rules list. Viewing a rule and selecting it for playback are separate actions. In `OrnamentWindow`, `OrnamentFigureController` edits the figure through `FigureDocument`, and `OrnamentCanvas` displays the result.

### 3.4 KitUI

KitUI, the component library of the [JuceKit](../External/JuceKit) submodule, supplies the reusable canvas, viewport, controls, theme and window components. The graph and ornament editors both use its canvas framework. Their document adapters decide whether a gesture changes the graph or an ornament figure.

## 4. How the parts talk

![The message thread prepares edits and preview requests. Playback reads them at block boundaries and queues changes for the display.](media/architecture-dataflow.svg)

### Keeping a snapshot alive

`AudioSnapshotPublisher::publish` stores the new snapshot pointer atomically. `BlockScope` calls `beginBlock` to load one pointer for the audio thread and `endBlock` when processing finishes. A publication during a block therefore leaves the running block on its original snapshot.

The counter `blockEpoch` is odd during a block. If the message thread replaces a snapshot while the counter is odd, the publisher keeps the old snapshot with that counter value. After the counter advances, `collectRetiredSnapshots` can release the old snapshot on the message thread.

### Editing a live rule

In the rules window, `RulePageCompiler` compiles the open rule to show diagnostics. The user can view a different rule from the one controlling playback.

`ActiveRulePublisher` listens to `TraversalRuleState`. Making another rule active compiles and publishes it at once. When the active rule's source changes, a timer waits for a 250 ms pause in typing, and `RuleCompiler` then compiles the text on a background thread. Only a successful compilation replaces the program. Renaming a folder leaves the playing script's variables intact.

The compiler runs the script's top level before publication. During playback, Luau allocates from a reserved `ScriptMemoryPool`. `ScriptRun` limits work and memory per call. `EventManager::processEvents` also checks a block allowance during real-time processing. See [limits and errors](ScriptingLanguage.md#limits-and-errors) for the consequences a script author can observe.

### Transport, previews and display updates

The standalone transport writes `standalonePlayRequested`. The plugin follows the host's play state. `NotePreviewGestures` puts preview requests into `previewRequests`, a queue that `TraversalSession::playPreview` reads in order. Preview traversals use a separate pool so auditioning a branch leaves the main traversal's counts intact. They share the main traversals' `AudioUIBridge`, so `playPreview` delivers their highlights and prints directly even while a replay is recording.

Restoring another patch or project publishes the new graph and script in one snapshot with a higher `Snapshot::restoreCount`. The first block that sees the new count ends the old patch's notes, walks, previews and replay, and playback starts from the new patch's first root. If the new patch's active rule does not compile, the snapshot holds no script, playback uses the built-in walk, and the editor shows the error.

The editor's `audioCommandFrames` callback runs on display refresh. It checks for transport changes and pending canvas commands. Playback can continue with the window closed because the audio thread can write to fixed-size queues without waiting for the editor. A full `CommandFifo` drops an incoming command and records the overflow.

## 5. Folders and dependency direction

Each folder under `Source/` is a C++20 named module. `SequenceTree.Editor` handles gestures and draws the document. It imports `SequenceTree.Processor`, which owns the document, playback and communication with the editor. Both import `SequenceTree.Core` for the graph model, traversal decisions and Luau runtime. Core runs without JUCE. `SequenceTree.Plugin` imports the editor and the processor and joins them in `SequenceTreePlugin`.

A module sees only the declarations another module marks `export`, and the compiler refuses an import against the direction, because a library can import only the libraries it links. Inside a module, no two directories may depend on each other, directly or through others, and the layer check reports a cycle. For example, the editor can issue commands to the processor. The processor reports a restore through `onStateRestored` without importing the editor. See [Directory responsibilities](Development.md#directory-responsibilities) before adding a file.

No module includes a JUCE or KitUI header. JUCE and KitUI reach the modules through two headers in `Source/Libraries/`, which the build compiles once each as header units. `JuceProcessor.h` holds what the processor may use, and `JuceInterface.h` adds JUCE's interface modules and all of KitUI for the editor and the plugin. A file imports one of them (`import "Libraries/JuceProcessor.h";`), so the compiler parses JUCE once instead of once per file, and the import carries JUCE's macros and constants as well as its declarations. The layer check holds each file to the library headers its imports reach, so the processor cannot reach the interface libraries. Luau, the operating system's calls, Catch2 and the standard library's macros come the same way, through headers the files import. [Header units: libraries and macros](Development.md#header-units-libraries-and-macros) describes them.

## 6. Tests

If a branch plays the wrong note, first check the choice in `SequenceTree_Tests`. These unit tests construct a graph directly. Then use `SequenceTree_GraphTests` to check whether the gesture created the expected document, whether the published graph reflects it and which MIDI events the processor scheduled. Both processor and editor integration tests run in this target.

The optional `SequenceTree_RealtimeTests` exercises playback under RealtimeSanitizer. It checks the paths the test actually runs. The [test instructions](Development.md#tests) cover the commands and the checks that still need a host.
