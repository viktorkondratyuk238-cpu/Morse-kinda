#include "morse_tree.hpp"

namespace morseish {
namespace {

// Indexed by heap node 0..31. 0 = no letter.
constexpr char kLetters[32] = {
    0, 0,
    'E', 'T',
    'I', 'A', 'N', 'M',
    'S', 'U', 'R', 'W', 'D', 'K', 'G', 'O',
    'H', 'V', 'F', 0, 'L', 0, 'P', 'J', 'B', 'X', 'C', 'Y', 'Z', 'Q', 0, 0,
};

}  // namespace

char MorseTree::letterAt(uint8_t node) {
    return valid(node) ? kLetters[node] : 0;
}

uint8_t MorseTree::child(uint8_t node, bool dash) {
    if (!valid(node) || isLeaf(node)) return 0;
    return static_cast<uint8_t>(node * 2 + (dash ? 1 : 0));
}

uint8_t MorseTree::parent(uint8_t node) {
    if (!valid(node) || node <= ROOT) return 0;
    return static_cast<uint8_t>(node / 2);
}

uint8_t MorseTree::depth(uint8_t node) {
    uint8_t d = 0;
    while (node > 1) {
        node = static_cast<uint8_t>(node >> 1);
        ++d;
    }
    return d;
}

uint8_t MorseTree::column(uint8_t node) {
    return static_cast<uint8_t>(node - levelFirst(depth(node)));
}

uint8_t MorseTree::levelWidth(uint8_t d) {
    return d > MAX_DEPTH ? 0 : static_cast<uint8_t>(1u << d);
}

}  // namespace morseish
