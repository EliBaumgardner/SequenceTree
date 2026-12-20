export module SequenceTree.Processor;

/*
    SequenceTree.Processor is the plugin instance without its editor. SequenceTreeAudioProcessor
    owns the saved document (GraphState, TraversalRuleState, OrnamentLibraries), the audio model
    that RTGraphBuilder and AudioSnapshotPublisher build from it, playback (TraversalSession,
    EventManager) and the output channels (AudioUIBridge, VirtualMidiOutput). It imports
    SequenceTree.Core; the editor imports it and names only the declarations it exports.
*/

export import :ArrowBindingOps;
export import :AudioSnapshotPublisher;
export import :AudioUIBridge;
export import :BridgeCommands;
export import :BridgeRecording;
export import :ChordScheduler;
export import :Clipboard;
export import :CommandFifo;
export import :ConsoleTextRing;
export import :CrossRootScheduler;
export import :DispatchContext;
export import :EditorCommands;
export import :EncapsulationOps;
export import :EventManager;
export import :FlagScheduler;
export import :GraphState;
export import :HostTestPort;
export import :NodeFactory;
export import :NodeRowMap;
export import :NoteDispatch;
export import :NotePlan;
export import :NoteScheduler;
export import :OrnamentFigure;
export import :OrnamentLibraries;
export import :OrnamentSymbol;
export import :PlaybackEngine;
export import :PluginDocument;
export import :PluginProcessor;
export import :ProjectWorkspaceSync;
export import :PublishedLibraries;
export import :RTGraphBuilder;
export import :RTGraphConverter;
export import :RecentPatches;
export import :ScriptReporter;
export import :StateCopy;
export import :StateJson;
export import :TraversalDispatcher;
export import :TraversalDisplay;
export import :TraversalRuleState;
export import :TraversalSession;
export import :TraversalState;
export import :TraversalStepper;
export import :TypedProperties;
export import :UnsavedChanges;
export import :ValueTreeIdentifiers;
export import :VirtualMidiOutput;
export import :WorkspaceDirectory;
