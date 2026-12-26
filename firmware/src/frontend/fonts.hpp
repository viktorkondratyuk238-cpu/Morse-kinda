#pragma once
#include <cstdint>

namespace morseish {

// Two tiny bitmap fonts, uppercase A-Z only ('#' = pixel on, '.' = off):
//  - 5x7: message / read view (10 columns x 6 rows on the 64x48 panel).
//  - 3x5: full Morse tree on the tree screen (16 leaf slots across 64 px).
class Fonts {
public:
    static constexpr int kWidth5x7 = 5;
    static constexpr int kHeight5x7 = 7;
    static constexpr int kWidth3x5 = 3;
    static constexpr int kHeight3x5 = 5;

    // Row-major glyph rows (7 rows of 5 chars / 5 rows of 3 chars).
    // Returns nullptr if `c` is not an uppercase letter A-Z.
    static const char* const* glyph5x7(char c);
    static const char* const* glyph3x5(char c);
};

}  // namespace morseish
