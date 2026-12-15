#include <catch2/catch_session.hpp>

#include "Processor/Document/PluginDocument.h"
#include "Support/TemporaryFolder.h"

#include <juce_gui_basics/juce_gui_basics.h>

int main(int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;

    TemporaryFolder storage;

    PluginDocument::musicFolder        = storage.folder.getChildFile("Music");
    PluginDocument::applicationSupport = storage.folder.getChildFile("Application Support");

    return Catch::Session().run(argc, argv);
}
