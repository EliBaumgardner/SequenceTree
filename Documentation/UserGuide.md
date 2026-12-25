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

A **traversal** is one voice following arrows from note to note. When several arrows leave a note, the traversal has to choose a branch. It keeps a separate counter at each fork. Every time it makes a new choice there, the counter goes up by one. At the end of a branch, the traversal normally returns to the root and keeps its counters for the next pass.

Keep the first child and add two more to the same root. Give the three children different pitches. Call them A, B and C. Choose **countLimit** in the title bar and set their **count limits** to 1, 2 and 4 respectively. Leave probability at 100% and the other controls at their defaults.

| Branch choice at the root | Which children qualify | What you hear |
|---|---|---|
| 1 | A (1) | Root, then A |
| 2 | A (1) and B (2) | Root, then B |
| 3 | A (1) | Root, then A |
| 4 | A (1), B (2) and C (4) | Root, then C |

B qualifies on choices 2, 4, 6 and so on. C qualifies on choices 4, 8, 12 and so on. The highest qualifying limit wins, so you hear C on the fourth pass. The pattern begins again on the fifth. If B has a fork of its own, the traversal advances the counter at B only when choosing a branch there.

Each traversal keeps its own counters. If traversal 1a has already chosen three branches at the root and traversal 2a is just starting, their next choices are C and A respectively.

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

Shift-drag from a root to create a child one column to its right. The dots that appear as you drag help you line up the nodes. At the default settings the child plays 250 ms after the root. Drag the child halfway back to hear a 125 ms interval. Move it straight up one row to raise its pitch by a semitone without changing the timing. Pitch changes halfway between rows.

Changing **Grid spacing** to 2x in Settings moves the snap points farther apart. The notes you already drew stay put and sound the same. Snap the child to the next column to the right of the root now and the interval grows to 500 ms.

**X Binding** and **Y Binding** in the bottom bar determine how new arrows turn horizontal and vertical distance into timing or pitch. For example, turn off vertical pitch control to draw one branch above another without transposing it. Existing arrows keep the settings you drew them with.

Hold Control over a connection to see a second arrow. It shows when the first note **stops**. Shorten it to leave a gap or extend it past the main arrowhead to overlap the next note. The next note still starts at the same time.

An arrow with a free end is a **dangling arrow**. Use one to set the length of the last note in a branch. Give a short dangling arrow a count limit of 1 and a longer one a limit of 4. Every fourth time the traversal reaches that last note, it uses the longer interval.

## Node types

### Note nodes

A root is the starting note of a tree. The field beside it names the voices that start there. A new child copies its parent's notes. Choose **pitch** or **velocity** in the title bar to change the number displayed on each note.

An **alternative** lets a traversal play a different pitch at the same point in a phrase. Give a note an alternative an octave higher. Each time the traversal comes back to that note it can switch between the two pitches without changing the branch it follows.

### Modulators

A **modulator** is a second tree attached to a note. Its own traversal changes the pitch and timing of notes as the main traversal moves through that branch. A modulator interval of one second preserves the original timing. Half a second halves the interval.

Right-click the arrow to the modulator root to change **sync**. A synced modulator can restart when the traversal returns to the host note. Turn sync off to let a running modulator advance on that return.

### Traversal flags

A **flag** starts or stops a voice. Select **Flag** and Shift-drag from a note to create one. The flag's count limit controls how often it fires. The arrow leading to the flag sets the delay.

Enter `+2a` and connect the flag to the note where voice 2a should start. To stop it, enter `-2a` on a second flag. When that flag fires, every running copy of 2a stops at the end of its current step, wherever it is in the graph. Voice 2b keeps going even though it shares the same settings.

## Node values

| Setting | Effect on playback |
|---|---|
| Count limit | A child with a limit of 4 qualifies every fourth time the traversal makes a new branch choice at its parent. |
| Trigger limit | The second number in the count editor caps how many times the traversal can choose the node. Zero removes the cap. |
| Switch count | Set a child's switch count to 3. Once a traversal chooses that child, it takes the same branch on the next two returns to the parent. Those returns do not advance the parent's branch counter. |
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
2. Draw the notes in order. Choose **Host node** and click one note to mark it with a ring. The mark leaves the pitch and velocity you entered intact. To hear the original note unchanged at that step, set its pitch offset to 0 and its velocity to 100%. The arrows divide the available time among the notes.
3. Use **Draw symbol** to give the figure a mark. Select the ornament, click **Ornaments** in the bottom bar and click a note to apply it. Right-click the mark to remove it.

A phrase needs at least two notes, a marked host and a positive total duration before you can apply it. Drawing a symbol is optional. Lowering a grace note changes what this patch plays without changing the library on disk.

**Publish** saves the selected ornament to `~/Music/SequenceTree/Ornament Libraries`. Another patch keeps its own version until you add the library again. Adding it again updates untouched ornaments and preserves any you have customised in that patch.

## Editing and playback

- **Preview a branch.** Option-click a note to hear the sequence from there. Right-click **Note** in the title bar to set the preview count or repeat the preview. With the example above, set the count to 4 and preview the root to hear the traversal choose C without playing the first three passes. Click **Note** to leave preview mode.
- **Brush** paints values such as pitch or velocity across several nodes. **Node Span** groups nodes: click two nodes of one tree, in either order. The group starts at the earlier node and holds the path to the other one and the branches that leave that path. Right-click a group to expand or collapse it.
- **Traversal rules** opens the script editor. A rule can change the notes along the built-in path or choose the path itself. The [scripting guide](ScriptingLanguage.md) includes complete Luau examples.
- **Patches** store a graph, rules and ornaments in a `.sqtree` file. The default folder is `~/Music/SequenceTree/Patches`. The plugin also saves its state with the DAW project. Opening another patch during playback ends the notes still sounding and starts the new patch from its first root. When you quit the standalone app and choose **Don't save**, the next launch opens the patch as it was last saved, or a new patch if it was never saved.
- **Sync to host playhead** reconstructs each traversal's position and previous branch choices when you jump within a song. Turn it off to let the traversal keep following its current path after a jump.

## MIDI output and compatibility

SequenceTree sends MIDI notes during real-time playback and previews. Offline rendering skips the virtual MIDI port. SequenceTree does not sequence MIDI control changes or pitch bend.

See the [project README](../README.md) for installation instructions and the full documentation list.
