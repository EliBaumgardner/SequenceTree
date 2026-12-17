module SequenceTree.ProcessorTestSupport;

import SequenceTree.Libraries;

TemporaryFolder::~TemporaryFolder()
{
    folder.deleteRecursively();
}
