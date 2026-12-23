# SequenceTree scripting language

A traversal is one voice moving through a graph of notes. A traversal rule is a [Luau](https://luau.org) script that chooses where the voice goes and what it plays. One rule is live at a time. Each traversal can keep its own position and variables.

## Try a rule

1. Open **Traversal rules** from the menu bar. Right-click in the rules list and choose **new rule**.
2. Replace the rule's text with the [first script](#script-structure). Wait for the status bar to show the compiled size.
3. Click **Make this the live traversal rule** in the rules window. Start playback in the standalone app or your DAW.
4. Change `node.pitch` in the call to `playNote` to `node.pitch + 12`. After the live rule compiles, listen for the same path an octave higher. Use a note near the middle of the keyboard so the result stays in MIDI range.

Opening another rule lets you edit it while the live rule keeps playing. The editor checks the text after a short pause in typing. If an edit fails to compile, the last successfully published program keeps playing.

[Script structure](#script-structure) | [Language](#language) | [Built-ins](#built-ins) | [Node properties](#node-properties) | [Limits and errors](#limits-and-errors) | [Examples](#examples)

## Script structure

Return a table containing the functions you want SequenceTree to call. This rule uses the built-in choice of child and plays the note it finds.

```lua
local Traversal = {}

function Traversal.main(self)
    local node = advance(1)
    if node == nil then
        return
    end

    playNote(node, node.pitch, node.duration, node.velocity)
end

return Traversal
```

The table name is up to you. SequenceTree recognizes four optional functions.

| Function | When SequenceTree calls it |
|---|---|
| `main(self)` | When a traversal needs its next step. Call `advance` to move, then `playNote` to sound a note. Without `main`, SequenceTree advances one step and uses the graph's note. |
| `advance(self, numSteps)` | When the traversal needs a destination, including during look-ahead. Return a node or `nil` for the end of a branch. Without this function, SequenceTree uses the built-in selection rule. |
| `init(self)` | When initializing a traversal's private state, including after a reset or a change of program. |
| `initShared(shared)` | When initializing state for a group of traversals, including after the group is cleared or a new program takes effect. |

The global function `advance(1)` asks SequenceTree to move. If you supply `Traversal.advance`, SequenceTree asks that function to choose the destination. Inside `Traversal.advance`, return the node directly. Calls to the global `advance` and `playNote` there cannot move the traversal or schedule a note: `advance` returns `nil` and leaves `current` where it was. The same holds in `Traversal.init`.

### Choosing where to keep a value

Use `local` for a value you need during one call. Use `self` for a value that one traversal needs on its next step, such as the counter in [Octave jump every fourth note](#octave-jump-every-fourth-note). Use `shared` for values that several traversals need to see. Playback and note previews have separate groups of traversals, each with its own `shared` table. Scripts cannot assign new global variables during playback.

### How look-ahead affects your rule

SequenceTree sometimes calls `Traversal.advance` to find the interval before the next note. It tries the choice before the voice actually moves. During this trial, the function sees its own counter changes, and `children()` leaves out a child whose trigger count the trial raised to its limit. SequenceTree discards the counter changes, console output and fault reports when the trial ends.

The trial works on **copies** of `self` and `shared`, including every table inside them. Assigning `self.steps += 1` or appending to `self.history` changes only the copy, so a visit is recorded once, when the voice actually moves.

Local variables at the top level of your script are not copied, so a change that `advance` makes to them survives the trial, also inside a table they hold. The editor warns about direct assignments to those variables. Store a counter directly on `self` or `shared` when its updates should take effect only on an actual move.

## Language

Use [Luau syntax](https://luau.org/syntax) for functions, tables, loops and expressions. For example, `7 / 2` gives `3.5` and `7 // 2` gives `3`. You can use compound assignments such as `self.steps += 1`.

Available libraries include `table`, `string`, `math`, `bit32`, `utf8`, `buffer` and `vector`. You can also use `debug.traceback` and basic functions such as `pairs`, `ipairs`, `tonumber`, `tostring`, `pcall` and `error`.

When the host moves to another point in a song, SequenceTree may replay earlier choices to reconstruct the sequence. The clock, coroutines and independent random generators could change those choices. SequenceTree disables `os`, `coroutine`, `math.random` and `math.randomseed`. Use the traversal's random values below. Use an ordered list when the order of choices matters.

## Built-ins

| Name | How to use it |
|---|---|
| `advance(numSteps)` | Move from `main` and return the destination node, or `nil` if the traversal ends. The maximum request is 64 steps. A value below 1 leaves an active traversal in place. The built-in walk skips intermediate nodes without counting their departures. |
| `playNote(node, pitch, duration, velocity)` | Specify the note for this step. Use MIDI pitch and velocity values from 0 to 127 and an interval in milliseconds. The last call in a step wins. If you advance without calling `playNote`, the step takes time but is silent. |
| `current` | Read the current node. A call to `advance` updates it. Check the return value before reading properties. |
| `children(node)` | Iterate with `for index, child in children(current) do ... end`. An unavailable child yields an index and `nil`. The loop continues to the next connection. |
| `traversal.id` | Identify the traversal whose rule is running. |
| `traversal.instance` | Distinguish running copies of the same traversal. |
| `traversal.random` | Read the step's non-negative random integer. Use `traversal.random % 4` for a value from 0 to 3. |
| `core.random(value, spread)` | Vary a number by a fraction of its value. For example, `core.random(50, 0.5)` gives a number between 25 and 75. |
| `print(value, ...)` | Write a line to the **Console** in the rules window. Spaces separate the values. A printed node includes its ID. |

### Choosing a child yourself

`children` filters out connections disabled for this traversal, exhausted trigger limits and children whose count limit is zero. It also skips ordinary zero-time chord connections by returning `nil` for them.

If you replace the built-in choice, you decide when a positive count limit qualifies. For example, increment `current.count` once and test `current.count % child.countLimit == 0` for each non-nil child. The built-in rule chooses the highest qualifying limit and uses probability weights to break ties. A custom choice must implement any switch holds and sub-loops it needs.

## Node properties

Read a property with a dot, as in `current.pitch` or `child.parent.id`. Only the four counts can be changed, with `=`, `+=` or `-=`. `repeat` is a word of the language, so that property is read as `node["repeat"]`.

| Property | Can change | Meaning |
| --- | --- | --- |
| `id` | No | The node's id |
| `pitch` | No | The node's MIDI pitch |
| `velocity` | No | The node's MIDI velocity |
| `duration` | No | The interval in milliseconds that the graph supplies for this step. The duration arrow can change when the note stops sounding. |
| `count` | Yes | How many times the walk has left this node |
| `switchCount` | Yes | Visits held on this node by its switch count |
| `triggerCount` | Yes | How many times this node has triggered |
| `subLoopCount` | Yes | How many sub-loops this node has run |
| `limit` (or `countLimit`) | No | The node's count limit |
| `triggerLimit` | No | The node's trigger limit |
| `switchLimit` | No | The node's switch count |
| `subLoopLimit` | No | The node's sub-loop limit |
| `["repeat"]` | No | The node's repeat value |
| `probability` | No | The node's probability setting |
| `childCount` | No | Number of connections, including ones that yield `nil` in `children` |
| `eligible` | No | Always 1 on a node. Check for `nil` before reading a child. |
| `lastChild` | No | The child the walk last chose from this node, or `nil` |
| `parent` | No | The node this one hangs from, or `nil` for a root |
| `traversalId` | No | The running traversal’s ID, equal to `traversal.id` |

Reading a property that does not exist is an error. Nodes can be compared with `==` and used as table keys.


## Limits and errors

SequenceTree runs a rule's top-level code when it compiles the rule. That code must return the function table within 8,192 execution checks. During playback, an outer call and its nested calls share the execution and memory allowances below.

| Resource | Limit |
|---|---|
| Execution checks per outer call | 8,192 |
| Memory growth during an outer playback call and its nested calls | 256 KiB |
| Memory pool for the whole program | 4 MiB |
| Lines printed per call | 16 |

An execution check is a point where Luau can interrupt a script, such as a loop iteration. Comparisons in `table.sort` also count, and library functions that go through text or tables, such as `string.find` and `table.concat`, use more checks the longer their input is. One line of code can therefore use many checks. A look-ahead that a function causes, such as reading a node's `duration` in `main`, uses the checks of that call but has a memory allowance of its own.

- **Compile errors** prevent the new program from going live. Check the indicated line and column. Errors while running the top level, including exceeding a limit, also prevent publication, and name the line that was running.
- **Warnings** let the program run. The strict type checker can catch a misspelt property. Declare a counter with `function Traversal.main(self: { steps: number })` and an optional node result with `function Traversal.advance(self, numSteps): Node?`. The editor also flags duplicate conditions and unreachable code. A first-line comment such as `--!nolint DuplicateCondition` or `--!nolint UnreachableCode` suppresses that lint check.
- **Runtime faults** interrupt a call in a running program. Check **Errors** for the reason, function, line and call history. An error in a `table.sort` comparator names the comparator's line, then the line that called `table.sort`. If `main` stops before requesting a note, that step is silent. A runtime fault does not reinstate an older program.

## Editing rule files

Open the terminal in the rules window to create the patch's workspace. Edit the `.luau` files under `rules/` in an external editor. Saving a file updates the patch as an undoable edit. Save the patch to keep the change with the rest of the graph.

Read `manifest.json` to identify the active file, `.sequencetree/diagnostics.json` for errors and warnings, and `.sequencetree/console.log` for recent output. SequenceTree regenerates these files. Make changes in the rule files themselves.

## Examples

Each example is a complete script you can paste into the Traversal Rules window.

### Humanised velocity

Plays every node as written, but varies its velocity by up to 20% either way.

```lua
local Traversal = {}

function Traversal.main(self)
    local next = advance(1)

    if next == nil then
        return
    end

    local velocity = core.random(next.velocity, 0.2)

    playNote(next, next.pitch, next.duration, velocity)
end

return Traversal
```

### Octave jump every fourth note

Each traversal counts its own steps in `self.steps`. The fourth, eighth and subsequent multiples of four sound an octave higher.

```lua
local Traversal = {}

function Traversal.init(self)
    self.steps = 0
end

function Traversal.main(self: { steps: number })
    local next = advance(1)

    if next == nil then
        return
    end

    self.steps += 1

    local pitch = next.pitch

    if self.steps % 4 == 0 then
        pitch += 12
    end

    playNote(next, pitch, next.duration, next.velocity)
end

return Traversal
```

### Random rests

About half the steps are silent. The walk still moves and keeps time on every step.

```lua
local Traversal = {}

function Traversal.main(self)
    local next = advance(1)

    if next ~= nil and traversal.random % 2 == 0 then
        playNote(next, next.pitch, next.duration, next.velocity)
    end
end

return Traversal
```

### A rule for one traversal

Use `node.traversalId` to lower traversal 2 by an octave. Other traversals keep the original pitch.

```lua
local Traversal = {}

function Traversal.main(self)
    local node = advance(1)

    if node == nil then
        return
    end

    local pitch = node.pitch

    if node.traversalId == 2 then
        pitch -= 12
    end

    playNote(node, pitch, node.duration, node.velocity)
end

return Traversal
```

### Random walk

Choose uniformly among the children that pass the eligibility checks. This rule ignores probability weights and the usual count-limit schedule. It takes one step per call, even if the caller requests more. Returning `nil` ends the branch. The root’s loop limit still controls whether another pass begins.

```lua
local Traversal = {}

function Traversal.main(self)
    local next = advance(1)

    if next == nil then
        return
    end

    playNote(next, next.pitch, next.duration, next.velocity)
end

function Traversal.advance(self, numSteps): Node?
    local options = 0

    for _, child in children(current) do
        if child ~= nil then
            options += 1
        end
    end

    if options == 0 then
        return nil
    end

    local pick = traversal.random % options

    current.count += 1

    for _, child in children(current) do
        if child ~= nil then
            if pick == 0 then
                return child
            end

            pick -= 1
        end
    end

    return nil
end

return Traversal
```
