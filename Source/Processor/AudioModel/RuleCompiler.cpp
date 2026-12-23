module SequenceTree.Processor;

RuleCompiler::~RuleCompiler()
{
    if (compilerThread != nullptr) {
        compilerThread->removeAllJobs(true, -1);
    }
}

std::shared_ptr<RuleCompiler::Compilation> RuleCompiler::request(int ruleId, const juce::String& source)
{
    constexpr int threadCount = 1;

    constexpr std::size_t stackBytes = 8u << 20;

    auto compilation = recentCompilation.lock();

    if (compilation != nullptr && compilation->ruleId == ruleId && compilation->source == source) {
        return compilation;
    }

    if (compilerThread == nullptr) {
        const auto options = juce::ThreadPoolOptions().withNumberOfThreads(threadCount).withThreadStackSizeBytes(stackBytes);

        compilerThread = std::make_unique<juce::ThreadPool>(options);
    }

    compilation         = std::make_shared<Compilation>();
    compilation->ruleId = ruleId;
    compilation->source = source;

    recentCompilation = compilation;

    compilerThread->addJob([ticket = recentCompilation] {
        const auto job = ticket.lock();

        if (job == nullptr) {
            return;
        }

        try {
            job->result = compileTraversalScript(job->source.toStdString());
        }
        catch (const std::exception& error) {
            job->result.diagnostics.push_back({ error.what() });
        }

        job->ready.store(true, std::memory_order_release);
    });

    return compilation;
}
