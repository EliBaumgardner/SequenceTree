# Writing C++ header overviews

Write for a developer who knows C++ and the basics of music but is new to SequenceTree. After reading the block, the developer should understand the header’s purpose, how the relevant parts of the program work together and where to look next.

## When and where

Every `.h` and every module interface (`.cppm`) gets one `/* ... */` block after the includes, the module declaration and the imports, and before the first declaration. Put the delimiters on separate lines at the left margin. Indent the text four spaces and wrap near 100 columns. No other code comments are allowed. A header or module interface speaks for its `.cpp` too.

Write the overview with a new header. Whenever behavior changes, check the responsible header even if only a `.cpp` changed. Correct a misleading or incomplete explanation in the same edit. Leave an accurate overview alone.

## Decide what belongs

1. **Trace one ordinary use.** Read the declarations, implementation and relevant callers. Follow the input or user action to its result. Verify who makes each decision. Check exceptions before claiming something always happens.
2. **Lead with purpose.** Name the class and the result it provides in SequenceTree. For a header of related types or values, explain what connects them and which distinction matters to code using them.
3. **Explain the essential relationship.** Identify who supplies what, what the class does with it and who receives the result. Explain why a mechanism matters through its effect. Include ownership, threading or a constraint when omitting it would give a reader the wrong understanding of the class.
4. **Keep the scope local.** Document decisions where they are made. Explain a consequence elsewhere only when the reader needs it there. Omit declaration inventories, private tuning values, change history, plans and walkthroughs of individual branches.

## Make the explanation explicit and searchable

- Name the actor and the action. Introduce each object before referring to it. If a reader could infer two meanings, repeat the specific noun. Use one term per concept. Remove repeated information and keep repeated terminology when it clarifies a relationship.
- Pair plain language with the exact code name that lets a reader investigate further. Name a function when it identifies where behavior starts or passes between classes. Explain what the function does in that relationship.
- Define unfamiliar terms at first use. If the definition takes the reader away from the header’s purpose, reconsider the detail. Never compress an explanation into shorthand the reader cannot look up.
- Give each sentence one main idea. Shorten the overview by removing secondary details. Keep every step needed to understand the remaining explanation.

## Examples

```cpp
/*
    VirtualMidiOutput creates a virtual MIDI port through which other
    applications can receive notes played or previewed in SequenceTree.

    Each call to SequenceTreeAudioProcessor::processBlock covers a short
    interval of audio called an audio block. During playback and note
    previews, processBlock passes the MIDI messages for the current
    audio block to VirtualMidiOutput::mirrorBlock.

    MIDI messages within the same audio block can occur at different
    times. VirtualMidiOutput calculates when to send each MIDI message
    from its position within the audio block.

    VirtualMidiOutput runs a dedicated sender thread that sends each
    MIDI message at its scheduled time through SequenceTree's virtual
    MIDI port to applications that have selected the virtual MIDI port
    as a MIDI input.
*/
```

“Batches” leaves the grouping unexplained. “Audio block” has a definition and a searchable entry point. The last paragraph names the sender, port and receiving applications. Calling the port “the device” would suggest a second object.

```cpp
/*
    CommandFifo stores commands from one thread so a second thread can
    read them in the order they arrived. Each queue supports one writer
    and one reader. For example, VirtualMidiOutput uses a CommandFifo to
    pass MIDI messages and their scheduled times from the audio thread
    to the thread that sends the messages through the virtual MIDI port.

    When the queue is full, CommandFifo drops the incoming command and
    sets the overflowed flag so the reader can detect a lost command.
*/
```

A caller needs to know a command can be lost. The number of bytes reserved for a MIDI message does not explain how notes reach another application. Choose details by their consequences. Neither example sets a length or paragraph count.

## Review the whole block

First read the draft without the source. Use only the draft to answer the applicable questions.

- What does this header contribute to SequenceTree?
- Who does what, and where does the result go? For related values, what distinguishes them?
- Which exact name would I search for to follow the explanation? Does the prose explain that name’s role?
- Could a term or reference mean something else to a newcomer?

Then check the answers against the current source. Verify each named symbol, relationship, timing claim and guarantee against its declaration, implementation or caller. Keep the evidence outside the header.

For each problem, identify the exact phrase and the missing fact, competing interpretation or conflicting code. Rewrite the affected sentence before adding a paragraph. Read the entire block again. Cut any sentence whose removal would leave the reader with the same understanding and the same ability to investigate.

## Run the review

From the repository root, run the first command for all headers and module interfaces under `Source/` and `Tests/`. The second command checks just the header responsible for sending virtual MIDI.

```bash
python3 External/JuceKit/Tools/CheckHeaderOverviews.py Source Tests
python3 External/JuceKit/Tools/CheckHeaderOverviews.py Source/Processor/VirtualMidiOutput.cppm
```

You can also pass a directory or a `.cpp` file. The checker selects the matching header or module interface beside the implementation when one exists. Include any other header whose explanation depends on the changed behavior.

The structural check cannot tell whether the prose is clear or accurate. For an independent review, give a reader the overview alone and ask the questions above. If the reader has to guess, identify the missing information and verify the answer in the code before revising the overview.
