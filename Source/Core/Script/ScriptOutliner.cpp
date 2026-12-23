module SequenceTree.Core;

import :ScriptOutliner;

static void appendVariables(ScriptOutline& outline, const Luau::AstExprFunction& function, ScriptOutlineEntry::Kind kind)
{
    const char* detail = "self";

    if (function.args.size == 0) {
        return;
    }

    if (kind == ScriptOutlineEntry::Kind::Global) {
        detail = "shared";
    }

    const Luau::AstLocal* const table = function.args.data[0];

    for (Luau::AstStat* const statement : function.body->body) {
        const Luau::AstStatAssign* const assignment = statement->as<Luau::AstStatAssign>();

        if (assignment == nullptr) {
            continue;
        }

        for (Luau::AstExpr* const target : assignment->vars) {
            const Luau::AstExprIndexName* const field = target->as<Luau::AstExprIndexName>();

            if (field == nullptr || field->expr->as<Luau::AstExprLocal>() == nullptr || field->expr->as<Luau::AstExprLocal>()->local != table) {
                continue;
            }

            const int line = static_cast<int>(statement->location.begin.line) + 1;

            outline.entries.push_back({ kind, field->index.value, detail, line });
        }
    }
}

static void appendFunction(ScriptOutline& outline, const Luau::AstStatFunction& statement)
{
    const Luau::AstExprIndexName* const name     = statement.name->as<Luau::AstExprIndexName>();
    const Luau::AstExprFunction&        function = *statement.func;

    const int line = static_cast<int>(statement.location.begin.line) + 1;

    std::string parameters;

    if (name == nullptr) {
        return;
    }

    const std::string_view functionName = name->index.value;

    for (std::size_t index = 1; index < function.args.size; ++index) {
        if (! parameters.empty()) {
            parameters += ", ";
        }

        parameters += function.args.data[index]->name.value;
    }

    outline.entries.push_back({ ScriptOutlineEntry::Kind::Function, std::string(functionName) + "(" + parameters + ")", "function", line });

    if (functionName == "init") {
        appendVariables(outline, function, ScriptOutlineEntry::Kind::Member);
    }

    if (functionName == "initShared") {
        appendVariables(outline, function, ScriptOutlineEntry::Kind::Global);
    }
}

ScriptOutline outlineScript(const Luau::AstStatBlock& root)
{
    ScriptOutline outline;

    for (Luau::AstStat* const statement : root.body) {
        const Luau::AstStatLocal*    const local    = statement->as<Luau::AstStatLocal>();
        const Luau::AstStatFunction* const function = statement->as<Luau::AstStatFunction>();

        const bool declaresTable = local != nullptr && local->vars.size == 1 && local->values.size == 1 && local->values.data[0]->is<Luau::AstExprTable>();

        if (declaresTable && outline.className.empty()) {
            outline.className = local->vars.data[0]->name.value;
        }

        if (function != nullptr) {
            appendFunction(outline, *function);
        }
    }

    std::ranges::stable_sort(outline.entries, {}, &ScriptOutlineEntry::line);

    return outline;
}
