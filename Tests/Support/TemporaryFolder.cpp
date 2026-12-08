#include "Support/TemporaryFolder.h"

TemporaryFolder::~TemporaryFolder()
{
    folder.deleteRecursively();
}
