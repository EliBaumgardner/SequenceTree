export module SequenceTree.Editor;

/*
    SequenceTree.Editor is the plugin window. SequenceTreeAudioProcessorEditor owns the canvas
    (NodeCanvas, with NodeController routing its mouse events to the gesture classes), the bars,
    the menus and the panes for each system the user edits: nodes, arrows, traversals,
    encapsulation, paint, ornaments and rules. It imports SequenceTree.Processor and
    SequenceTree.Core and exports only what the plugin module and the tests name.
*/

export import :Exports;
