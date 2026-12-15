# SequenceTree Scripting Language

A traversal script decides how SequenceTree walks your graph and what each step plays. You write it in the Traversal Rules window, in [Luau](https://luau.org), and it runs every time a note ends.

Without a script, the walk follows the built-in rules: count limits, switch counts and sub-loops pick the next node, and that node plays its own pitch, velocity and arrow length. A script can keep all of that and change only what is played, or take over the walk entirely.

The editor checks your script 250 ms after you stop typing. Errors are marked on the line they occur on, and the status bar shows how large the script compiled to. While a script has errors, the last version that compiled keeps playing. Rule files in a project's workspace folder end in `.luau`, so outside editors colour them as Luau.

- [Script structure](#script-structure)
- [Language](#language)
- [Built-ins](#built-ins)
- [Node properties](#node-properties)
- [Limits and errors](#limits-and-errors)
- [Examples](#examples)


## Script structure

A script makes one table, gives it functions, and returns it. The table's name is yours to choose.

```lua
local Traversal = {}

function Traversal.init(self)
    self.steps = 0
end

function Traversal.main(self)
    local node = advance(1)

    if node == nil then
        return
    end

    playNote(node, node.pitch, node.duration, node.velocity)
end

return Traversal
```

Four function names are special, and each is optional:

- `main(self)` runs each time a note ends. It moves the walk with `advance` and chooses what is heard with `playNote`. If a step never calls `playNote`, that step is silent but still keeps time, and the walk carries on. Without `main`, the walk moves one node and plays it as written.
- `advance(self, numSteps)` replaces how the walk moves. Yours then owns counting, switch counts and sub-loops, and returns the node to land on, or `nil` to end the walk. Without it, the built-in walk is used. Your `advance` chooses where the walk goes; calling `advance` or `playNote` inside it does nothing.
- `init(self)` sets up a traversal's own variables. It runs when the traversal starts, when it is reset, and when the script recompiles.
- `initShared(shared)` sets up the variables every traversal shares. It runs when the script recompiles and when playback clears its traversals.

**Variables.** `self` is the traversal's own table: what a traversal stores in it is kept from one step to the next, and every traversal has its own. `shared` is one table that every traversal playing the script sees. Give both their starting values in `init` and `initShared`, so a value that is itself a table is made fresh for each traversal. A script cannot set a global variable while it plays; keep values in `self`, `shared` or `local` variables.

Any other function you write, local or in the table, is a helper you can call from `main` or `advance`.


## Language

Scripts are plain Luau: numbers, text, booleans, `nil`, tables used as lists and records, functions, `if`, `while`, `for` and `repeat` loops, and the compound assignments `+=` and `-=`. The [Luau documentation](https://luau.org/syntax) describes the language; arithmetic follows Luau, so `7 / 2` is `3.5`, `7 // 2` is `3`, `-7 % 3` is `2`, and dividing by zero gives `inf`.

These libraries are open: `table`, `string`, `math`, `bit32`, `utf8`, `buffer`, `vector`, `debug.traceback` and the basic functions such as `pairs`, `ipairs`, `tostring`, `tonumber`, `type`, `select`, `pcall` and `error`. Three things are closed, because a walk and its replay must make the same choices: the clock (`os`), coroutines, and `math.random`. Use `core.random` and `traversal.random` for randomness; they come from the traversal's own random state, so a replay plays the same walk.

Three rules keep a walk repeatable:

- **`advance` does not change a table stored inside a variable.** To know how long a note lasts, SequenceTree asks your `advance` where it would go next and then throws its changes away. It puts back `self`, `shared` and the counts, but not a table stored inside them, such as `self.history`. Change such tables in `main`. Assignments to captured locals also survive trials. The editor warns about direct assignments in `advance`.
- **Keep order in a list, never in a table keyed by tables.** A table keyed by numbers, text or nodes visits its keys in the same order every time; one keyed by other tables does not.
- **A step that faults is silent.** If `main` stops with an error before it calls `playNote`, that step plays nothing, and the walk carries on.


## Built-ins

| Name | What it does |
| --- | --- |
| `advance(numSteps)` | Moves the walk `numSteps` nodes and returns the node it lands on, or `nil` when the walk has ended. Nodes it passes over are skipped entirely and are not counted. A `numSteps` above 64 counts as 64, and one below 1 leaves the walk on the current node. Call it from `main`. |
| `playNote(node, pitch, duration, velocity)` | Plays the next note on `node`. Pitch and velocity are MIDI values, clamped to 0–127. Duration is in milliseconds and sets how long this note lasts. A step plays one note: if `main` calls `playNote` more than once, the last call replaces the earlier ones. Call it from `main`. |
| `current` | The node the walk is on. Move the walk with `advance`. |
| `children(node)` | The arrows leaving `node`, walked with `for index, child in children(current) do ... end`. A child the walk cannot take right now (its count limit, trigger limit or traversal rules rule it out) reads as `nil`, and the loop carries on past it. |
| `traversal.id` | Which traversal this is. Every traversal runs its own copy of the script, so this is the traversal whose walk the script is moving. |
| `traversal.instance` | Which running copy of that traversal this is. |
| `traversal.random` | A large non-negative whole number, new on every step. Use `%` to bring it into range, as in `traversal.random % 4`. |
| `core.random(value, spread)` | A decimal spread evenly around `value`: `core.random(50, 0.5)` is anywhere from 25 to 75. |
| `print(value, ...)` | Writes one line to the Console in the rules window, its values separated by spaces; a node is written as `node #` and its id. One run of `main` or `advance` prints at most 16 lines; the Console notes when more were left out. |


## Node properties

Read a property with a dot, as in `current.pitch` or `child.parent.id`. Only the four counts can be changed, with `=`, `+=` or `-=`. `repeat` is a word of the language, so that property is read as `node["repeat"]`.

| Property | Can change | Meaning |
| --- | --- | --- |
| `id` | No | The node's id |
| `pitch` | No | The node's MIDI pitch |
| `velocity` | No | The node's MIDI velocity |
| `duration` | No | How long the node lasts in milliseconds, from the length of the arrow leaving it |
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
| `childCount` | No | How many arrows leave the node |
| `eligible` | No | 1 for any child reached through `children`; children the walk cannot take already read as `nil` |
| `lastChild` | No | The child the walk last chose from this node, or `nil` |
| `parent` | No | The node this one hangs from, or `nil` for a root |
| `traversalId` | No | The id of the traversal that advanced and landed on the node, the same number as `traversal.id`. Use it to give each traversal its own rules, as in `if node.traversalId == 2 then ... end` |

Reading a property that does not exist is an error. Nodes can be compared with `==` and used as table keys.


## Limits and errors

Scripts run while audio plays, so each call has fixed limits:

| Limit | Value |
| --- | --- |
| Steps per outer call, including nested calls, loop turns and returns | 8,192 |
| Memory shared by an outer call and its nested calls | 256 KB |
| Memory a script holds in all | 4 MB |
| Lines printed per call | 16 |

A call that goes over its steps or its memory stops where it is; if `main` had not called `playNote` yet, that step is silent. `table.sort` counts its comparisons as steps, so a long list sorts only within the limit. Every fault is reported in the Errors pane of the rules window with the reason, the function and line it stopped in, and the calls that led there.

The editor reports grammar errors with the line and column they occur on, every one at once, and an error the script hits when it first runs, such as indexing `nil` at the top of the file, on its line. A script with errors is never played: the last version that compiled keeps running until the errors are fixed. The editor also checks types in strict mode against the built-ins above, so a misspelt node property is caught as you write it. What it finds is shown as a warning and never stops a script from playing. Two of Luau's lint checks run as well: a condition tested twice in one `if` chain, and code after a `return` that can never run. The checks that flag every unused or reused name are off, because a short script often keeps such names on purpose. A comment on the first line, `--!nolint DuplicateCondition` or `--!nolint UnreachableCode`, turns one of them off for that rule. Two common shapes draw a warning until the script says what it means: arithmetic on a variable of `self` wants `self` given a type, as in `function Traversal.main(self: { steps: number })`, and an `advance` that returns `nil` on one path and a node on another wants its result declared, as in `function Traversal.advance(self, numSteps): Node?`.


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

A variable in `self` keeps counting across steps, so every fourth note is raised an octave.

```lua
local Traversal = {}

function Traversal.init(self)
    self.steps = 0
end

function Traversal.main(self: { steps: number })
    local next = advance(1)

    self.steps += 1

    if next == nil then
        return
    end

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

Every traversal runs the same script, so `traversalId` lets each one behave differently. Here traversal 2 plays an octave down and every other traversal plays as written.

```lua
local Traversal = {}

function Traversal.main(self)
    self.selectedNode = advance(1)

    local node = self.selectedNode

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

Replaces the built-in walk: from each node, it moves to a random child the walk is allowed to take, and ends when there is none.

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
