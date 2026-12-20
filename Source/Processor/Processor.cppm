export module SequenceTree.Processor;

/*
    SequenceTree.Processor is the plugin instance without its editor. SequenceTreeAudioProcessor
    owns the saved document (GraphState, TraversalRuleState, OrnamentLibraries), the audio model
    that RTGraphBuilder and AudioSnapshotPublisher build from it, playback (TraversalSession,
    EventManager) and the output channels (AudioUIBridge, VirtualMidiOutput). It imports
    SequenceTree.Core; the editor imports it and names only the declarations it exports.
*/

export import :Exports;
