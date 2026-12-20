export module SequenceTree.Editor;

/*
    SequenceTree.Editor is the plugin window. SequenceTreeAudioProcessorEditor owns the canvas
    (NodeCanvas, with NodeController routing its mouse events to the gesture classes), the bars,
    the menus and the panes for each system the user edits: nodes, arrows, traversals,
    encapsulation, paint, ornaments and rules. It imports SequenceTree.Processor and
    SequenceTree.Core and exports only what the plugin module and the tests name.
*/

export import :Arrow;
export import :ArrowMenu;
export import :ArrowTraversalGate;
export import :AudioCommandDrainer;
export import :BindPane;
export import :BottomBar;
export import :CanvasFrame;
export import :CanvasToolHandler;
export import :DroppedNotesWarning;
export import :DurationArrowGestures;
export import :DurationArrowView;
export import :EditorCommandManager;
export import :EditorWorkspace;
export import :EncapsulationGestures;
export import :EncapsulationView;
export import :Encapsulator;
export import :ErrorLogPane;
export import :FigureDocument;
export import :GraphDocument;
export import :MenuArea;
export import :Node;
export import :NodeArrowCanvas;
export import :NodeCanvas;
export import :NodeController;
export import :NodeLimitWarning;
export import :NodeMenu;
export import :NodePropertyEditors;
export import :NotePreviewGestures;
export import :OrnamentApplier;
export import :OrnamentBuildPanel;
export import :OrnamentCanvas;
export import :OrnamentFigureController;
export import :OrnamentLibrarySection;
export import :OrnamentMarkView;
export import :OrnamentMarks;
export import :OrnamentPane;
export import :OrnamentSelectionPanel;
export import :OrnamentSymbolEditor;
export import :OrnamentTile;
export import :OrnamentToolBar;
export import :OrnamentWindow;
export import :PaintSettingsPane;
export import :PaintToolSettings;
export import :PatchControls;
export import :PluginEditor;
export import :ProjectTerminalPane;
export import :RootNode;
export import :RootRectangle;
export import :RuleReorderGestures;
export import :RuleTabBar;
export import :RuleTreePanel;
export import :RuleTreeView;
export import :RulesBottomPanel;
export import :RulesDebugSession;
export import :ScriptConsolePane;
export import :SelectionGestures;
export import :Titlebar;
export import :TransportControls;
export import :TraversalFlagFormat;
export import :TraversalMenu;
export import :TraversalRulesWindow;
export import :ValueField;
export import :ValueFieldRenderer;
