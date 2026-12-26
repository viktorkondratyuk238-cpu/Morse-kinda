#pragma once
#include <cstdint>

namespace morseish {

// International Morse binary tree for letters A-Z, depth 0..4.
//
// Heap indexing: root = 1, dot child = 2*i, dash child = 2*i + 1.
// Depth 0: root (no letter)
// Depth 1: E T
// Depth 2: I A N M
// Depth 3: S U R W D K G O
// Depth 4: H V F - L - P J B X C Y Z Q - -   (16 leaf slots, 12 letters,
//          slots 19 (..--), 21 (.-.-), 30 (---.) and 31 (----) are empty)
//
// That is all 26 letters: 2 + 4 + 8 + 12 = 26.
class MorseTree {
public:
    static constexpr uint8_t ROOT = 1;
    static constexpr uint8_t MAX_INDEX = 31;
    static constexpr uint8_t MAX_DEPTH = 4;
    static constexpr uint8_t LEAF_FIRST = 16;  // first node with no children

    static bool valid(uint8_t node) { return node >= ROOT && node <= MAX_INDEX; }
    static bool isLeaf(uint8_t node) { return node >= LEAF_FIRST && node <= MAX_INDEX; }

    // Letter at `node`, or 0 if the node holds no letter.
    static char letterAt(uint8_t node);

    // Child reached by dot (dash=false) or dash (dash=true); 0 if none.
    static uint8_t child(uint8_t node, bool dash);

    // Parent node; 0 for the root.
    static uint8_t parent(uint8_t node);

    // Depth of the node (root = 0).
    static uint8_t depth(uint8_t node);

    // 0-based position of the node within its depth level, left to right.
    static uint8_t column(uint8_t node);

    // Number of nodes at depth d: 1, 2, 4, 8, 16.
    static uint8_t levelWidth(uint8_t d);

    // First node index at depth d: 1, 2, 4, 8, 16.
    static uint8_t levelFirst(uint8_t d) { return static_cast<uint8_t>(1u << d); }
};

}  // namespace morseish
