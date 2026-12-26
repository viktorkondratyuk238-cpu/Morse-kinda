#pragma once
#include <string>
#include <vector>

namespace morseish {

// Greedy word wrap at `cols` characters per line. Breaks at spaces; words
// longer than `cols` are hard-split. Leading/trailing spaces are dropped.
// An empty text yields one empty line.
std::vector<std::string> wrapText(const std::string& text, size_t cols);

}  // namespace morseish
