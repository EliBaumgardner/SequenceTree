module;

#include "Libraries/JuceMacros.h"

#include <algorithm>
#include <atomic>
#include <memory>
#include <vector>

#if ! JUCE_WINDOWS
 #include <unistd.h>
#endif

module SequenceTree.Processor;

import SequenceTree.Libraries;

#if JUCE_DEBUG && ! JUCE_WINDOWS
static constexpr bool portListensInThisBuild = true;
#else
static constexpr bool portListensInThisBuild = false;
#endif

#if JUCE_WINDOWS
static const int thisProcessId = 0;
#else
static const int thisProcessId = static_cast<int>(getpid());
#endif

std::atomic<int> HostTestPort::instancesStarted { 0 };

HostTestPort::HostTestPort(juce::AudioProcessor& processor, const Readings& readings, const std::atomic<bool>& hostPlaying)
    : processor  (processor),
      readings   (readings),
      hostPlaying(hostPlaying)
{
    const juce::PluginHostType host;

    const bool knownHost = host.type != juce::PluginHostType::UnknownHost;

    if (! portListensInThisBuild || ! knownHost) {
        return;
    }

    if (! beginWaitingForSocket(anyFreePort, loopbackAddress)) {
        return;
    }

    writePortFile();
}

HostTestPort::~HostTestPort()
{
    stop();

    const juce::ScopedLock lock(connectionsLock);

    connections.clear();

    portFile.deleteFile();
}

juce::var HostTestPort::answer(const juce::var& request)
{
    const juce::String name = request.getProperty("command", juce::var()).toString();

    Command command = Command::Unknown;

    if (name == "status") {
        command = Command::Status;
    }
    else if (name == "getState") {
        command = Command::GetState;
    }
    else if (name == "setState") {
        command = Command::SetState;
    }

    switch (command) {
        case Command::Status:   return status();
        case Command::GetState: return savedState();
        case Command::SetState: return loadState(request);
        case Command::Unknown:  break;
    }

    return refusal("unknown command '" + name + "'");
}

juce::InterprocessConnection* HostTestPort::createConnectionObject()
{
    const juce::ScopedLock lock(connectionsLock);

    std::erase_if(connections, [](const std::unique_ptr<Connection>& connection) { return ! connection->isConnected(); });

    connections.push_back(std::make_unique<Connection>(*this));

    return connections.back().get();
}

juce::var HostTestPort::status()
{
    const juce::PluginHostType host;

    const juce::String hostName    = host.getHostDescription();
    const juce::String wrapperName = juce::AudioProcessor::getWrapperTypeDescription(processor.wrapperType);

    const juce::int64 blocks = readings.blocksProcessed.load();

    auto reply = std::make_unique<juce::DynamicObject>();

    reply->setProperty("ok",            true);
    reply->setProperty("plugin",        processor.getName());
    reply->setProperty("host",          hostName);
    reply->setProperty("wrapper",       wrapperName);
    reply->setProperty("sampleRate",    readings.sampleRate.load());
    reply->setProperty("blockSize",     readings.preparedBlockSize.load());
    reply->setProperty("lastBlockSize", readings.lastBlockSize.load());
    reply->setProperty("blocks",        blocks);
    reply->setProperty("playing",       hostPlaying.load());
    reply->setProperty("bpm",           readings.hostBpm.load());

    return juce::var(reply.release());
}

juce::var HostTestPort::savedState()
{
    juce::MemoryBlock state;

    auto reply = std::make_unique<juce::DynamicObject>();

    processor.getStateInformation(state);

    const juce::String encoded = juce::Base64::toBase64(state.getData(), state.getSize());

    reply->setProperty("ok",    true);
    reply->setProperty("state", encoded);

    return juce::var(reply.release());
}

juce::var HostTestPort::loadState(const juce::var& request)
{
    const juce::String encoded = request.getProperty("state", juce::var()).toString();

    juce::MemoryOutputStream decoded;

    if (encoded.isEmpty() || ! juce::Base64::convertFromBase64(decoded, encoded)) {
        return refusal("setState needs the state as base64 text");
    }

    const int stateSize = static_cast<int>(decoded.getDataSize());

    processor.setStateInformation(decoded.getData(), stateSize);

    return status();
}

void HostTestPort::writePortFile()
{
    const int instance = instancesStarted.fetch_add(1) + 1;
    const int port     = getBoundPort();

    const juce::String pluginName = processor.getName();
    const juce::String fileName   = pluginName + "-" + juce::String(thisProcessId) + "-" + juce::String(instance) + ".json";

    const juce::File folder = portsFolder();

    auto contents = std::make_unique<juce::DynamicObject>();

    contents->setProperty("plugin", pluginName);
    contents->setProperty("pid",    thisProcessId);
    contents->setProperty("port",   port);

    const juce::var contentsValue(contents.release());

    const juce::String contentsText = juce::JSON::toString(contentsValue, true);

    folder.createDirectory();

    portFile = folder.getChildFile(fileName);

    portFile.replaceWithText(contentsText);
}

juce::var HostTestPort::refusal(const juce::String& reason)
{
    auto reply = std::make_unique<juce::DynamicObject>();

    reply->setProperty("ok",    false);
    reply->setProperty("error", reason);

    return juce::var(reply.release());
}

juce::File HostTestPort::portsFolder()
{
    const juce::String juceLoaderState = juce::SystemStats::getEnvironmentVariable("JUCELOADER_STATE_HOME", {});
    const juce::String sharedState     = juce::SystemStats::getEnvironmentVariable("XDG_STATE_HOME", {});

    const juce::File home = juce::File::getSpecialLocation(juce::File::userHomeDirectory);

    if (juceLoaderState.isNotEmpty()) {
        return juce::File(juceLoaderState).getChildFile("ports");
    }

    if (sharedState.isNotEmpty()) {
        return juce::File(sharedState).getChildFile("juceloader/ports");
    }

    return home.getChildFile(".local/state/juceloader/ports");
}

HostTestPort::Connection::Connection(HostTestPort& owner)
    : owner(owner)
{
}

HostTestPort::Connection::~Connection()
{
    disconnect();
}

void HostTestPort::Connection::connectionMade()
{
}

void HostTestPort::Connection::connectionLost()
{
}

void HostTestPort::Connection::messageReceived(const juce::MemoryBlock& message)
{
    const juce::var request = juce::JSON::parse(message.toString());
    const juce::var reply   = owner.answer(request);

    const juce::String replyText = juce::JSON::toString(reply, true);

    const juce::MemoryBlock replyData(replyText.toRawUTF8(), replyText.getNumBytesAsUTF8());

    sendMessage(replyData);
}
