# SequenceTree architecture

This is the technical companion to the [README](../README.md). It goes through the program from the top down. First come the two objects everything hangs from, then the layers inside each, then the classes inside each layer. The last sections cover how the parts talk across threads and which folders may depend on which. Build commands and contributor notes are in the [development guide](Development.md), and the language is in the [scripting guide](ScriptingLanguage.md).

## 1. The two roots

Every object in the program is owned, directly or through a chain of members, by one of two classes, the processor in `Source/Processor/` and the editor in `Source/Editor/`:

| Root | Created by | Lifetime | Owns |
|---|---|---|---|
| `SequenceTreeAudioProcessor` | the host (or the standalone wrapper) | the whole plugin instance | everything the sound depends on: the document, the audio model, playback and the output channels |
| `SequenceTreeAudioProcessorEditor` | `SequenceTreeAudioProcessor::createEditor` | only while the window is open | views and input: the canvas, the gesture router, the bars and menus |

<img src="media/architecture-ownership.svg" alt="Ownership tree: the processor owns four layers (document, audio model, playback, output channels); the editor owns the canvas, the gesture router, the bars and the window plumbing" width="100%">

*Figure 1. What owns what. A box inside a box is a member its container owns.*

The split follows lifetime. Closing the window destroys the editor and nothing else, so the processor must hold whatever playback, saving and undo need. This is why `undoManager` and `RTGraphBuilder` are processor members even though only the UI edits the graph: undo history survives a closed window, and an edit (a restored state, for example) still reaches the audio with no editor open.

The editor takes references to the processor objects it uses. `PluginEditor.cpp` defines the processor’s JUCE `createEditor` override, so processor code needs no editor headers. The processor publishes a restore notification on the message thread through the optional `onStateRestored` callback.

## 2. The processor

`SequenceTreeAudioProcessor`'s members fall into four layers. Each layer reads the one above it and is read by the one below it.

| Layer | Members | Folder | Thread |
|---|---|---|---|
| 1. Document | `valueTreeState`, and `document` (a `PluginDocument`) holding `graphState`, `traversalRuleState`, `ornamentLibraries`, `publishedLibraries`, `undoManager`, `ornamentUndoManager`, `patch`, `colourPresets`, `canvasSettings` | `Source/Processor/Document/`, including `Graph/`, `Schema/`, `Rules/` and `Ornaments/` | message |
| 2. Audio model | `rtGraphBuilder`, `snapshots` (`AudioSnapshotPublisher`) | `Source/Processor/AudioModel/`, with the structs in `Source/Core/Model/` | built on message, read on audio |
| 3. Playback | `playback` (`PlaybackEngine`), holding `traversalSession`, `eventManager`, `previewEventManager` and the transport atomics | `Source/Processor/Playback/`, with the walk in `Source/Core/Traversal/` | audio |
| 4. Output channels | `bridge` (`AudioUIBridge`), `virtualMidiOutput` | `Source/Processor/Channels/` | written on audio, read elsewhere |

### 2.1 Document

The document is the state that is saved. All of it is `juce::ValueTree` data, edited on the message thread through undoable transactions.

- **`GraphState`** owns `nodeMap`, the graph: one child tree per node with its position, limits, MIDI notes, and the list of arrows to its children. Every edit to the graph goes through `GraphState` or one of the three parts it owns, which callers reach as members (`graphState.encapsulation.dissolve(...)`):
  - `EncapsulationOps encapsulation`: group membership.
  - `ArrowBindingOps arrows`: arrow settings and pitch bindings.
  - `TraversalState traversals`: the traversal map.

  `GraphState` also listens to its own `nodeMap` to keep an id index (`getNode`, `getNodeParent`, `parentIdsOf`), so undo, redo and paste keep the index current without any extra code.
