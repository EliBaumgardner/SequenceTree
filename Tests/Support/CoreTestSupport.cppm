export module SequenceTree.CoreTestSupport;

/*
    SequenceTree.CoreTestSupport is the setup the JUCE-free unit tests share: graph shapes to walk
    (TraversalShapes), walks that record the nodes they reach (TraversalWalks) and a compiled
    script with its node state (ScriptFixture).
*/

export import :ScriptFixture;
export import :TraversalShapes;
export import :TraversalWalks;
