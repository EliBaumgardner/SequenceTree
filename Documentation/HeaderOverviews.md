# Writing C++ header overviews

A SequenceTree header overview tells a developer what this file contributes to the sequencer. Assume the reader knows C++ and basic music but has opened no other file. After the first sentence they should know what they would come here to change.

## Write from the code

Read the complete header. Follow one use through the implementation and a caller or test. Find a plausible change that would produce a different result. If the reason is unclear, check the original change or design discussion and verify that the reason still holds.

Name the type and explain its part in the system. For a header that declares several related types or free functions, name the shared purpose of the file. For a test fixture, say what situation the test can create and what it can observe.

Check the opening against the nearest related file. Consider three developers working on the same pitch change.

- [Modulator](../Source/Editor/Nodes/Modulator.cppm) lets the user enter a signed pitch offset on a square node. Start here if the field shows an absolute pitch.
- [ModulatorWalk](../Source/Core/Traversal/ModulatorWalk.cppm) tracks which step of the pattern applies to the melody. Start here if the pattern restarts on the wrong note.
- [NotePlan](../Source/Processor/Playback/Dispatch/NotePlan.cppm) combines that step with the note and the voice's settings. Start here if the right step produces the wrong transposition.

“A modulator changes the pitch of a melody” could introduce any of those files. Each opening needs the part of the decision that belongs to its own file.

An example earns its place when it clarifies that responsibility. Remove the example and read the remaining text. If the job disappears with it, rewrite the opening. If the example would fit a different header better, move it there or cut it. A simple type may need only one sentence.

Use musical concepts in prose. When a rule depends on a count, say who counts what and where. “The voice can take this branch on every fourth choice at the fork” identifies the voice, the action and the place. “Every fourth visit” leaves the reader guessing whether playback counts arrivals at the fork or notes played on that branch. A field name alone leaves the same question open.

## Examples

**Why does one arrow keep its typed interval while another loses it?** In a chain of three notes, dragging the middle note carries the last note along. [GraphDocument](../Source/Editor/Canvas/GraphDocument.cpp) determines which notes move. [ArrowBindingOps](../Source/Processor/Document/Graph/ArrowBindingOps.cpp) preserves a typed interval when both ends move together. The [canvas test](../Tests/Integration/Editor/Canvas/CanvasTests.cpp) checks that the first arrow loses its typed interval and the second keeps it. The distinction depends on which notes move together.

**What plays when a script fails to compile?** [ActiveRulePublisher](../Source/Processor/AudioModel/ActiveRulePublisher.cppm) distinguishes a syntax error introduced while typing from a syntax error in a newly loaded patch. During typing, keeping the last working version lets the music continue. On load, the same fallback would run another patch's script. [Rule publishing tests](../Tests/Integration/Processor/AudioModel/RulePublishingTests.cpp) check that the built-in rule takes over in that case.