- **`TraversalRuleState`** holds the traversal-rule scripts, the folders they are sorted into, and which script is active. It is a separate document from the graph and shares only the save file.
- **`OrnamentLibraries`** holds the patch's own ornaments, grouped into libraries, and is saved with the patch. A new patch has none. Playback plays each ornament as it is edited, once its figure is complete. Each ornament taken from disk keeps a `PublishedOrnament` copy of the disk version, and `OrnamentFigure::statusOf` compares against it (draft, published, changes pending). Adding a library again (`addPublished`) takes the disk version of every ornament the patch has not edited and keeps the ones it edited.
- **`PublishedLibraries`** holds the ornament libraries saved on disk, one folder per library and one file per ornament, which every instance reads. Only publishing an ornament or importing a library writes to disk, and a publish writes that one ornament's file. A patch saved before patches kept their ornaments gets the ornaments its nodes use from here when it loads.
- **`valueTreeState`** (`AudioProcessorValueTreeState`) holds the host-automatable parameters: tempo multiplier, velocity, transpose and host sync.

Two more classes write the document. `NodeFactory` is a set of static functions that build new nodes and arrows out of `GraphState` calls and apply the creation defaults. `Clipboard` copies and pastes nodes; `PluginDocument` owns it, so a copy outlives the editor window, and `SelectionGestures` copies and pastes through it. Neither renders anything. The canvas only reacts to the trees they write.

`ProjectWorkspaceSync` mirrors the patch’s rules into a workspace on disk and imports external edits through the document’s undo manager. Its manifest holds patch and rule names. The processor owns `projectTerminal` so the terminal session can survive closing the editor. In a debug build inside a recognized DAW, `hostTestPort` serves status and state requests over loopback on the message thread.

### 2.2 Audio model

