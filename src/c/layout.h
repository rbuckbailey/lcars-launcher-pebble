#pragma once

#include <pebble.h>
#include "model.h"

typedef enum {
  HIT_NONE = 0,
  HIT_SLOT = 1,
  HIT_SUB_ITEM = 2,
  HIT_DISMISS_SUBMENU = 3,
  HIT_BACK_SHIFT_TOGGLE = 4,
} HitKind;

typedef struct {
  HitKind kind;
  SlotId slot;
  uint8_t sub_idx;
} HitResult;

typedef struct {
  LaunchProfile profile;
  int8_t open_submenu_slot;       // -1 if no submenu is open, else SlotId (0..9)
  int32_t submenu_progress;       // 0 .. ANIMATION_NORMALIZED_MAX
  int8_t flash_slot;              // -1 if none, else SlotId being highlighted on trigger
  int8_t flash_sub_idx;           // -1 if direct slot, else 0..2
  int16_t idle_progress_pct;      // -1 if timer inactive, else 0..100 remaining
  bool offline_hint;              // true briefly if Bluetooth disconnected on launch attempt
  bool back_shift_active;         // true while physical BACK is held or B+ shift toggle is active
} LayoutState;

typedef struct {
  GFont font_sm;
  GFont font_md;
  GFont font_lg;
} LayoutFonts;

void layout_draw(GContext *ctx, GRect bounds, const LayoutState *state, const LayoutFonts *fonts);
HitResult layout_hit_test(GRect bounds, const LayoutState *state, GPoint pt);

// Shared helper to map PaletteColorId to platform-appropriate GColor (TNG vs DS9 vs B&W)
GColor layout_palette_color(PaletteColorId id, bool ds9_style);
GColor layout_ink_for_fill(GColor fill);
