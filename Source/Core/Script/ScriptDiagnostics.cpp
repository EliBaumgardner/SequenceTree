module SequenceTree.Core;

import :ScriptDiagnostics;

static constexpr unsigned char continuationMask = 0xC0;
static constexpr unsigned char continuationMark = 0x80;

static std::string_view lineAt(std::string_view source, unsigned int lineIndex)
{
    std::size_t lineStart = 0;

    for (unsigned int line = 0; line < lineIndex; ++line) {
        const std::size_t lineBreak = source.find('\n', lineStart);

        if (lineBreak == std::string_view::npos) {
            return {};
        }

        lineStart = lineBreak + 1;
    }

    const std::size_t lineEnd = std::min(source.find('\n', lineStart), source.size());

    return source.substr(lineStart, lineEnd - lineStart);
}

static int charactersBefore(std::string_view lineText, unsigned int byteColumn)
{
    const std::size_t      prefixLength = std::min<std::size_t>(byteColumn, lineText.size());
    const std::string_view prefix       = lineText.substr(0, prefixLength);

    const auto startsCharacter = [](char byte) { return (static_cast<unsigned char>(byte) & continuationMask) != continuationMark; };

    const std::size_t characters = static_cast<std::size_t>(std::ranges::count_if(prefix, startsCharacter));

    return static_cast<int>(characters + (byteColumn - prefixLength));
}

ScriptDiagnostic diagnosticAt(std::string_view source, const Luau::Location& location, const std::string& message, ScriptDiagnostic::Severity severity)
{
    const std::string_view lineText = lineAt(source, location.begin.line);

    const int line        = static_cast<int>(location.begin.line) + 1;
    const int startColumn = charactersBefore(lineText, location.begin.column);
    const int width       = charactersBefore(lineText, location.end.column) - startColumn;

    ScriptDiagnostic diagnostic { message, line, startColumn + 1, 1, severity };

    if (location.end.line == location.begin.line && width > 0) {
        diagnostic.length = width;
    }

    return diagnostic;
}

ScriptDiagnostic runtimeDiagnostic(std::string_view message)
{
    const std::size_t lineStart = ruleChunkName.size() + 1;

    ScriptDiagnostic diagnostic { std::string(message), 1, 1, 1 };

    if (! message.starts_with(ruleChunkName) || message.size() <= lineStart || message[ruleChunkName.size()] != ':') {
        return diagnostic;
    }

    const char* const digits     = message.data() + lineStart;
    const char* const messageEnd = message.data() + message.size();

    const auto [lineEnd, error] = std::from_chars(digits, messageEnd, diagnostic.line);

    if (error == std::errc() && lineEnd < messageEnd && *lineEnd == ':') {
        const std::string_view text(lineEnd + 1, messageEnd);

        const std::size_t firstCharacter = text.find_first_not_of(" \t\r\n");

        if (firstCharacter != std::string_view::npos) {
            diagnostic.message = std::string(text.substr(firstCharacter));
        }
    }

    return diagnostic;
}