The audio thread cannot read a `ValueTree`. This layer turns the document into plain structs (`GraphSnapshot.h`: `GraphSnapshot::Node`, `Connection`, `NodeMap`, holding each traversal's settings from `TraversalInfo.h` and ornament steps from `OrnamentInfo.h`) and the script source into a `ScriptProgram`, a Luau state the script is loaded into, then publishes both.

- **`RTGraphBuilder`** is a `ValueTree::Listener` on `nodeMap`, the traversal map and the ornament libraries. It collects what each change touched into `PendingChanges`. Its `handleAsyncUpdate` rebuilds each affected tree with `makeRTGraph` (or `discardGraph` for a deleted root), freezes it into a sorted `NodeMap` (`freezeNodes`) and hands it to the publisher. Arrow durations are computed here from arrow geometry (`fillDurationMap`). It reads the document and never writes to it.
- **`AudioSnapshotPublisher`** owns everything the audio thread reads: one immutable `Snapshot { globalNodes, traversalScript, generation }` behind an atomic pointer. Every change copies the current snapshot (`beginEdit`), replaces one member and calls `publish`. `publishGraph` merges a rebuilt tree into the nodes. `publishScript` and `publishActiveTraversalRule` publish a compiled rule. Old snapshots are freed only once `blockEpoch` shows that no block can still be reading them (see 2.3).
- **The script compiler** (`Source/Core/Script/`) turns a rule into a `ScriptProgram` on the message thread. Scripts are written in Luau, a submodule at `Luau/`. `checkTraversalScript` parses the text with Luau's parser (every grammar error is a `ScriptDiagnostic` with a line, column and length), outlines the script's table, compiles it to Luau bytecode and runs Luau's type checker in strict mode against `ScriptDeclarations.h`; what the checker finds is a warning that never stops a script from playing. `compileTraversalScript` then builds the program: a `ScriptMemoryPool` (4 MB, reserved and locked into RAM, handed out by the TLSF allocator in the `tlsf/` submodule), a Luau state on it with `ScriptBindings` installed and the clock, coroutines and `math.random` taken away, and the script run once to find its `main`, `advance`, `init` and `initShared`. The program is the one object that crosses to the audio thread that is not plain data: after it is published only the audio thread touches it, and it is closed on the message thread when the last snapshot holding it is retired.

### 2.3 Playback

Playback runs entirely inside `processBlock` on the audio thread. Three levels of classes do the work:

1. **`TraversalSession`** decides which traversals exist. It starts them from roots, removes those whose root or assignment was deleted (`syncWithGraph`), restarts them, and replays the walk silently after a host relocation (`beginReplay` / `continueReplay`). It owns:
   - `TraversalPool traversals` (128 slots) and `TraversalPool previewTraversals` (16 slots). Each slot holds an `Instance { TraversalLogic logic; TraversalRuntime runtime; }`, allocated in `prepare` so that starting a traversal never allocates.
   - `CommandFifo previewRequests`, through which the UI asks for note preview.
2. **`TraversalLogic`** (`Source/Core/Traversal/`) is one walk. It holds the node it is on, and on each `handleNodeEvent` it picks the next node through the script when one is set (run by `Core/Script/ScriptRun`, which calls into the program's Luau state with the traversal's own table as `self` and its pool's as `shared`, under a budget of safepoints and a memory cap per call), or otherwise through its `ChildSelector`, which keeps the counts in a `NodeStateTable` and asks `TraversalRule::selectChild`, the built-in choice. The modulator walk under it is a `ModulatorWalk`: it starts when the main walk enters the modulator's host, steps while the main walk stays under the host, stops when it leaves, and chooses through the same `ChildSelector`. It returns a `StepResult` and produces no MIDI. This folder uses no JUCE, which is what lets `SequenceTree_Tests` compile it on its own.
3. **`EventManager`** (one for playback, one for preview) moves time forward. `processEvents` finds each note ending inside the block and handles it at its exact sample. It owns:
   - `NoteScheduler` in `Playback/Dispatch/`: the sounding notes (`activeNotes`), note-ons on `scheduleNote` and note-offs on `expireNext`.
   - `TraversalDispatcher` (in `Playback/Dispatch/`): turns a step into output. `handleExpiredNote` steps the `TraversalLogic` through `TraversalStepper`, and `pushNote` works out the note with `NotePlan` and plays it, handing its chord to `ChordScheduler`, its cross root tree connections to `CrossRootScheduler`, its traversal flags to `FlagScheduler` and its canvas commands to `TraversalDisplay`, which pushes them into the bridge.

One block, in order:

1. `BlockScope` calls `snapshots.beginBlock()`, which makes `blockEpoch` odd and loads the current `Snapshot*`. Its destructor calls `endBlock()`.
2. `PlaybackEngine::processBlock` runs the rest, taking the parameters and the host's play head in a `BlockInfo`; `followHostTransport` reads the host's play state, tempo and position.
3. Notes are silenced or suspended on stop or reset, and `traversalSession.setTraversalScript` installs the snapshot's script.
4. `driveWalk` builds a `DispatchContext` (nodes, pool, `MidiBuffer`, tempo, transpose, velocity) for playback and one for preview. It then runs `playPreview`, replays to a new position if the host jumped, calls `syncWithGraph`, starts a walk from the first root if none is running, and calls `eventManager.processEvents`.
5. The script pool tracks memory growth. When work is pending, the engine runs cleanup in steps of up to 256 KB and checks the time between steps. It carries unfinished work into the next block and keeps automatic cleanup disabled during script calls.
6. `virtualMidiOutput.mirrorBlock` copies the block's MIDI out, unless the block is rendered offline.

### 2.4 Output channels

- **The `MidiBuffer`** goes back to the host. The plugin declares itself a synth, and its audio buffer is always cleared. It does not declare a MIDI output bus (`NEEDS_MIDI_OUTPUT FALSE`), so Live offers only the virtual port as a MIDI source, with all 16 channels.
- **`VirtualMidiOutput`** copies each block's MIDI into a `CommandFifo`. A sender thread of its own, at realtime priority, sends those messages to a virtual MIDI port every millisecond, so other apps can receive them; it sleeps once nothing has arrived for a second, and the next block that carries MIDI wakes it with `std::atomic`'s `notify_one`, which neither locks nor waits. Each timestamp adds the message’s sample offset, converted to milliseconds, to the block start time. Delivery through the virtual port remains best effort.
- **`AudioUIBridge`** is the only channel from audio to screen: five `CommandFifo`s (`highlights`, `arrows`, `counts`, `console`, `faults`) of plain command structs. During a replay its `delivery` is `Record`, so commands fold into fixed tables instead and `deliverRecording` sends the net state when the replay ends.

## 3. The editor

The editor hosts an `EditorWorkspace` in its scaled view. The workspace lays out the graph, side menus and bars and keeps the controls in sync with the canvas. It constructs `nodeCanvas`, `notePreviewGestures` and `nodeController` in that order. The controller can leave the active tool while both the tool and the canvas are still alive. Leaving Paint ends any held stroke and stops its timer. Leaving preview releases playback and queues a stop request.

On opening, the editor applies any pending restore and rebuilds the canvas once. Only then does it subscribe to `onStateRestored`. A subsequent load rebuilds the canvas after the processor restores the document and publishes the new state. The editor clears the subscription before releasing windows and listeners. A queued load holds a weak processor reference and consults the current subscription when it runs.

| Member | Folder | Job |
|---|---|---|
| `nodeCanvas` (`NodeCanvas`) | `Source/Editor/Canvas/` | draws the graph and applies changes to it |
| `nodeController` (`NodeController`) | `Source/Editor/Canvas/Gestures/` | receives every mouse event on the canvas and routes it |
| `titleBar` (`Titlebar`) | `Source/Editor/Bars/` | transport, tempo, display mode, undo / redo, patches |
| `bottomBar` (`BottomBar`) | `Source/Editor/Bars/` | canvas tools, arrow bindings, note preview, ornament window |
| `menuArea` (`MenuArea`) | `Source/Editor/Menus/` | the `MenuBar` plus the `TraversalMenu` and `NodeMenu` panels |
| `notePreviewGestures` (`NotePreviewGestures`) | `Source/Editor/Canvas/Gestures/` | note preview settings and requests, shared by `NodeController`, `Titlebar` and `TraversalMenu` |
| `traversalRulesLauncher`, `settingsLauncher`, `ornamentLauncher` | ArsNovaUI | the pop-up windows |
| `port`, `canvasFrame`, `scaledView`, `lookAndFeel`, `tooltipWindow`, `audioCommandFrames` | ArsNovaUI, JUCE, `Source/Editor/Canvas/` | zoom and pan, framing, interface scale, theme, tooltips, the per-frame poll |

### 3.1 `NodeCanvas`

`NodeCanvas` is a `NodeArrowCanvas`, which is an `ArsNovaUI::EditCanvas`, the component every node canvas derives from. `EditCanvas` shows a `CanvasDocument`'s tree of nodes as `CanvasNode` and `CanvasArrow` components and owns, by value, the parts every canvas shares:

- `NodeManager` creates, positions and removes node components and keeps them in `nodes`.
- `ArrowManager` does the same for arrow components, kept in `arrows`.
- `CanvasTreeListener` turns changes to the document's tree into `AsyncUpdate` records on the canvas's queue.
- `CanvasHitTester` answers picking queries.

It also holds the pan and zoom and the snap grid, and asks its subclass through hooks (`makeNode`, `makeArrow`, `makeDanglingArrow`, `nodeCreated`, `nodeAdded`, `nodeRemoving`, `prepareArrow`, `connectionCreated`, `drawnPosition`, `treePropertyChanged`, `updateApplied`) for what is particular to its program. `NodeArrowCanvas` makes every arrow an `Arrow` and turns a change to a property the library does not know into an update. `NodeCanvas`'s hooks build `RootNode`, `Modulator`, `TraversalFlagNode` and `Encapsulator` components and keep groups and ornament marks up to date, and it adds the graph's own parts:

- `AudioCommandDrainer` empties the bridge's FIFOs into node highlights, arrow trails and counts.
- `ValueField` draws paint mode. `EncapsulationView` and `OrnamentMarks` draw groups and ornament marks.

`handleAsyncUpdate` is the canvas's one entry point for change. `NodeCanvas`'s version calls `drainer.drainAll()` and then applies the queued tree updates. It also holds `activeTool`, which only `setActiveTool` changes.

### 3.2 `NodeController`

`NodeController` is an `ArsNovaUI::CanvasController`, the `MouseListener` every node canvas's router derives from. Neither edits anything itself. `CanvasController` routes the presses every canvas handles alike (arrow tips, labels, heads and shafts, panning, root creation, the value scrub, drawing arrows, removing and selecting nodes) and records the owner in its `Gesture` enum, so `mouseDrag` and `mouseUp` go to the same place. Its features are the classes it owns:

- `NodeGestures`: root creation, moving nodes, drag-to-create a child.
- `ArrowGestures`: drawing, moving and connecting arrows.

Every edit they make goes through a `CanvasDocument`; for the graph that is `GraphDocument`, which calls `GraphState` and `NodeFactory`. `NodeController` handles the graph's own presses first (the active canvas tool, ornament marks, the right-click menus, group expansion and box selection) and passes the rest on. Each graph feature is a class it owns:

- `ArrowMenu`: the arrow context menu, which sets an arrow's type and sync.
- `EncapsulationGestures`: the span tool and its anchor, expanding or collapsing groups, and adding a dragged-out child to its parent's group.
- `NotePreviewGestures`: the note preview tool's repeat, traversal and count settings, the click that starts a preview, and the stop and repeat requests. `EditorWorkspace` owns it so `Titlebar` and `TraversalMenu` can configure it and `NodeController` can route clicks to it by reference.
- `SelectionGestures`: box selection, copy, delete and paste (through the document's `Clipboard`).
- `OrnamentApplier`: applying and removing ornaments.

A new graph feature becomes one more class here and one more branch in the routing. A feature for every canvas goes into `ArsNovaUI::CanvasController` or one of its gesture classes, in the ArsNovaUI repository.

### 3.3 Bars and menus

`Titlebar`, `BottomBar`, `MenuBar` and the menu panels derive from ArsNovaUI's `Bar` and are built from its generic components (`ButtonPane`, `IconButton`, `ItemSelector`, `ValueSlider`, `LabeledEditor`). Two windows open as pop-ups and exist only while shown:

- `TraversalRulesWindow`, the script editor, opened by the editor from `TraversalMenu`'s or `NodeMenu`'s button. It is laid out like a code editor from the parts beside it in `Source/Editor/Rules/`: a side panel holding `RuleTreePanel` (the rules in their folders) with a `PanelResizer` on its inner edge, a `RuleTabBar` of open rules, a `PathBar`, and a `FilePage` for the open rule. Those parts are assembled from `ArsNovaUI` components rather than drawn by hand: the tab bar is a `Bar` holding `ButtonPane`s, the tabs are a `TabBar`, the side-panel list is a `RowList` (`RuleTreeView` extends it with folders, renaming and its menu, and hands dragging to `RuleReorderGestures`), menus are a `ContextMenu` and a name is edited in a `ValueEditor`. `ArsNovaUI` is where a generic, reusable component lives, whether or not this app uses it at the moment; `Source/Editor/` holds only what is specific to SequenceTree.
- `OrnamentWindow`, opened by the editor from `BottomBar`'s ornament button. Its figure editor is built from the same parts as the graph canvas: `OrnamentCanvas` is a `NodeArrowCanvas` and `OrnamentFigureController` an `ArsNovaUI::CanvasController`, both over a `FigureDocument` that calls `OrnamentLibraries`. Its library list adds whole libraries or single ornaments from `PublishedLibraries` to the patch, and its publish button writes the chosen ornament back to disk.

### 3.4 ArsNovaUI

The theme (`Theme`, `CustomLookAndFeel`), the zoom and pan viewport (`DynamicPort`), the node canvas framework (`CanvasNode`, `CanvasArrow`, `EditCanvas`, `CanvasController`, `CanvasDocument`, the managers, the hit tester, the tree listener, the node and arrow gestures and the `CanvasIdentifiers` they read), `ScaledView`, `Bar` and the generic components come from the [ArsNovaUI](https://github.com/EliBaumgardner/ArsNovaUI) submodule, in `namespace ArsNovaUI`. The editor sets the look-and-feel on itself and JUCE passes it down to every child. Only pop-up roots, the canvas, and components that read the theme in their constructor take it explicitly.

## 4. How the parts talk

The two threads never call into each other. Each crossing goes through a lock-free FIFO or an atomic, shown as the middle band in figure 2.

<img src="media/architecture-dataflow.svg" alt="Data flow across the message thread, the lock-free hand-off and the audio thread" width="100%">

*Figure 2. The paths between the message thread and the audio thread.*

1. **Edit → screen** (message thread only). A gesture class edits the graph through `GraphDocument`, which calls `GraphState` and `NodeFactory`, inside an undo transaction. `CanvasTreeListener` queues an `AsyncUpdate`, and `EditCanvas::handleAsyncUpdate` has `NodeManager` and `ArrowManager` add, move or remove components. Undo and redo take the same path, because the listener reacts to the tree, not to the gesture.
2. **Edit → sound.** The same tree change reaches `RTGraphBuilder`'s listener. Its `handleAsyncUpdate` rebuilds the touched trees, and `AudioSnapshotPublisher::publishGraph` stores a new `Snapshot*`. The next block's `beginBlock` loads it.
3. **Script → sound.** `TraversalRulesWindow` writes the source into `TraversalRuleState` and, after a 250 ms debounce, compiles it to show diagnostics; it never publishes. `AudioSnapshotPublisher` listens to the rule state's rules and folders. After a change it calls `publishActiveTraversalRule`, which compiles the active rule and publishes the `ScriptProgram` the same way, only when the active rule's id or source differs from the last one it compiled: at once for every change except typing, and when a 250 ms timer fires after the last change to the active rule's source. Renaming, moving or adding rules and folders, and typing in another rule, publish nothing, so they never reset the playing script's variables. A failed compile publishes nothing, so the last good script keeps playing.
4. **Sound → screen.** `TraversalDispatcher` pushes highlight, arrow and count commands into `AudioUIBridge`. The editor's `audioCommandFrames` (a `VBlankAttachment`) fires once per display frame, applies transport changes to the `Titlebar` and calls `NodeCanvas::handleAsyncUpdate`, which drains the FIFOs. With no editor open the FIFOs overflow, and the drainer resyncs the canvas on its first drain.
5. **Controls → sound.** The `Titlebar`'s play button and the play command store the atomic `playback.isPlaying` and then call `Titlebar::applyPlaybackState`, which shows the state, has `NodeCanvas::setPlaybackActive` equip the roots and flushes `RTGraphBuilder`; the editor calls it on its own only to show a play state the host changed, so it never writes the atomic back. The reset button stores `playback.resetRequested`. Its tempo and sync controls set host parameters. `processBlock` loads all of them each block. Note preview requests all come from `NotePreviewGestures` and go through `previewRequests`, which `TraversalSession::playPreview` pops.

Memory is reclaimed without the audio thread freeing anything. `blockEpoch` is odd while a block runs. When `publish` replaces a snapshot it reads the epoch: if it is even, the old snapshot is freed on the spot; if it is odd, the snapshot is parked in `retiredSnapshots` until the epoch moves on. The audio thread therefore never drops the last reference. A RealtimeSanitizer build enforces this (section 6).

## 5. Folders and dependency direction

The table groups files by purpose. [The layer list](../cmake/layers.json) gives the exact order for direct includes. A file can include a file in its own directory or in any directory on a later row. Directories on one row are independent. A child directory has its own rank.

| Folder | Holds | Includes from |
|---|---|---|
| `Source/Core/Model/` | `GraphSnapshot` (the graph the audio thread reads), `TraversalInfo`, `OrnamentInfo`, `NodeInfo`, `ArrowInfo` | `Core` |
| `Source/Core/Script/` | the compiler, declarations, type checker, `ScriptProgram`, memory pool, `ScriptRun` and bindings | `Core` |
| `Source/Core/Traversal/` | the walk and its state, with built-in selection and state tables in `Choice/` | `Core` |
| `Source/Processor/` | `PluginProcessor` | `Core`, `Processor` |
| `Source/Processor/Document/` | `PluginDocument`, graph editing in `Graph/`, property types and identifiers in `Schema/`, rule state and workspace sync in `Rules/`, libraries and figures in `Ornaments/` | `Core`, `Processor` |
| `Source/Processor/AudioModel/` | `RTGraphBuilder`, `AudioSnapshotPublisher` | `Core`, `Processor` |
| `Source/Processor/Playback/` | the session, event managers and playback engine. `Dispatch/` holds the dispatcher, `DispatchContext`, `NodeRowMap` and `NoteScheduler` | `Core`, `Processor` |
| `Source/Processor/Channels/` | `AudioUIBridge`, `CommandFifo`, `VirtualMidiOutput` | `Core`, `Processor` |
| `Source/Editor/` | `PluginEditor`, `EditorWorkspace`, commands and warnings. `Bars/` holds `CanvasFrame`. `Canvas/Gestures/` routes gestures and `Canvas/Tools/` defines the tool contract. `Ornaments/Bar/` supplies the toolbar shared by the builder and library. Nodes, arrows, paint, encapsulation, rules and menus each have their own directory. | lower ranks in the layer list |

`Source/Core/` uses no JUCE and no `ArsNovaUI`, only the Luau and TLSF submodules; CMake compiles it as `SequenceTreeCore`, a static target inside this repository that only the plugin and `SequenceTree_Tests` link, so the tests build without JUCE; unlike `ArsNovaUI`, it has no repository or namespace of its own and no other program uses it. `Source/Processor/Document/` takes `ArsNovaUI`'s canvas identifiers. Includes are written from `Source/` (`"Processor/Document/Graph/GraphState.h"`), or by file name within one folder, so an include line names the layer it reaches.

## 6. Tests

CTest runs the layer checker fixtures and a strict scan of all headers, C++ and Objective-C++ files in `Source/`. A clean result establishes the direction of literal includes. Ownership and thread safety need separate checks.

Unit tests, which check the traversal core and the script compiler on their own, are in `Tests/Unit/`. Integration tests, which build graphs through the plugin's shared code, play them through `processBlock` or open the editor, are in `Tests/Integration/`. Each holds one file per feature, in folders that mirror `Source/`; setup more than one file uses is in `Tests/Support/`.

| Target | Files | What it covers |
|---|---|---|
| `SequenceTree_Tests` | `Tests/Unit/Traversal/`, `Script/` | `Source/Core/`, linked as `SequenceTreeCore` and built without JUCE. Includes walk parity (a node tree and the same shape built as modulators unfold the same sequence), compiler diagnostics and type warnings, the script memory pool, the safepoint budget and memory cap, trial runs leaving a traversal unchanged, and the default script matching the built-in choice. |
| `SequenceTree_GraphTests` | `Tests/Integration/Processor/`, `Editor/` | Graphs built through `NodeFactory` and `GraphState`, read back from what `RTGraphBuilder` published: arrow length → duration, chords, pitch bindings, creation defaults, ornaments; saved state, playback, and the editor's windows, menus and gestures. |
| `SequenceTree_RealtimeTests` | `Tests/Realtime/ProcessBlockRealtimeTests` | Plays a graph through a fake host while editing, relocating and stopping, with `-fsanitize=realtime`, so any allocation, lock or blocking call in `processBlock` aborts. Built only with `SEQUENCETREE_REALTIME_SANITIZER`. |

Build and run commands are in the [development guide](Development.md#tests). MIDI timing against a real host, the UI, and plugin-format behaviour are checked by hand in a DAW.
