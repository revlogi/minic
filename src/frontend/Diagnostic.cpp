#include "minic/frontend/Diagnostic.hpp"

#include <algorithm>
#include <cwchar>

namespace minic {
namespace {
// Mirror tabs so the terminal uses the same tab stops on both lines. Byte offsets
// alone would misalign the caret after wide characters in paths or comments.
std::string padding(std::string_view text) {
    std::string result;
    std::mbstate_t state{};
    while (!text.empty()) {
        wchar_t ch;
        auto n = std::mbrtowc(&ch, text.data(), text.size(), &state);
        if (n == 0 || n > text.size()) {
            state = {};
            result += ' ';
            text.remove_prefix(1);
            continue;
        }
        if (ch == L'\t')
            result += '\t';
        else
            result.append(std::max(0, ::wcwidth(ch)), ' ');
        text.remove_prefix(n);
    }
    return result;
}
}  // namespace

std::string formatDiagnostic(std::string_view path, std::string_view source, SourceLocation loc,
                             std::string_view message) {
    auto pos = std::min(loc.offset, source.size());
    auto start = pos;
    while (start && source[start - 1] != '\n' && source[start - 1] != '\r') --start;
    auto end = source.find_first_of("\r\n", pos);
    std::string line = std::string(path) + ":" + std::to_string(loc.line) + ": ";
    auto caret = line.size() + pos - start;
    line += source.substr(start, end - start);
    for (char& ch : line) {
        if (static_cast<unsigned char>(ch) < 32 && ch != '\t') ch = '?';
    }
    return line + '\n' + padding(std::string_view(line).substr(0, caret)) + "^ " +
           std::string(message) + '\n';
}
}  // namespace minic
