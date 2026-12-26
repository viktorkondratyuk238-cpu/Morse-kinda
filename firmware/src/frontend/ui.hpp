#pragma once
#include <cstdint>

#include "backend/app.hpp"
#include "canvas.hpp"

namespace morseish {

// 5x7 font on the 64x48 panel: 6 px advance, 8 px line pitch.
constexpr TextLayout kUiLayout = {10, 6};

// Clears the canvas and draws the screen for the current application state.
void renderUi(Canvas& canvas, const ViewState& view, TextLayout layout = kUiLayout);

// Tree screen: full static A-Z Morse tree, current node highlighted, unread
// message icon in the bottom-right corner.
void renderTreeScreen(Canvas& canvas, const ViewState& view);

// Read view: word-wrapped received message, scrollable a line at a time.
void renderMessageScreen(Canvas& canvas, const ViewState& view, TextLayout layout = kUiLayout);

// Cheap change detector so the frontend only flushes the display when the
// rendered state actually changed.
uint32_t viewHash(const ViewState& view);

}  // namespace morseish
