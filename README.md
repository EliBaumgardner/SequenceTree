# SequenceTree

SequenceTree is a MIDI sequencer for macOS. Draw a melody as a tree of notes, then let playback follow different branches on successive passes. You can layer independent voices and write custom playback rules in Luau.

SequenceTree runs as a standalone app, an Audio Unit (AU) or a VST3 instrument. A connected synthesizer or sampler produces the sound.

<img src="Documentation/media/demo.gif" alt="Nodes light up as SequenceTree plays successive branches of a graph" width="800">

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
