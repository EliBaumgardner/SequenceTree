export module SequenceTree.ProcessorTestSupport;

/*
    SequenceTree.ProcessorTestSupport is the setup the processor and editor tests share: a
    processor played block by block (ProcessorHarness), graphs built into a GraphState
    (GraphBuilders), ornament figures (OrnamentFigures) and a folder removed after the test
    (TemporaryFolder).
*/

export import :GraphBuilders;
export import :OrnamentFigures;
export import :ProcessorHarness;
export import :TemporaryFolder;
