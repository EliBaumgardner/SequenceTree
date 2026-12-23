export module SequenceTree.Core;

/*
    SequenceTree.Core is the part of SequenceTree that runs without JUCE: the plain graph model the
    audio thread reads (GraphSnapshot, NodeInfo, ArrowInfo, TraversalInfo, OrnamentInfo), the Luau
    script compiler and runtime that turn a traversal rule into a ScriptProgram and run it
    (ScriptRun), and one walk through a graph (TraversalLogic, ChildSelector, ModulatorWalk). The
    processor and the editor import it; it imports no other SequenceTree module.
*/

export import :Exports;