**Why have two publishers?** [AudioSnapshotPublisher](../Source/Processor/AudioModel/AudioSnapshotPublisher.cppm) decides which graph and rule belong together. [JuceKit's publisher](../External/JuceKit/Core/Realtime/SnapshotPublisher.cppm) decides when the previous pair can be released. Giving both the description “publishes snapshots safely” would leave a maintainer guessing where to fix a mismatched rule. The [architecture guide](Architecture.md#keeping-a-snapshot-alive) traces their interaction.

**What can the test detect?** The [grace note fixture](../Tests/Support/OrnamentFigures.cppm) gives the notes unequal lengths. The [playback test](../Tests/Integration/Processor/Playback/OrnamentPlaybackTests.cpp) can catch a scheduler that splits time evenly by checking when the original pitch starts. The fixture's construction steps are already visible in its implementation.

**What does the script control?** The [script bindings](../Source/Core/Script/ScriptBindings.cppm) let a rule choose where a voice goes and what it plays. Follow the choice in both directions. Playback gives the script a view of the branches a voice can take. The script returns its choice and playback follows it. An example about a branch opening every fourth time explains the [built-in selection rule](../Source/Core/Traversal/Choice/TraversalRule.cppm) and belongs there.

**What do the voices share?** The [playback graph](../Source/Core/Model/GraphSnapshot.cppm) describes the paths and musical settings available to all voices for an audio block. Each voice remembers its own position and earlier choices. The [counter test](../Tests/Unit/Traversal/NodeStateTableTests.cpp) checks that clearing one voice's history leaves another's intact.

## Review in isolation

1. Read just the first sentence with the filename hidden. Can a reader tell which problem the type solves? Cover the type name too. If the rest of the sentence could describe its neighbour just as well, identify the decision that distinguishes them.
2. Identify the participants in each action. When a node moves, which node stays put? When playback counts choices, which voice makes them and at which fork? Replace vague verbs with the actual action.
3. Change one condition and predict the result. Compare the prediction with a caller or test. For a transfer between threads, check what the sender supplies, when the receiver uses it and what happens if the receiver falls behind.
4. Reread the entire overview in order. Each sentence should answer a question the preceding one raises. Check it again when the implementation or callers change. Follow links to guides that cover the same decision. At 80 words, look for details that belong in a guide.

## When a local comment earns its place

Reserve a short implementation comment for a constraint that a careful reader could still miss at the point of change. Name the plausible mistake and its consequence. Keep the broader explanation in the overview.

For example, [EventManager](../Source/Processor/Playback/EventManager.cpp) copies a pending note before removing it. Replacing the copy with a reference looks harmless until the scheduler fills that slot with a different note. The [orphaned note test](../Tests/Integration/Processor/Playback/PlaybackTests.cpp) checks that the right voice restarts.

The [Linux kernel style guide](https://docs.kernel.org/process/coding-style.html#commenting) cautions against narrating function bodies. A [study of Linux, FreeBSD and OpenSolaris comments](https://research.cs.queensu.ca/home/ahmed/home/teaching/CISC880/F17/papers/Comments_ICSE2009.pdf) found that programmers also use comments to record ordering and synchronisation requirements. In [VirtualMidiOutput](../Source/Processor/VirtualMidiOutput.cpp) the important fact is the consequence of swapping two lines. A note arriving just as the sender goes to sleep could miss its wakeup.

## Placement and check

Each `.h` and `.cppm` under `Source/` and `Tests/` has one `/* ... */` block after includes, module declarations and imports, before the first declaration. Put delimiters on separate lines at the left margin. Indent prose four spaces and wrap near 100 columns. Keep routine implementation details out of comments.

The structural check verifies placement and formatting. A passing check cannot tell whether the explanation is true or useful.

```bash
python3 External/JuceKit/Tools/CheckHeaderOverviews.py Source Tests
python3 External/JuceKit/Tools/CheckHeaderOverviews.py Source/Processor/VirtualMidiOutput.cppm
```

## Why these review questions

**Explain why the responsibility matters.** [Ko, DeLine and Venolia](https://www.cs.cmu.edu/~marmalade/papers/Ko2007InformationNeeds.pdf) observed developers postponing decisions when design knowledge was missing. [Al Safwan, Elarnaoty and Servant](https://www.sciencedirect.com/science/article/abs/pii/S0164121222000668) found that constraints and alternatives were often absent from accounts of code changes. A useful check here is whether a maintainer could predict which interval survives the drag. That question only makes sense once the reader knows that an arrow can derive timing from the distance between its endpoints.

**Separate a class's job from its neighbours' jobs.** [Rani and colleagues](https://arxiv.org/pdf/2107.04521) found distinct kinds of information in class comments across Java, Python and Smalltalk. Frequency alone cannot tell us which helps a C++ reader. Two production examples show how to choose. [JUCE's AbstractFifo](https://github.com/juce-framework/JUCE/blob/master/modules/juce_core/containers/juce_AbstractFifo.h) distinguishes managing positions from owning storage. [Chromium's WeakPtr](https://github.com/chromium/chromium/blob/main/base/memory/weak_ptr.h) explains when a caller can tolerate work being dropped. Apply those questions to ownership in the two publishers and to the [stop request that must survive a full queue](../Source/Editor/Canvas/Gestures/NotePreviewGestures.cppm).

**Choose the right place for the explanation.** [Software Engineering at Google, chapter 10](https://abseil.io/resources/swe-book/html/ch10.html) distinguishes readers looking up a known API from those discovering its purpose. [Documenting Software Architectures, section P.5](https://www.informit.com/articles/article.aspx?p=1641654&seqNum=5) recommends recording consequential rationale and limiting repetition. The header explains what one class guarantees. The [loop example](Architecture.md#returning-to-a-loop) follows the host, the voice and the script together. The [scripting guide](ScriptingLanguage.md#returning-to-a-loop) tells a rule author where to put a counter.

**Check what the reader can predict.** [Nielebock and colleagues](https://jacobkrueger.github.io/assets/papers/Nielebock2019Comments.pdf) found inconsistent gains on small programming tasks. An [eye-tracking study](https://www.se.cs.uni-saarland.de/publications/docs/APB%2B25.pdf) found that participants could value comments without consistently performing better. Neither establishes a universal word limit. [Uddin and Robillard's surveys](https://www.cs.mcgill.ca/~martin/papers/ieeesw2015.pdf) identify ambiguity, missing information and errors as serious problems. A concrete prediction such as “stopping 2a leaves 2b running” is easier to challenge than a claim that flags manage playback.
