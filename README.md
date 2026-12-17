<div align="center">

# SequenceTree

**Draw a graph. Hear a sequence.**

A polyphonic, generative MIDI sequencer. You draw trees of notes, and traversals walk them: counting their visits, branching, looping, spawning one another, and playing many voices at once.

![C++23](https://img.shields.io/badge/C%2B%2B23-1f2328?style=for-the-badge&logo=cplusplus&logoColor=white)
![JUCE 8](https://img.shields.io/badge/JUCE_8-1f2328?style=for-the-badge&logo=juce&logoColor=white)
![CMake](https://img.shields.io/badge/CMake-1f2328?style=for-the-badge&logo=cmake&logoColor=white)
![Catch2](https://img.shields.io/badge/Catch2-1f2328?style=for-the-badge)
![AU · VST3 · Standalone](https://img.shields.io/badge/AU_·_VST3_·_Standalone-1f2328?style=for-the-badge)
![MIT License](https://img.shields.io/badge/MIT_License-1f2328?style=for-the-badge)
[![tests](https://github.com/EliBaumgardner/SequenceTree/actions/workflows/tests.yml/badge.svg)](https://github.com/EliBaumgardner/SequenceTree/actions/workflows/tests.yml)

<img src="Documentation/media/demo.gif" alt="SequenceTree playing a graph: nodes light up as the sequence walks through them" width="800">

[Getting started](#getting-started) · [How a traversal unfolds](Documentation/UserGuide.md#how-a-traversal-unfolds) · [Drawing](Documentation/UserGuide.md#drawing-a-graph) · [Node types](Documentation/UserGuide.md#node-types) · [Node values](Documentation/UserGuide.md#node-values) · [Polyphony](Documentation/UserGuide.md#polyphony) · [Ornaments](Documentation/UserGuide.md#ornaments) · [Building](#building) · [Scripting guide](Documentation/ScriptingLanguage.md) · [Architecture](Documentation/Architecture.md)

</div>

---

## What it is

A music sequencer is a device which generates and modifies a musical pattern (sequence) over time. SequenceTree displays musical information on an editable graph which allows the user to create complex sequences.

## Getting started

Open the standalone app or load the plugin in your digital audio workstation (DAW). On the instrument you want to hear, select **SequenceTree** as the MIDI input. Enable input monitoring if your DAW requires it.

The user guide walks you through your first sequence.<sub>[1][guide]</sub> The scripting guide shows how to customize playback with Luau.<sub>[2][scripts]</sub>

## Building

You need Git, the Xcode command line tools with a C++23 compiler, CMake 3.22 or later and Python 3.9 or later. Clone the repository with Git so you can fetch the five submodules.

```bash
git clone https://github.com/EliBaumgardner/SequenceTree.git
cd SequenceTree
git submodule update --init
cmake -S . -B cmake-build-release -DCMAKE_BUILD_TYPE=Release
cmake --build cmake-build-release --target SequenceTree_Standalone
open cmake-build-release/SequenceTree_artefacts/Release/Standalone/SequenceTree.app
```

To install the AU and VST3 plugins, run the following command and rescan plugins in your DAW. **This replaces existing copies in your user plugin folders.**

```bash
cmake --build cmake-build-release --target SequenceTree_AU SequenceTree_VST3
```

The development guide covers Debug builds and tests.<sub>[3][development]</sub> Windows and Linux builds are unverified.

## License

SequenceTree's own source is available under the [MIT license](LICENSE). [JUCE](https://juce.com) has separate licensing terms.

## Documentation

1. [User guide][guide] covers MIDI routing, controls and how a sequence plays.
2. [Scripting guide][scripts] explains the Luau functions and includes complete examples.
3. [Development guide][development] covers build configurations, testing and source layout.
4. [Architecture](Documentation/Architecture.md) traces a graph edit from the editor to MIDI output.
5. [Writing C++ header overviews](Documentation/HeaderOverviews.md) gives examples and a review checklist.

[guide]: Documentation/UserGuide.md
[scripts]: Documentation/ScriptingLanguage.md
[development]: Documentation/Development.md
