export module SequenceTree.Standalone;

/*
    SequenceTree.Standalone is SequenceTree as a program of its own, without a plugin host.
    StandaloneApp is the JUCE application and StandaloneWindow the window it opens. JUCE's
    standalone wrapper starts it through juce_CreateApplication, which StandaloneApp.cpp defines, so
    no other module imports it and only the standalone program links it.
*/

export import :Exports;
