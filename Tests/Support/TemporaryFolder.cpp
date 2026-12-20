module SequenceTree.ProcessorTestSupport;

import "Libraries/JuceProcessor.h";

TemporaryFolder::~TemporaryFolder()
{
    folder.deleteRecursively();
}
