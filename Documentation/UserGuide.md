# SequenceTree user guide

Start with two notes, then give the melody a different ending on every fourth pass. The first two sections walk you through that example. The remaining sections explain the controls and playback settings.

- [Play your first sequence](#play-your-first-sequence)
- [How a traversal unfolds](#how-a-traversal-unfolds)
- [Drawing a graph](#drawing-a-graph) and [timing and pitch](#timing-and-pitch)
- [Node types](#node-types) and [node values](#node-values)
- [Polyphony](#polyphony) and [ornaments](#ornaments)
- [Editing and playback](#editing-and-playback)

## Play your first sequence

If you are starting from source, follow the [build instructions](../README.md#building) first.

1. Open SequenceTree on its own or load the plugin on an instrument track in your digital audio workstation (DAW).
2. In the **receiving instrument** or its track, choose **SequenceTree** as the MIDI input. Enable input monitoring if your DAW requires it. If several copies are open, look for numbered ports such as **SequenceTree 2**.
3. With **Node** selected in the title bar, Shift-click an empty part of the canvas. This creates a **root**, the starting note of a tree.
4. Shift-drag from the root to the right and slightly upwards. The new note is a **child** of the root. The arrow connects the two notes.
5. Press **Space** in the standalone app or start playback in the DAW. Watch the two nodes light up in turn. Drag the child farther right to hear a longer interval between the notes.

If the nodes light up but you hear nothing, check that the receiving instrument listens to the right port and MIDI channel. SequenceTree creates a virtual MIDI port for each instance, named SequenceTree, SequenceTree 2 and so on. A DAW may show that port among its MIDI inputs even when the plugin track has no MIDI output selector.

## How a traversal unfolds

A **traversal** is one voice following a path through the tree. Each time the voice leaves a node, it counts that departure. The built-in rule uses this count to choose the next child. When the voice reaches a node with no next child, it normally returns to the root. Each traversal keeps its own counts across passes.

Keep the first child and add two more to the same root. Give the three children different pitches. Call them A, B and C. Choose **countLimit** in the title bar and set their **count limits** to 1, 2 and 4 respectively. Leave probability at 100% and the other controls at their defaults.

| Departure from the root | Which children qualify | What you hear |
|---|---|---|
| 1 | A (1) | Root, then A |
| 2 | A (1) and B (2) | Root, then B |
| 3 | A (1) | Root, then A |
| 4 | A (1), B (2) and C (4) | Root, then C |

A child with a limit of 2 qualifies on departures 2, 4, 6 and so on. A limit of 4 qualifies on departures 4, 8, 12 and so on. The highest qualifying limit wins. On the fifth pass the pattern starts again. Add a branch to B and its children count departures from B, so their pattern advances only when the traversal takes that branch.

## Drawing a graph

Select **Node**, **Modulator** or **Flag** in the title bar to choose what grows from a node. Click the selected mode again to deselect it and draw arrows.

| Gesture | Result |
|---|---|
| Shift-click empty space in Node mode | Place a root |
| Shift-drag from a node | Create a child in the selected mode |
| Control-Shift-drag from a note in Node mode | Create an [alternative](#note-nodes) |
| Shift-drag from a node in arrow mode | Draw an arrow to another node or leave its end free |
| Drag a node | Move the node and its descendants |
| Drag an arrowhead | Move the connected node |
| Click an arrow's length label | Enter an exact interval |
| Hold Control over an arrow and drag the second arrow | Change how long the note sounds |
| Control-drag a displayed node value | Increase or decrease the value |
| Right-click an arrow | Choose **edit allowed traversals**, or change **sync** on a modulator connection |
| Shift-right-click a node or arrow | Delete it |
| Shift-drag empty space in arrow mode | Select nodes inside a rectangle |
| Drag empty space | Pan the canvas |
| Shift-scroll or pinch | Zoom |

On macOS, use Command-Z to undo and Shift-Command-Z to redo. Command-A selects all nodes. Command-C and Command-V copy and paste. Delete removes the selection.

### Timing and pitch

With the default note bindings, horizontal distance sets the time until the next note starts. Vertical distance changes pitch. Move a child straight up to raise its pitch without changing the rhythm. Use **X Binding** and **Y Binding** in the bottom bar to choose what each axis controls for new arrows.

The second arrow controls when the first note **stops**. Shorten it to leave a gap. Extend it past the main arrowhead to overlap the next note. Both edits leave the next note's start time in place.

An arrow with a free end is a **dangling arrow**. Use one to set the length of the last note in a branch. Give a short dangling arrow a count limit of 1 and a longer one a limit of 4. The final note lasts longer every fourth visit.

## Node types

### Note nodes

A root has a note and a traversal assignment. A new note child inherits notes from its parent. Choose **pitch** or **velocity** in the display selector to edit those values across the graph.

An **alternative** changes the note you hear at one position in the sequence. For example, give a note an alternative an octave higher. The traversal can alternate between the two pitches on successive visits while continuing along the same branch.

### Modulators

A **modulator** is a second tree attached to a note. Its own traversal changes the pitch and timing of notes as the main traversal moves through that branch. A modulator interval of one second preserves the original timing. Half a second halves the interval.

Right-click the arrow to the modulator root to change **sync**. A synced modulator can restart when the traversal returns to the host note. Turn sync off to let a running modulator advance on that return.

### Traversal flags

A **flag** starts or stops a traversal. Select **Flag** and Shift-drag from a note to create one. Connect a start flag to the node where the new voice should enter. Enter `+2a` to start instance `a` of traversal 2 or `-2a` to stop it. A stop flag ends every voice of that traversal, wherever it is in the graph, when the voice's current note ends. The flag's count limit controls how often it fires. The arrow leading to the flag sets the delay.

## Node values

| Setting | Effect on playback |
|---|---|
| Count limit | A positive limit makes this child eligible on every multiple of that number. Zero excludes it from the built-in choice. |
| Trigger limit | The second number in the count editor caps how many times the traversal can choose the node. Zero removes the cap. |
| Switch count | A value of 3 holds the same choice for three visits before the parent chooses again. |
| Sub-loop count | The traversal repeats the branch from this node. One plays it once and zero repeats indefinitely. A sub-loop inside another plays all its repeats on each pass of the outer one. |
| Loop limit | Limits the number of passes through a root's tree. Zero allows unlimited passes. Sub-loop repeats inside the tree do not count as passes. |
| Repeat | Plays the note this many times before the traversal moves on. |
| Probability | Weights children tied for the highest qualifying count limit. Two weights of 30% leave a 40% chance of taking neither child. The same weights apply to alternatives, modulators and tree jumps. On a flag or the root of a cross-root connection, probability is the chance that it starts at all. |
| Pitch, velocity and channel | Set the MIDI note number, how hard the note is played and which channel receives it. A velocity of zero gives a rest. |

## Polyphony

A traversal can play a chord. With horizontal distance bound to time, place a child directly below its parent. The zero interval makes the notes start together.

To play independent voices, assign multiple traversals to a root. Give them different MIDI channels, transpositions, velocity scales or tempo multipliers. Disable an arrow for one traversal to let two voices take different paths through the same tree.

Playback starts at one root. SequenceTree chooses the lowest-ID root with no incoming connection. If every root has an incoming connection, it uses the lowest-ID root. Connect trees to control when another tree enters.

- Drag a node onto another root to make a **cross-root connection**. It starts traversals on the other root while the first voice continues.
- Draw a regular arrow to another root to **step into that tree** with the same voice. The voice returns when that tree finishes its loops.
- A **traversal arrow** moves the voice to the destination tree without scheduling a return.

## Ornaments

An **ornament** divides a note's time among several notes, such as a trill or a group of grace notes.

1. Right-click **Ornaments** in the bottom bar. Use **Add a library or ornament** to create a figure or choose an existing one.
2. Draw the notes and choose **Host node** to mark the original pitch. Set the other notes in semitones relative to that pitch. The arrows divide the available time among the notes.
3. Use **Draw symbol** to give the figure a mark. Select the ornament, click **Ornaments** in the bottom bar and click a note to apply it. Right-click the mark to remove it.

The patch saves its own ornaments. You can hear edits to a complete figure as you work. **Publish** writes the selected ornament to a library in `~/Music/SequenceTree/Ornament Libraries` so you can reuse it in another patch.

## Editing and playback

- **Preview a branch.** Option-click a node to hear the sequence from there. Right-click **Note** in the title bar to set the preview count or repeat the preview. A count of 4 lets you hear the fourth visit. Click **Note** to leave preview mode.
- **Brush** paints values such as pitch or velocity across several nodes. **Node Span** groups nodes: click two nodes of one tree, in either order. The group starts at the earlier node and holds the path to the other one and the branches that leave that path. Right-click a group to expand or collapse it.
- **Traversal rules** opens the script editor. A rule can change the notes along the built-in path or choose the path itself. The [scripting guide](ScriptingLanguage.md) includes complete Luau examples.
- **Patches** store a graph, rules and ornaments in a `.sqtree` file. The default folder is `~/Music/SequenceTree/Patches`. The plugin also saves its state with the DAW project. Opening another patch during playback ends the notes still sounding and starts the new patch from its first root. When you quit the standalone app and choose **Don't save**, the next launch opens the patch as it was last saved, or a new patch if it was never saved.
- **Sync to host playhead** lets SequenceTree reconstruct the traversal counts when you jump within a song. Turn it off to continue from the traversal's current position after a jump.

## MIDI output and compatibility

SequenceTree sends MIDI notes during real-time playback and previews. Offline rendering skips the virtual MIDI port. SequenceTree does not sequence MIDI control changes or pitch bend.

See the [project README](../README.md) for installation instructions and the full documentation list.
