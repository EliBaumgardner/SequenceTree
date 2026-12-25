# SequenceTree architecture

SequenceTree turns a graph of notes into a MIDI sequence. The editor records the notes and their connections in a patch. The processor prepares a read-only graph for playback. Each voice follows its own path through that graph, choosing branches and scheduling notes as it goes.

**Why does dragging a note change the rhythm while zooming leaves it alone?** Place a second note one column to the right of a tree's starting note and connect them with an arrow. At the default settings the second note starts 250 ms later. Drag it twice as far away and the delay doubles to 500 ms. Zooming can double the distance on screen, but only dragging changes the positions saved in the patch.

This guide follows that change from the canvas to the receiving instrument. The [user guide](UserGuide.md#timing-and-pitch) covers drawing controls and the [development guide](Development.md) covers build commands and file placement.

## 1. What survives when the editor closes

The music application running the plugin, called the host, can close the editor in the middle of a song. The processor keeps the patch, undo history and running voices alive. The editor owns the views and mouse gestures that only make sense while the window is open.

The [plugin](../Source/Plugin/SequenceTreePlugin.cpp) gives the host a processor and opens an editor on request. The processor can run on its own, which lets the processor tests link without any editor code.

The rules terminal illustrates why ownership matters. The plugin owns the shell session and lends it to each editor. Closing a window releases its terminal view while a command keeps running. If the patch has moved since the shell started, the next view warns that the shell still points at the old folder.

![The processor retains the document, playback and output channels. The editor owns the workspace and auxiliary windows.](media/architecture-ownership.svg)

## 2. The processor

### 2.1 Document

The **message thread** handles mouse input and updates the saved patch. The canvas and playback graph builder both listen for changes to the [document](../Source/Processor/Document/PluginDocument.cppm). Undoing a drag therefore updates both the drawing and the music.

Add a third note after the second and type a delay on each arrow. When the user drags the middle note, [GraphDocument](../Source/Editor/Canvas/GraphDocument.cpp) follows its outgoing connection to include the last note in the drag. [GraphState](../Source/Processor/Document/Graph/GraphState.cpp) moves those two notes together.

[ArrowBindingOps](../Source/Processor/Document/Graph/ArrowBindingOps.cpp) decides which typed delays to keep. The starting note stayed put, so playback measures the first delay from the new distance to the middle note. The middle and last notes kept their separation, so the second arrow keeps its typed delay. A [canvas test](../Tests/Integration/Editor/Canvas/CanvasTests.cpp) checks both outcomes in one drag.

Each arrow belongs to its source node. An [index of incoming connections](../Source/Processor/Document/Graph/NodeIndex.cppm) lets the document find the arrow that starts at the stationary root without searching every node in the patch.

Pitch follows a different rule. If the user types MIDI pitch 70 into the middle node and moves it down by one semitone, the result is 69. Applying only the change in pitch preserves the value the user typed as the starting point.

The patch also stores the scripts that can direct the voices and the ornaments that can turn a note into a short phrase. Importing a script from an external editor creates its own undo step. Changing a grace note affects only this patch until the user publishes the phrase and another patch imports it.

A host can request a save from another thread during the drag. The message thread prepares a complete copy after changes settle. The requester can wait briefly for a refresh, then use the last complete copy if the message thread is busy. The processor refreshes host parameters separately so a recent tempo change can still reach the saved patch. A `.sqtree` file stores the combined state as JSON.

### 2.2 Audio model

The **audio thread** must finish each block of sound on time. It needs a consistent version of the music even if the user is halfway through a drag. The message thread prepares a [read-only graph](../Source/Core/Model/GraphSnapshot.cppm) describing where voices start, the paths through each tree and the notes and timing along each path. The graph and the compiled rule that directs playback form one snapshot.

In the opening example the arrow belongs to the first note, even though the user moved the second. [RTGraphBuilder](../Source/Processor/AudioModel/RTGraphBuilder.cppm) includes the stationary first note when it collects the nodes whose timing changed. [RTGraphConverter](../Source/Processor/AudioModel/RTGraphConverter.cppm) uses the two saved positions to calculate the new 500 ms delay. Zooming changes only the view, so it never enters this calculation.

A timing change can reuse the remaining nodes. Changing a stored pitch requires rebuilding the affected tree. In both cases the [snapshot publisher](../Source/Processor/AudioModel/AudioSnapshotPublisher.cppm) keeps the running script, so a rule that accents every fourth step can continue counting. Changing the script can replace the program while keeping the graph. Loading another patch replaces both together. [How the parts talk](#4-how-the-parts-talk) explains why.

### 2.3 Playback

The host supplies a block of time and a playhead position when available. Each voice follows its own path through the shared graph. This journey is a **traversal**. Each [running traversal](../Source/Core/Traversal/TraversalPool.cppm) keeps its own position and history, so one voice can be making its fourth choice at a fork while another makes its first.

**Starting a voice.** A tree with an incoming connection may be waiting for another voice to start it. Playback prefers the root with the lowest identifier among those with no incoming connection. If every root is connected, the lowest identifier still gives a cycle a starting point.

**Choosing a branch.** The [branch selector](../Source/Core/Traversal/Choice/ChildSelector.cppm) checks whether the voice should stay on its previous branch. Only a new choice advances the counter for that voice at the fork. The [built-in rule](../Source/Core/Traversal/Choice/TraversalRule.cppm) compares that counter with each branch's count limit. A branch with a limit of four qualifies on choices four, eight and so on. The [user guide](UserGuide.md#how-a-traversal-unfolds) works through competing branches.

**Letting a script choose.** A Luau rule can choose the destination itself. The [script bindings](../Source/Core/Script/ScriptBindings.cppm) let the rule read the current node and examine the paths open to this voice. The rule returns a node, which the bindings translate into a destination for playback. The voice can play a different pitch there without changing the patch for the other voices.

**Timing the current note.** The delay before the next note depends on the branch the voice will take. Suppose a branch can play just once more. If predicting the destination consumed that last opportunity, the traversal could no longer follow the predicted path. A [trial run](../Source/Core/Script/ScriptRun.cppm) discards changes to branch counters after the prediction.

**Releasing the note.** Set the root note to sound for half of the 500 ms step. The [note plan](../Source/Processor/Playback/Dispatch/NotePlan.cppm) now puts the release at 250 ms and the start of the child at 500 ms. [Scheduling the two events separately](../Source/Processor/Playback/Dispatch/TraversalDispatcher.cpp) leaves a gap without speeding up the phrase. The same separation permits notes to overlap.

**Following the host.** With sync enabled, the playback engine detects a jump by comparing the host's reported position with the expected one. The session then reconstructs the voices at the destination. The time alone cannot tell the session how often each voice has taken a branch.

#### Returning to a loop

A jump to a point late in a song can take several audio blocks to reconstruct. During real-time playback the session works in short intervals, suppressing skipped notes and recording what the graph should show when it catches up. The host can keep moving. The session still ends one interval exactly at the original destination so it can save that position for the next loop.

Suppose the host jumps to 192 seconds. Once the session saves that position, it can return there without replaying any earlier notes. Jumping one block farther requires just that block. For an earlier destination, the session must replay from the beginning because a voice can only follow its path forwards. [PlaybackTests](../Tests/Integration/Processor/Playback/PlaybackTests.cpp) checks the first two cases and verifies that replacing the playback graph invalidates the saved position.

The saved position, or **checkpoint**, includes the voices, pending notes and flags, display state and eligible script tables. A changed graph, rule or playback setting can invalidate it. Active preview voices also prevent reuse. A checkpoint can save simple counters but cannot safely share a nested table that the running script may change. [ScriptPlaybackTests](../Tests/Integration/Processor/Playback/ScriptPlaybackTests.cpp) compares the pitches, velocities and sample positions across repeated passes with private and shared counters.

### 2.4 Output channels

The processor writes MIDI into the block buffer. Live playback and previews also go to a virtual MIDI port. [VirtualMidiOutput](../Source/Processor/VirtualMidiOutput.cppm) converts positions inside the block to delivery times and queues them for a sender thread. An offline render can run faster than the music, so it skips the port.

The current plugin declares no host MIDI output. After the processor has queued the live events, the plugin clears the host buffer. A test running the base processor can still inspect those events directly. To hear the plugin, [connect an instrument to the virtual port](UserGuide.md#play-your-first-sequence).

The graph can show a traversal moving even through a rest. The MIDI stream omits silent steps, so `AudioUIBridge` carries highlights and arrow progress to the editor independently of MIDI.

## 3. The editor

A newly opened editor applies any pending patch restore and draws the current document before subscribing to later restores. It reads the current play state and discards old highlights and arrow animations. Replaying those messages would show notes that sounded while the window was closed.

An editor can also close mid-gesture. It disconnects the restore callback before releasing its views. In [EditorWorkspace](../Source/Editor/EditorWorkspace.cppm), the mouse controller is destroyed before the preview handler and the canvas. That order gives the controller a last chance to end a paint stroke or release the pause on normal playback.

### 3.1 `NodeCanvas`

The saved position of a note and its position on screen can differ. Collapsing a phrase draws the notes beyond it closer together without rewriting the distances that determine pitch and time. [NodeCanvas](../Source/Editor/Canvas/NodeCanvas.cppm) combines that view of the document with transient playback highlights. A save or undo concerns only the document.

### 3.2 `NodeController`

[NodeController](../Source/Editor/Canvas/Gestures/NodeController.cppm) decides which action owns a gesture. Holding Control can mean changing a displayed value or dragging the second arrow that sets a note's sounding length. Once the user grabs that arrow, crossing a note must keep adjusting the length.

[GraphDocument](../Source/Editor/Canvas/GraphDocument.cppm) decides what to save. Drawing an arrow to another root sends the current voice into that tree. Dropping a note onto the same root starts the other tree's voices alongside it. The endpoints alone cannot recover the user's choice.

### 3.3 Bars and menus

The title bar sets what a Shift-drag creates. Clearing the node-type selection enables drawing arrows. The bottom bar follows the active tool even when a keyboard shortcut selects it. The side panel shares its space between note and voice settings. The rules editor opens separately so a user can keep those settings visible while writing a script.

### 3.4 KitUI

KitUI, the component library of the [JuceKit](../External/JuceKit) submodule, supplies the reusable canvas, viewport, controls, theme and window components. The graph and ornament editors both use its canvas framework. Their document adapters decide whether a gesture changes the graph or an ornament figure.

## 4. How the parts talk

![The message thread prepares the graph and preview requests. Playback reads them at block boundaries and queues changes for the display.](media/architecture-dataflow.svg)

### Keeping a snapshot alive

Moving a note can replace the graph while an audio block is still playing. SequenceTree decides which rule goes with the new graph. JuceKit keeps the previous pair alive until the audio thread finishes reading it.

During a patch load the graph and rule can finish at different times. SequenceTree holds intermediate changes on the message thread. The first block to receive the replacement also sees a changed patch counter. It ends the old voices even if both patches happen to use the same node IDs.

[JuceKit's snapshot publisher](../External/JuceKit/Core/Realtime/SnapshotPublisher.cppm) marks a block in progress before loading the snapshot pointer. The counter is odd inside a block and even between blocks. The publisher replaces the pointer before checking that counter. If a block could still hold the old version, the message thread keeps it until the counter advances. This ordering lets the audio thread borrow the data without ever having to destroy it.

### Editing a live rule

The open tab, the rule selected for playback and the program actually running can differ. The rules window shows a check result only if its rule ID and text still match the open page. [ActiveRulePublisher](../Source/Processor/AudioModel/ActiveRulePublisher.cppm) independently decides whether the result can change playback.

Choosing **Make this the live traversal rule** compiles that rule immediately. Typing in the live rule starts a background compile after a pause. If the new text fails to compile, the previous program keeps playing. If a newly loaded patch has a broken rule, playback uses the built-in choice of branches. Keeping the old program in that case would run one patch's script on another patch's notes.

The rules window and the publisher both ask the [compiler](../Source/Core/Script/ScriptCompiler.cpp) to run the script's setup. This lets the window report a setup error before the user chooses that script for playback. Once the publisher hands the program to playback, only the audio thread runs its interpreter. Script allocations come from a reserved pool, and each call has [limits on memory and work](ScriptingLanguage.md#limits-and-errors).

### Transport, previews and display updates

In the standalone app the Play button and keyboard shortcut request playback. In the plugin the host controls playback. The preview tool pauses the main sequence and uses separate traversals. Hearing an ending in preview therefore leaves the main traversal's branch counter at the fork unchanged.

A full queue has different consequences in each direction. The audio thread can drop a display update and keep playing. If a highlight or arrow message is lost, the editor clears both animations to avoid leaving a silent note lit. A dropped request to stop a repeating preview could leave it running after the window closes. The preview tool therefore sets a separate flag when the stop request cannot fit. The audio thread checks it before processing queued requests.

## 5. Folders and dependency direction

[Modules](Modules.md) explains which layer owns each decision and why dependencies run one way. The processor can notify an open editor of a restore without importing editor code. The editor registers a callback while it exists and clears it on close.

The compiler checks module imports. The layer check also detects cycles between folders within a module and restricts access to library features. See [Directory responsibilities](Development.md#directory-responsibilities) for file placement and [Header units](Development.md#header-units-libraries-and-macros) for library imports.

## 6. Tests

If a branch plays the wrong note, narrow the problem with the smallest test that can reproduce it.

- `SequenceTree_Tests` starts with a graph already prepared for playback. Check which arrow the traversal takes on its fourth choice at a fork.
- `SequenceTree_ProcessorTests` starts with an editable patch. Check what reaches the playback graph and which MIDI events the processor emits, down to the sample.
- `SequenceTree_GraphTests` opens the editor. Check which notes a drag moved, whether undo restores their positions and whether the same graph appears after reopening the window.

The optional `SequenceTree_RealtimeTests` exercises playback under RealtimeSanitizer. It checks the paths the test actually runs. The [test instructions](Development.md#tests) cover the commands and the checks that still need a host.
