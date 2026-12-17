export module SequenceTree.Plugin;

/*
    SequenceTree.Plugin is the composition root. SequenceTreePlugin derives from
    SequenceTreeAudioProcessor and creates the editor, so it is the one module that imports both
    SequenceTree.Processor and SequenceTree.Editor; createPluginFilter, which JUCE's plugin
    wrappers call, creates it.
*/

export import :SequenceTreePlugin;
