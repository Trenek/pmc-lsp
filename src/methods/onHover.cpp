#include "LibLsp/lsp/offset_encoding.h"
#include "LibLsp/lsp/textDocument/hover.h"
#include "LibLsp/lsp/utils.h"

#include <cctype>
#include <mutex>
#include <string>

typedef std::unordered_map<std::string, std::string> Map;

static const std::unordered_map<std::string, std::string> kDefinitions = {
    {"load", "AC ← OR"},
    {"store", "MEM[OR] ← AC"},
    {"jump", "PC ← OR"},
    {"jneg", "AC < 0 ⇒ PC ← OR"},
    {"jzero", "AC = 0 ⇒ PC ← OR"},
    {"add", "AC ← AC + OR"},
    {"sub", "AC ← AC − OR"},
    {"mult", "AC ← AC · OR"},
    {"div", "AC ← AC / OR"},
    {"and", "AC ← AC ∧ OR"},
    {"or", "AC ← AC ∨ OR"},
    {"not", "AC ← ¬OR"},
    {"cmp", "AC ← (AC = OR) ? −1 : 0"},
    {"shz", "AC ← AC · 2^OR  (shift, zeros in)"},
    {"shc", "AC ← AC rotated by OR bits"},
    {"stop", "halt"},

    {"C", "OR ← IR.arg"},
    {"D", "OR ← MEM[IR.arg]"},
    {"I", "OR ← MEM[MEM[IR.arg]]"},
    {"N", "OR ← MEM[AC + IR.arg]"},
};

std::optional<std::string> findText(td_hover::request const &req, std::mutex *mutex, Map *documents) {
    std::lock_guard<std::mutex> lock(*mutex);
    std::optional<std::string> result = std::nullopt;

    const auto it = documents->find(req.params.textDocument.uri.raw_uri_);

    if (it != documents->end()) {
        result = it->second;
    }

    return result;
}

bool isCode(std::string text, const int lineStart, const int cursor) {
    return cursor < text.find(';', lineStart);
}

int getFirstWordCharacter(std::string text, const int lineStart, const int cursor) {
    int result = cursor;

    while (result > lineStart && std::isalpha(text[result - 1])) {
        result -= 1;
    }

    return result;
}

int getLastWordCharacter(std::string text, const int lineStart, const int cursor) {
    int result = cursor;

    while (result < text.size() && std::isalpha(text[result])) {
        result += 1;
    }

    return result;
}

td_hover::response onHover(td_hover::request const& req, std::mutex *mutex, Map *documents) {
    td_hover::response rsp; {
        rsp.id = req.id;
        rsp.result.contents.first.emplace();
    };

    if (std::optional text = findText(req, mutex, documents); text != std::nullopt) {
        const int cursor = lsp::GetOffsetForPosition(req.params.position, text.value());
        const int lastEnter = text.value().rfind('\n', std::max(cursor - 1, 0));
        const int lineStart = lastEnter == std::string::npos || cursor == 0 ? 0 : lastEnter + 1;

        if (isCode(text.value(), lineStart, cursor)) {
            const int firstWordCharacter = getFirstWordCharacter(text.value(), lineStart, cursor);
            const int lastWordCharacter = getLastWordCharacter(text.value(), lineStart, cursor);

            const auto definition = kDefinitions.find(text.value().substr(firstWordCharacter, lastWordCharacter - firstWordCharacter));

            if (definition != kDefinitions.end()) {
                rsp.result.contents.first.reset();
                rsp.result.contents.second = MarkupContent{"markdown", "`" + definition->second + "`"};
                rsp.result.range = lsRange(
                    lsp::GetPositionForOffsetWithEncoding(firstWordCharacter, text.value(), lsp::OffsetEncoding::Utf16),
                    lsp::GetPositionForOffsetWithEncoding(lastWordCharacter, text.value(), lsp::OffsetEncoding::Utf16)
                );
            }
        }
    }

    return rsp;
}
