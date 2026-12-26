#include "wrap.hpp"

namespace morseish {

std::vector<std::string> wrapText(const std::string& text, size_t cols) {
    std::vector<std::string> lines;
    if (cols == 0) return lines;

    std::string line;
    size_t i = 0;
    while (i < text.size()) {
        while (i < text.size() && text[i] == ' ') ++i;
        if (i >= text.size()) break;
        const size_t start = i;
        while (i < text.size() && text[i] != ' ') ++i;
        std::string word = text.substr(start, i - start);

        while (word.size() > cols) {
            if (!line.empty()) {
                lines.push_back(line);
                line.clear();
            }
            lines.push_back(word.substr(0, cols));
            word.erase(0, cols);
        }
        if (word.empty()) continue;

        if (line.empty()) {
            line = word;
        } else if (line.size() + 1 + word.size() <= cols) {
            line += ' ';
            line += word;
        } else {
            lines.push_back(line);
            line = word;
        }
    }
    if (!line.empty() || lines.empty()) lines.push_back(line);
    return lines;
}

}  // namespace morseish
