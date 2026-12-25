# Modules

SequenceTree uses C++ named modules to keep playback independent of the window. A useful test of the boundary is to close the editor halfway through a song. The next note must still play, the patch must still save, and the next window must show the current document.

[Architecture](Architecture.md) follows a note through the program. [Add a class](Development.md#add-a-class) explains how to declare a module partition.

## SequenceTree.Core

**Which note should a traversal choose?** A traversal is one voice following arrows through the notes. Core runs that decision without JUCE or an audio device. Two traversals can read the same graph but make different choices at a fork because each keeps its own branch counter there. Both built-in choices and Luau scripts use this model.

A change to which branches qualify belongs in [Core](../Source/Core). A change to when the result becomes audible belongs in the processor.

## SequenceTree.Processor

**Which notes belong in the next audio block?** The [processor](../Source/Processor) owns the patch. Dragging a note can change its position, pitch and the timing of arrows leading to it. The audio thread cannot wait for the drag to finish or read a mixture of old and new values. The processor prepares the graph separately and gives each block a consistent version.

The processor also translates choices into scheduled MIDI. A short note can stop sounding while the voice is still waiting for its next step. That distinction belongs here even if the editor displays both times on the same arrow.

## SequenceTree.Editor

**What did the user mean by this gesture?** The [editor](../Source/Editor) records how a note connects to the start of another tree. Dropping the note on that starting point launches independent voices. Drawing an arrow to it sends the current voice into the other tree. Playback reads the type of connection without needing to know which mouse gesture created it.

The editor turns playback messages into temporary highlights. Closing the window clears the display while each traversal keeps its position and previous branch choices.

## SequenceTree.Plugin

**Who can create the window?** JUCE asks the [plugin](../Source/Plugin/SequenceTreePlugin.cpp) for an editor. This subclass knows both the processor and editor, keeping the window dependency out of the processor itself. Its terminal session survives a window closing, so a running command can finish.

## SequenceTree.Standalone

**Who hosts the plugin when SequenceTree runs on its own?** The [standalone app](../Source/Plugin/Standalone) owns the application window and remembers which patch to reopen. If the user adds a branch and quits with Don't Save, the next launch must leave that branch out. Only the standalone target links this module.

## Test support

The three modules in [Tests/Support](../Tests/Support) let tests enter the program at different points.

- `SequenceTree.CoreTestSupport` starts with prepared notes and records the path. Use it when two branches could sound alike but only one is correct.
- `SequenceTree.ProcessorTestSupport` starts with a patch and simulates a host. Use it to check which MIDI notes a branch produces and exactly when they start.
- `SequenceTree.EditorTestSupport` supplies the plugin window or an isolated drawing surface. Use it to check which notes move when the user drags a branch.

## JuceKit.Core

[JuceKit](../External/JuceKit) supplies code shared with other plugins. The graph and ornament editors both use its canvas gestures. SequenceTree decides whether a drag can create a branch or only extend a single chain. Keep that musical distinction in the application. The shared library describes its own boundaries in [Modules](../External/JuceKit/Documentation/Modules.md).

## How a module is put together

[JuceKit.json](../JuceKit.json) maps module names to folders and link dependencies. A file's module declaration selects its module within that folder. This matters for the standalone code nested under the plugin and for the three test modules sharing one folder. [Library headers](Development.md#header-units-libraries-and-macros) are compiled separately as header units.

A class interface is usually a partition, such as `export module SequenceTree.Processor:GraphState;`. The build generates the primary interface from the partitions. Other modules can name only exported declarations. Adding a partition needs no hand-maintained file list. Update this page when a module's responsibility changes.
