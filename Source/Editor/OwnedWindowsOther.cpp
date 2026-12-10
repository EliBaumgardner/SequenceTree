#include "OwnedWindows.h"

#if ! JUCE_MAC

void OwnedWindows::keepInFront(juce::Component&, juce::Component&)
{
}

void OwnedWindows::release(juce::Component&)
{
}

#endif
