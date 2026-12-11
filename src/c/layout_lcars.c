#include "layout.h"
#include "icons.h"

#if defined(PBL_RECT)

typedef struct {
  int top_h;
  int bot_h;
  int spine_w;
  int elbow_r;
  int pad;
  int gap;
  bool any_chord_visible;
  bool back_chords_enabled;
  bool any_back_chord_visible;
  bool back_shift_active;
  int trunk_near_x;
  int trunk_far_x;
  GRect back_shift_btn;
  GRect slot_rects[NUM_SLOTS];
  GRect submenu_pill_full;
} LcarsGeom;

static bool chord_is_visible(LaunchProfile profile, SlotId sid) {
  const LauncherSlot *sl = model_get_slot(profile, sid);
  if (sl && sl->kind != SLOT_KIND_NONE) return true;
  return model_get()->globals.show_unassigned_chords != 0;
}

static bool back_chord_is_visible(LaunchProfile profile, SlotId sid) {
  if (!model_back_chords_enabled()) return false;
  return chord_is_visible(profile, sid);
}

static void compute_geom(GRect b, const LayoutState *state, LcarsGeom *g) {
  LaunchProfile profile = state->profile;
  bool small = (b.size.w <= 150);
  g->top_h = small ? 18 : 24;
  g->bot_h = small ? 14 : 18;
  g->spine_w = small ? 24 : 36;
  g->elbow_r = small ? 9 : 13;
  g->pad = small ? 3 : 5;
  g->gap = small ? 4 : 6;

  g->back_chords_enabled = model_back_chords_enabled();
  g->back_shift_active = g->back_chords_enabled && state->back_shift_active &&
                         (state->open_submenu_slot < 0);

  for (int i = 0; i < NUM_SLOTS; i++) {
    g->slot_rects[i] = GRectZero;
  }

  bool vis_ud = !g->back_shift_active && chord_is_visible(profile, SLOT_COMBO_UP_DOWN);
  bool vis_us = !g->back_shift_active && chord_is_visible(profile, SLOT_COMBO_UP_SELECT);
  bool vis_sd = !g->back_shift_active && chord_is_visible(profile, SLOT_COMBO_SELECT_DOWN);
  g->any_chord_visible = vis_ud || vis_us || vis_sd;

  bool vis_bu = back_chord_is_visible(profile, SLOT_COMBO_BACK_UP);
  bool vis_bs = back_chord_is_visible(profile, SLOT_COMBO_BACK_SELECT);
  bool vis_bd = back_chord_is_visible(profile, SLOT_COMBO_BACK_DOWN);
  g->any_back_chord_visible = vis_bu || vis_bs || vis_bd;

  g->back_shift_btn = g->back_chords_enabled
    ? GRect(0, 0, g->spine_w + g->elbow_r - 2, g->top_h)
    : GRectZero;

  int content_y = g->top_h + g->gap;
  int content_h = b.size.h - g->top_h - g->bot_h - g->gap * 2;
  int row_h = (content_h - g->gap * 2) / 3;

  // SLOT_BACK sits centered on the left LCARS spine
  int back_h = (g->back_chords_enabled && (vis_bu || vis_bd)) ? row_h : (row_h + (small ? 6 : 12));
  int back_y = content_y + (content_h - back_h) / 2;
  g->slot_rects[SLOT_BACK] = GRect(2, back_y, g->spine_w - 4, back_h);

  // Resting BACK chord micro-tiles in left LCARS spine & bottom elbow
  if (g->back_chords_enabled && !g->back_shift_active) {
    int seg_top_y = g->top_h + g->elbow_r + 2;
    int top_avail = back_y - 3 - seg_top_y;
    if (vis_bu && top_avail >= 16) {
      g->slot_rects[SLOT_COMBO_BACK_UP] = GRect(2, seg_top_y, g->spine_w - 4, top_avail);
    }
    int seg_bot_y = back_y + back_h + 3;
    int bot_elbow_y = b.size.h - g->bot_h - g->elbow_r;
    int bot_avail = bot_elbow_y - seg_bot_y;
    if (vis_bd && bot_avail >= 16) {
      g->slot_rects[SLOT_COMBO_BACK_DOWN] = GRect(2, seg_bot_y, g->spine_w - 4, bot_avail);
    }
    if (vis_bs) {
      g->slot_rects[SLOT_COMBO_BACK_SELECT] = GRect(2, b.size.h - g->bot_h,
                                                    g->spine_w + g->elbow_r - 4, g->bot_h - 1);
    }
  }

  int right_x;
  int right_w;
  if (g->back_shift_active) {
    // Full-width BACK+KEY shift pills with dedicated conduit trunk from BACK spine
    int conduit_w = small ? 10 : 14;
    g->trunk_near_x = g->spine_w + conduit_w / 2;
    g->trunk_far_x = 0;
    right_x = g->spine_w + conduit_w;
    right_w = b.size.w - right_x - g->pad;

    for (int i = 0; i < 3; i++) {
      SlotId bsid = (SlotId)(SLOT_COMBO_BACK_UP + i);
      int y = content_y + i * (row_h + g->gap);
      const LauncherSlot *sl = model_get_slot(profile, bsid);
      if (sl && sl->kind == SLOT_KIND_SUBMENU) {
        int diam = row_h;
        if (diam > right_w) diam = right_w;
        g->slot_rects[bsid] = GRect(b.size.w - g->pad - diam, y + (row_h - diam) / 2, diam, diam);
      } else {
        g->slot_rects[bsid] = GRect(right_x, y, right_w, row_h);
      }
    }
  } else {
    if (g->any_chord_visible) {
      int chord_x = g->spine_w + (small ? 3 : 4);
      int chord_w = small ? 38 : 56;
      int gutter_w = small ? 11 : 15;
      g->trunk_far_x = chord_x + chord_w + (small ? 4 : 5);
      g->trunk_near_x = chord_x + chord_w + (small ? 8 : 10);
      right_x = chord_x + chord_w + gutter_w;
      right_w = b.size.w - right_x - g->pad;

      int chord_h = small ? 26 : 34;
      int cy_up = content_y + row_h / 2;
      int cy_sel = content_y + row_h + g->gap + row_h / 2;
      int cy_dn = content_y + 2 * (row_h + g->gap) + row_h / 2;

      int cy_us = (cy_up + cy_sel) / 2 - (vis_ud ? (small ? 5 : 8) : 0);
      int cy_ud = cy_sel;
      int cy_sd = (cy_sel + cy_dn) / 2 + (vis_ud ? (small ? 5 : 8) : 0);

      // Clamp inside vertical content band
      if (cy_us - chord_h / 2 < content_y) cy_us = content_y + chord_h / 2;
      if (cy_sd + chord_h / 2 > content_y + content_h) {
        cy_sd = content_y + content_h - chord_h / 2;
      }

      g->slot_rects[SLOT_COMBO_UP_SELECT] = vis_us
        ? GRect(chord_x, cy_us - chord_h / 2, chord_w, chord_h) : GRectZero;
      g->slot_rects[SLOT_COMBO_UP_DOWN] = vis_ud
        ? GRect(chord_x, cy_ud - chord_h / 2, chord_w, chord_h) : GRectZero;
      g->slot_rects[SLOT_COMBO_SELECT_DOWN] = vis_sd
        ? GRect(chord_x, cy_sd - chord_h / 2, chord_w, chord_h) : GRectZero;
    } else {
      right_x = g->spine_w + g->pad;
      right_w = b.size.w - right_x - g->pad;
      g->trunk_far_x = 0;
      g->trunk_near_x = 0;
    }

    // 3 primary right-edge slots aligned with UP / SELECT / DOWN
    for (int i = 0; i < 3; i++) {
      int y = content_y + i * (row_h + g->gap);
      const LauncherSlot *sl = model_get_slot(profile, (SlotId)(SLOT_UP + i));
      if (sl && sl->kind == SLOT_KIND_SUBMENU) {
        int diam = row_h;
        if (diam > right_w) diam = right_w;
        g->slot_rects[SLOT_UP + i] = GRect(b.size.w - g->pad - diam, y + (row_h - diam) / 2, diam, diam);
      } else {
        g->slot_rects[SLOT_UP + i] = GRect(right_x, y, right_w, row_h);
      }
    }
  }

  // Full horizontal pill rect used when a submenu slides open
  int pill_h = small ? 56 : 74;
  g->submenu_pill_full = GRect(g->pad, (b.size.h - pill_h) / 2, b.size.w - g->pad * 2, pill_h);
}

static GRect lerp_rect(GRect a, GRect b, int32_t progress) {
  int32_t p = progress;
  if (p < 0) p = 0;
  if (p > ANIMATION_NORMALIZED_MAX) p = ANIMATION_NORMALIZED_MAX;
  return GRect(
    a.origin.x + ((b.origin.x - a.origin.x) * p) / ANIMATION_NORMALIZED_MAX,
    a.origin.y + ((b.origin.y - a.origin.y) * p) / ANIMATION_NORMALIZED_MAX,
    a.size.w + ((b.size.w - a.size.w) * p) / ANIMATION_NORMALIZED_MAX,
    a.size.h + ((b.size.h - a.size.h) * p) / ANIMATION_NORMALIZED_MAX
  );
}

static GRect submenu_origin_circle(const LcarsGeom *g, GRect bounds, SlotId slot) {
  GRect r = g->slot_rects[slot];
  if (r.size.w <= 0 || r.size.h <= 0) {
    int d = 32;
    return GRect((bounds.size.w - d) / 2, (bounds.size.h - d) / 2, d, d);
  }
  int d = (r.size.h < r.size.w) ? r.size.h : r.size.w;
  if (d < 22) d = 22;
  return GRect(r.origin.x + (r.size.w - d) / 2, r.origin.y + (r.size.h - d) / 2, d, d);
}

static GRect submenu_expanded_rect(const LcarsGeom *g, GRect bounds, SlotId slot) {
  GRect full = g->submenu_pill_full;
  GRect sr = g->slot_rects[slot];
  if (sr.size.h > 0) {
    int cy = sr.origin.y + sr.size.h / 2;
    int y = cy - full.size.h / 2;
    int min_y = g->top_h + g->gap;
    int max_y = bounds.size.h - g->bot_h - g->gap - full.size.h;
    if (y < min_y) y = min_y;
    if (y > max_y) y = max_y;
    full.origin.y = y;
  }
  return full;
}

static void draw_item_content(GContext *ctx, GRect rect, const LauncherItem *item,
                              GColor fill, GColor ink, const LayoutFonts *fonts, bool compact) {
  int icon_sz = compact ? 15 : 20;
  if (rect.size.h < 28) icon_sz = 13;
  GFont font = (compact || rect.size.w < 90) ? fonts->font_sm : fonts->font_md;
  int font_h = (compact || rect.size.w < 90) ? 15 : 19;

  bool has_label = item->label[0] != '\0';
  DisplayMode mode = (DisplayMode)item->display_mode;
  if (!has_label && mode == DISPLAY_LABEL_ONLY) mode = DISPLAY_ICON_ONLY;

  graphics_context_set_text_color(ctx, ink);

  if (mode == DISPLAY_ICON_ONLY) {
    GPoint ctr = GPoint(rect.origin.x + rect.size.w / 2, rect.origin.y + rect.size.h / 2);
    icons_draw(ctx, item->icon_id, ctr, icon_sz, ink, fill);
    return;
  }

  if (mode == DISPLAY_LABEL_ONLY) {
    GRect tr = GRect(rect.origin.x + 4, rect.origin.y + (rect.size.h - font_h) / 2 - 1,
                     rect.size.w - 8, font_h + 4);
    graphics_draw_text(ctx, item->label, font, tr, GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentCenter, NULL);
    return;
  }

  // DISPLAY_ICON_LABEL
  if (rect.size.w < 64 && rect.size.h >= 38) {
    // Tall narrow cell (e.g., BACK spine or submenu sub-cell): stack icon cleanly above label
    GPoint ic = GPoint(rect.origin.x + rect.size.w / 2,
                       rect.origin.y + rect.size.h / 2 - (compact ? 10 : 11));
    icons_draw(ctx, item->icon_id, ic, compact ? 15 : 18, ink, fill);
    GRect tr = GRect(rect.origin.x + 2, rect.origin.y + rect.size.h / 2 - 1,
                     rect.size.w - 4, 16);
    graphics_draw_text(ctx, item->label, fonts->font_sm, tr, GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentCenter, NULL);
  } else if (rect.size.w < 64) {
    // Compact chord pill (e.g. 56x34 or 38x26): icon on left + tight label (or icon if ultra-narrow)
    if (rect.size.w < 44) {
      icons_draw(ctx, item->icon_id,
                 GPoint(rect.origin.x + rect.size.w / 2, rect.origin.y + rect.size.h / 2),
                 14, ink, fill);
    } else {
      int ic_x = rect.origin.x + 12;
      icons_draw(ctx, item->icon_id, GPoint(ic_x, rect.origin.y + rect.size.h / 2),
                 13, ink, fill);
      graphics_draw_text(ctx, item->label, fonts->font_sm,
                         GRect(ic_x + 9, rect.origin.y + (rect.size.h - 15) / 2 - 1,
                               rect.origin.x + rect.size.w - (ic_x + 9) - 3, 16),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
    }
  } else {
    // Wide LCARS pill: icon on left, crisp LCARS text aligned right/left
    int ic_x = rect.origin.x + rect.size.h / 2 + 1;
    if (ic_x - rect.origin.x > 20) ic_x = rect.origin.x + 18;
    icons_draw(ctx, item->icon_id, GPoint(ic_x, rect.origin.y + rect.size.h / 2),
               icon_sz, ink, fill);
    int tx = ic_x + icon_sz / 2 + 4;
    GRect tr = GRect(tx, rect.origin.y + (rect.size.h - font_h) / 2 - 1,
                     rect.origin.x + rect.size.w - tx - 6, font_h + 4);
    graphics_draw_text(ctx, item->label, font, tr, GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentLeft, NULL);
  }
}

static void draw_lcars_frame(GContext *ctx, GRect b, const LcarsGeom *g,
                             const LayoutState *state, const LayoutFonts *fonts) {
  GColor frame_col = layout_palette_color(PAL_PEACH, false);
  GColor cap_col = layout_palette_color(PAL_LAVENDER, false);

  // Top-left LCARS elbow (doubles as B+ Shift Toggle when BACK chords are enabled)
  GColor top_elbow_col = g->back_shift_active ? GColorWhite : frame_col;
  graphics_context_set_fill_color(ctx, top_elbow_col);
  graphics_fill_rect(ctx, GRect(0, 0, g->spine_w + g->elbow_r, g->top_h + g->elbow_r),
                     g->elbow_r, GCornerTopLeft);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(g->spine_w, g->top_h, g->elbow_r + 2, g->elbow_r + 2),
                     g->elbow_r / 2, GCornerTopLeft);

  if (g->back_chords_enabled) {
    graphics_context_set_text_color(ctx, GColorBlack);
    graphics_draw_text(ctx, "B+", fonts->font_sm,
                       GRect(2, (g->top_h - 15) / 2 - 1, g->spine_w + g->elbow_r - 6, 16),
                       GTextOverflowModeFill, GTextAlignmentCenter, NULL);
  }

  // Top bar extension + title text
  int title_x = g->spine_w + g->elbow_r + 2;
  int cap_w = (b.size.w <= 150) ? 10 : 14;
  graphics_context_set_fill_color(ctx, g->back_shift_active ? layout_palette_color(PAL_GOLD, false) : cap_col);
  graphics_fill_rect(ctx, GRect(b.size.w - cap_w - 2, 0, cap_w, g->top_h - 2),
                     (g->top_h - 2) / 2, GCornersRight);

  graphics_context_set_text_color(ctx, g->back_shift_active ? layout_palette_color(PAL_GOLD, false) : frame_col);
  const char *title = state->offline_hint
    ? "NO PHONE"
    : (g->back_shift_active ? "BACK + KEY" : model_get_profile_name(state->profile));
  GFont tf = (b.size.w <= 150) ? fonts->font_sm : fonts->font_md;
  graphics_draw_text(ctx, title, tf,
                     GRect(title_x, 0, b.size.w - title_x - cap_w - 6, g->top_h + 2),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);

  // Left vertical rail segments above & below BACK slot (replaced by B+U / B+D spine tiles when shown)
  GRect back_r = g->slot_rects[SLOT_BACK];
  graphics_context_set_fill_color(ctx, cap_col);
  int seg_top_y = g->top_h + g->elbow_r + 2;
  if (g->slot_rects[SLOT_COMBO_BACK_UP].size.w == 0 && back_r.origin.y - 3 > seg_top_y) {
    graphics_fill_rect(ctx, GRect(0, seg_top_y, g->spine_w - 4, back_r.origin.y - 3 - seg_top_y),
                       0, GCornerNone);
  }
  int seg_bot_y = back_r.origin.y + back_r.size.h + 3;
  int bot_elbow_y = b.size.h - g->bot_h - g->elbow_r;
  if (g->slot_rects[SLOT_COMBO_BACK_DOWN].size.w == 0 && bot_elbow_y > seg_bot_y) {
    graphics_fill_rect(ctx, GRect(0, seg_bot_y, g->spine_w - 4, bot_elbow_y - seg_bot_y),
                       0, GCornerNone);
  }

  // Bottom-left LCARS elbow + bottom decorative cap
  graphics_context_set_fill_color(ctx, frame_col);
  graphics_fill_rect(ctx, GRect(0, b.size.h - g->bot_h - g->elbow_r,
                                g->spine_w + g->elbow_r, g->bot_h + g->elbow_r),
                     g->elbow_r, GCornerBottomLeft);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(g->spine_w, b.size.h - g->bot_h - g->elbow_r - 2,
                                g->elbow_r + 2, g->elbow_r + 2),
                     g->elbow_r / 2, GCornerBottomLeft);

  // Sleek bottom LCARS decorative bar (and idle countdown overlay when active)
  int bar_x = g->spine_w + g->elbow_r + 2;
  int bar_w = b.size.w - bar_x - g->pad;
  if (bar_w > 10) {
    graphics_context_set_fill_color(ctx, cap_col);
    graphics_fill_rect(ctx, GRect(bar_x, b.size.h - g->bot_h + 2, bar_w, g->bot_h - 4),
                       (g->bot_h - 4) / 2, GCornersRight);
  }
  if (state->idle_progress_pct >= 0 && bar_w > 4) {
    int fill_w = (bar_w * state->idle_progress_pct) / 100;
    graphics_context_set_fill_color(ctx, layout_palette_color(PAL_CORAL, false));
    if (fill_w > 0) {
      graphics_fill_rect(ctx, GRect(bar_x, b.size.h - g->bot_h + 2, fill_w, g->bot_h - 4),
                         (g->bot_h - 4) / 2, GCornersAll);
    }
  }
}

// Draw orthogonal LCARS flowchart connector from two right-hand base buttons leftward to a chord pill
static void draw_flowchart_connector(GContext *ctx, GRect parent_a, GRect parent_b,
                                     GRect chord_r, int trunk_x, int y_off_a, int y_off_b,
                                     GColor col) {
  int ya = parent_a.origin.y + parent_a.size.h / 2 + y_off_a;
  int yb = parent_b.origin.y + parent_b.size.h / 2 + y_off_b;
  int xa = parent_a.origin.x;
  int xb = parent_b.origin.x;
  int yc = chord_r.origin.y + chord_r.size.h / 2;
  int xc = chord_r.origin.x + chord_r.size.w;

  graphics_context_set_stroke_color(ctx, col);
  graphics_context_set_fill_color(ctx, col);
  graphics_context_set_stroke_width(ctx, 2);

  // Horizontal arms from both base buttons left into trunk_x
  graphics_draw_line(ctx, GPoint(xa, ya), GPoint(trunk_x, ya));
  graphics_draw_line(ctx, GPoint(xb, yb), GPoint(trunk_x, yb));
  // Vertical spine joining the two base buttons
  graphics_draw_line(ctx, GPoint(trunk_x, ya), GPoint(trunk_x, yb));
  // Horizontal stem leftward into the chord pill + junction dot
  graphics_draw_line(ctx, GPoint(trunk_x, yc), GPoint(xc, yc));
  graphics_fill_circle(ctx, GPoint(trunk_x, yc), 2);
}

static void draw_chord_flowchart(GContext *ctx, const LcarsGeom *g,
                                 const LayoutState *state, const LayoutFonts *fonts,
                                 bool submenu_active) {
  if (!g->any_chord_visible) return;

  static const char *chord_tags[3] = { "U+D", "U+S", "S+D" };
  static const SlotId chord_ids[3] = {
    SLOT_COMBO_UP_DOWN, SLOT_COMBO_UP_SELECT, SLOT_COMBO_SELECT_DOWN
  };

  // Pass 1: Flowchart connector lines (drawn behind pills)
  for (int i = 0; i < 3; i++) {
    SlotId sid = chord_ids[i];
    GRect cr = g->slot_rects[sid];
    if (cr.size.w <= 0) continue;

    const LauncherSlot *sl = model_get_slot(state->profile, sid);
    bool assigned = (sl && sl->kind != SLOT_KIND_NONE);
    GColor trace_col = submenu_active
      ? GColorDarkGray
      : (assigned ? layout_palette_color((PaletteColorId)sl->header.color_id, false)
                  : layout_palette_color(PAL_SLATE, false));

    if (sid == SLOT_COMBO_UP_DOWN) {
      draw_flowchart_connector(ctx, g->slot_rects[SLOT_UP], g->slot_rects[SLOT_DOWN],
                               cr, g->trunk_far_x, -6, 6, trace_col);
    } else if (sid == SLOT_COMBO_UP_SELECT) {
      draw_flowchart_connector(ctx, g->slot_rects[SLOT_UP], g->slot_rects[SLOT_SELECT],
                               cr, g->trunk_near_x, 6, -6, trace_col);
    } else {
      draw_flowchart_connector(ctx, g->slot_rects[SLOT_SELECT], g->slot_rects[SLOT_DOWN],
                               cr, g->trunk_near_x, 6, -6, trace_col);
    }
  }

  // Pass 2: Chord pills / submenu circles
  for (int i = 0; i < 3; i++) {
    SlotId sid = chord_ids[i];
    GRect cr = g->slot_rects[sid];
    if (cr.size.w <= 0) continue;
    if (submenu_active && state->open_submenu_slot == (int8_t)sid) continue;

    const LauncherSlot *sl = model_get_slot(state->profile, sid);
    bool assigned = (sl && sl->kind != SLOT_KIND_NONE);
    bool flashed = (state->flash_slot == (int8_t)sid && state->flash_sub_idx < 0);

    if (!assigned) {
      GColor rim = submenu_active ? GColorDarkGray : layout_palette_color(PAL_SLATE, false);
      graphics_context_set_fill_color(ctx, GColorBlack);
      graphics_fill_rect(ctx, cr, cr.size.h / 2, GCornersAll);
      graphics_context_set_stroke_color(ctx, rim);
      graphics_context_set_stroke_width(ctx, 1);
      graphics_draw_round_rect(ctx, cr, cr.size.h / 2);
      if (!submenu_active) {
        char buf[10];
        snprintf(buf, sizeof(buf), "+ %s", chord_tags[i]);
        graphics_context_set_text_color(ctx, rim);
        graphics_draw_text(ctx, buf, fonts->font_sm,
                           GRect(cr.origin.x + 2, cr.origin.y + (cr.size.h - 15) / 2 - 1,
                                 cr.size.w - 4, 16),
                           GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
      }
      continue;
    }

    GColor fill = flashed ? GColorWhite : layout_palette_color((PaletteColorId)sl->header.color_id, false);
    if (submenu_active) {
#if defined(PBL_COLOR)
      fill = GColorDarkGray;
#else
      fill = GColorBlack;
#endif
    }
    GColor ink = layout_ink_for_fill(fill);

    if (sl->kind == SLOT_KIND_SUBMENU) {
      int diam = (cr.size.w < cr.size.h) ? cr.size.w : cr.size.h;
      GPoint ctr = GPoint(cr.origin.x + cr.size.w / 2, cr.origin.y + cr.size.h / 2);
      graphics_context_set_fill_color(ctx, fill);
      graphics_fill_circle(ctx, ctr, diam / 2);
      graphics_context_set_stroke_color(ctx, ink);
      graphics_context_set_stroke_width(ctx, 1);
      graphics_draw_circle(ctx, ctr, diam / 2 - 3);
      icons_draw(ctx, sl->header.icon_id, ctr, diam - 10, ink, fill);
    } else {
      graphics_context_set_fill_color(ctx, fill);
      graphics_fill_rect(ctx, cr, cr.size.h / 2, GCornersAll);
      draw_item_content(ctx, cr, &sl->header, fill, ink, fonts, true);
    }
  }
}

static void draw_back_spine_chords(GContext *ctx, const LcarsGeom *g,
                                   const LayoutState *state, const LayoutFonts *fonts,
                                   bool submenu_active) {
  if (!g->back_chords_enabled || g->back_shift_active) return;

  static const SlotId bsids[3] = {
    SLOT_COMBO_BACK_UP, SLOT_COMBO_BACK_SELECT, SLOT_COMBO_BACK_DOWN
  };
  static const char *btags[3] = { "BU", "BS", "BD" };

  for (int i = 0; i < 3; i++) {
    SlotId sid = bsids[i];
    GRect r = g->slot_rects[sid];
    if (r.size.w <= 0 || r.size.h <= 0) continue;
    if (submenu_active && state->open_submenu_slot == (int8_t)sid) continue;

    const LauncherSlot *sl = model_get_slot(state->profile, sid);
    bool assigned = (sl && sl->kind != SLOT_KIND_NONE);
    bool flashed = (state->flash_slot == (int8_t)sid && state->flash_sub_idx < 0);
    int rad = (sid == SLOT_COMBO_BACK_SELECT) ? (r.size.h / 2) : 4;

    if (!assigned) {
      GColor rim = submenu_active ? GColorDarkGray : layout_palette_color(PAL_SLATE, false);
      graphics_context_set_fill_color(ctx, GColorBlack);
      graphics_fill_rect(ctx, r, rad, GCornersAll);
      graphics_context_set_stroke_color(ctx, rim);
      graphics_context_set_stroke_width(ctx, 1);
      graphics_draw_round_rect(ctx, r, rad);
      if (!submenu_active) {
        graphics_context_set_text_color(ctx, rim);
        graphics_draw_text(ctx, btags[i], fonts->font_sm,
                           GRect(r.origin.x, r.origin.y + (r.size.h - 15) / 2 - 1, r.size.w, 16),
                           GTextOverflowModeFill, GTextAlignmentCenter, NULL);
      }
      continue;
    }

    GColor fill = flashed ? GColorWhite : layout_palette_color((PaletteColorId)sl->header.color_id, false);
    if (submenu_active) {
#if defined(PBL_COLOR)
      fill = GColorDarkGray;
#else
      fill = GColorBlack;
#endif
    }
    GColor ink = layout_ink_for_fill(fill);
    graphics_context_set_fill_color(ctx, fill);
    graphics_fill_rect(ctx, r, rad, GCornersAll);

    if (sl->kind == SLOT_KIND_SUBMENU) {
      graphics_context_set_stroke_color(ctx, ink);
      graphics_context_set_stroke_width(ctx, 1);
      graphics_draw_round_rect(ctx, grect_inset(r, GEdgeInsets(2)), rad > 2 ? rad - 2 : 1);
    }

    int ic_sz = (r.size.h < 22 || r.size.w < 26) ? 12 : 16;
    if (sid == SLOT_COMBO_BACK_SELECT && r.size.w >= 34) {
      icons_draw(ctx, sl->header.icon_id, GPoint(r.origin.x + 9, r.origin.y + r.size.h / 2),
                 11, ink, fill);
      graphics_context_set_text_color(ctx, ink);
      graphics_draw_text(ctx, "B+S", fonts->font_sm,
                         GRect(r.origin.x + 16, r.origin.y + (r.size.h - 15) / 2 - 1,
                               r.size.w - 17, 16),
                         GTextOverflowModeFill, GTextAlignmentCenter, NULL);
    } else {
      icons_draw(ctx, sl->header.icon_id,
                 GPoint(r.origin.x + r.size.w / 2, r.origin.y + r.size.h / 2),
                 ic_sz, ink, fill);
    }
  }
}

static void draw_back_shift_overlay(GContext *ctx, const LcarsGeom *g,
                                    const LayoutState *state, const LayoutFonts *fonts,
                                    bool compact) {
  static const char *empty_tags[3] = { "+ BACK+UP", "+ BACK+SEL", "+ BACK+DN" };
  static const char *short_tags[3] = { "+ B+UP", "+ B+SEL", "+ B+DN" };

  GColor bus_col = layout_palette_color(PAL_GOLD, false);
  GRect back_r = g->slot_rects[SLOT_BACK];
  int by = back_r.origin.y + back_r.size.h / 2;
  int bx = back_r.origin.x + back_r.size.w;

  // Glowing conduit bus from BACK spine rightward into all 3 BACK+KEY pills
  GRect top_r = g->slot_rects[SLOT_COMBO_BACK_UP];
  GRect bot_r = g->slot_rects[SLOT_COMBO_BACK_DOWN];
  int ty = top_r.origin.y + top_r.size.h / 2;
  int dy = bot_r.origin.y + bot_r.size.h / 2;

  graphics_context_set_stroke_color(ctx, bus_col);
  graphics_context_set_fill_color(ctx, bus_col);
  graphics_context_set_stroke_width(ctx, 2);
  graphics_draw_line(ctx, GPoint(bx, by), GPoint(g->trunk_near_x, by));
  graphics_draw_line(ctx, GPoint(g->trunk_near_x, ty), GPoint(g->trunk_near_x, dy));
  graphics_fill_circle(ctx, GPoint(g->trunk_near_x, by), 2);

  for (int i = 0; i < 3; i++) {
    SlotId sid = (SlotId)(SLOT_COMBO_BACK_UP + i);
    GRect r = g->slot_rects[sid];
    int cy = r.origin.y + r.size.h / 2;
    graphics_context_set_stroke_color(ctx, bus_col);
    graphics_context_set_stroke_width(ctx, 2);
    graphics_draw_line(ctx, GPoint(g->trunk_near_x, cy), GPoint(r.origin.x, cy));

    const LauncherSlot *sl = model_get_slot(state->profile, sid);
    bool flashed = (state->flash_slot == (int8_t)sid && state->flash_sub_idx < 0);

    if (!sl || sl->kind == SLOT_KIND_NONE) {
      int radius = r.size.h / 2;
      graphics_context_set_fill_color(ctx, GColorBlack);
      graphics_fill_rect(ctx, r, radius, GCornersAll);
      graphics_context_set_stroke_color(ctx, bus_col);
      graphics_context_set_stroke_width(ctx, 1);
      graphics_draw_round_rect(ctx, r, radius);
      graphics_context_set_text_color(ctx, bus_col);
      GFont f = compact ? fonts->font_sm : fonts->font_md;
      int fh = compact ? 15 : 19;
      graphics_draw_text(ctx, compact ? short_tags[i] : empty_tags[i], f,
                         GRect(r.origin.x + 4, r.origin.y + (r.size.h - fh) / 2 - 1,
                               r.size.w - 8, fh + 4),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
      continue;
    }

    GColor fill = flashed ? GColorWhite : layout_palette_color((PaletteColorId)sl->header.color_id, false);
    GColor ink = layout_ink_for_fill(fill);

    if (sl->kind == SLOT_KIND_SUBMENU) {
      int diam = (r.size.w < r.size.h) ? r.size.w : r.size.h;
      GPoint ctr = GPoint(r.origin.x + r.size.w / 2, r.origin.y + r.size.h / 2);
      int rad = diam / 2;
      if (sl->header.display_mode != DISPLAY_ICON_ONLY && sl->header.label[0]) {
        int tag_x = g->trunk_near_x + 4;
        int tag_w = ctr.x - rad - tag_x - 4;
        if (tag_w >= 26) {
          graphics_context_set_text_color(ctx, fill);
          graphics_draw_text(ctx, sl->header.label, compact ? fonts->font_sm : fonts->font_md,
                             GRect(tag_x, ctr.y - 10, tag_w, 20),
                             GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
        }
      }
      graphics_context_set_fill_color(ctx, fill);
      graphics_fill_circle(ctx, ctr, rad);
      graphics_context_set_stroke_color(ctx, ink);
      graphics_context_set_stroke_width(ctx, 1);
      graphics_draw_circle(ctx, ctr, rad - 3);
      icons_draw(ctx, sl->header.icon_id, ctr, compact ? 14 : 20, ink, fill);
    } else {
      int radius = r.size.h / 2;
      graphics_context_set_fill_color(ctx, fill);
      graphics_fill_rect(ctx, r, radius, GCornersAll);
      draw_item_content(ctx, r, &sl->header, fill, ink, fonts, compact);
    }
  }
}

void layout_draw(GContext *ctx, GRect bounds, const LayoutState *state, const LayoutFonts *fonts) {
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  LcarsGeom g;
  compute_geom(bounds, state, &g);

  draw_lcars_frame(ctx, bounds, &g, state, fonts);

  bool submenu_active = (state->open_submenu_slot >= 0);
  bool compact = (bounds.size.w <= 150);

  // Draw resting BACK spine tiles or right-side flowchart chords
  draw_back_spine_chords(ctx, &g, state, fonts, submenu_active);
  if (!g.back_shift_active) {
    draw_chord_flowchart(ctx, &g, state, fonts, submenu_active);
  }

  // Draw primary slots (only SLOT_BACK when BACK shift overlay is active)
  int primary_limit = g.back_shift_active ? 1 : NUM_PRIMARY_SLOTS;
  for (int s = 0; s < primary_limit; s++) {
    const LauncherSlot *sl = model_get_slot(state->profile, (SlotId)s);
    GRect r = g.slot_rects[s];

    if (submenu_active && state->open_submenu_slot == s) {
      continue;
    }

    bool flashed = (state->flash_slot == s && state->flash_sub_idx < 0);

    if (s == SLOT_BACK && g.back_shift_active) {
      GColor active_col = layout_palette_color(PAL_GOLD, false);
      graphics_context_set_fill_color(ctx, active_col);
      graphics_fill_rect(ctx, r, 6, GCornersLeft);
      graphics_context_set_text_color(ctx, GColorBlack);
      graphics_draw_text(ctx, "B+", fonts->font_sm,
                         GRect(r.origin.x, r.origin.y + (r.size.h - 15) / 2 - 1, r.size.w, 16),
                         GTextOverflowModeFill, GTextAlignmentCenter, NULL);
      continue;
    }

    if (!sl || sl->kind == SLOT_KIND_NONE) {
      if (s == SLOT_BACK) {
        graphics_context_set_stroke_color(ctx, layout_palette_color(PAL_SLATE, false));
        graphics_context_set_stroke_width(ctx, 1);
        graphics_draw_round_rect(ctx, r, 4);
        icons_draw(ctx, ICON_BACK, GPoint(r.origin.x + r.size.w / 2, r.origin.y + r.size.h / 2),
                   compact ? 12 : 15, layout_palette_color(PAL_SLATE, false), GColorBlack);
      } else {
        GColor outline = submenu_active ? GColorDarkGray : layout_palette_color(PAL_SLATE, false);
        int radius = r.size.h / 2;
        graphics_context_set_fill_color(ctx, GColorBlack);
        graphics_fill_rect(ctx, r, radius, GCornersAll);
        graphics_context_set_stroke_color(ctx, outline);
        graphics_context_set_stroke_width(ctx, 1);
        graphics_draw_round_rect(ctx, r, radius);
        if (!submenu_active) {
          graphics_context_set_text_color(ctx, outline);
          bool narrow = (r.size.w < 86);
          GFont f = (compact || narrow) ? fonts->font_sm : fonts->font_md;
          int fh = (compact || narrow) ? 15 : 19;
          graphics_draw_text(ctx, narrow ? "+ SET" : "+ ASSIGN", f,
                             GRect(r.origin.x + 4, r.origin.y + (r.size.h - fh) / 2 - 1,
                                   r.size.w - 8, fh + 4),
                             GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
        }
      }
      continue;
    }

    GColor fill = flashed ? GColorWhite : layout_palette_color((PaletteColorId)sl->header.color_id, false);
    if (submenu_active) {
#if defined(PBL_COLOR)
      fill = GColorDarkGray;
#else
      fill = GColorBlack;
#endif
    }
    GColor ink = layout_ink_for_fill(fill);

    if (sl->kind == SLOT_KIND_SUBMENU) {
      int diam = (r.size.w < r.size.h) ? r.size.w : r.size.h;
      GPoint center = GPoint(r.origin.x + r.size.w / 2, r.origin.y + r.size.h / 2);
      int rad = diam / 2;

      if (s != SLOT_BACK && !submenu_active && !g.any_chord_visible &&
          sl->header.display_mode != DISPLAY_ICON_ONLY && sl->header.label[0]) {
        int tag_x = g.spine_w + g.pad;
        int tag_w = center.x - rad - tag_x - 4;
        if (tag_w >= 26) {
          graphics_context_set_text_color(ctx, fill);
          graphics_draw_text(ctx, sl->header.label, compact ? fonts->font_sm : fonts->font_md,
                             GRect(tag_x, center.y - 10, tag_w, 20),
                             GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
        }
      }

      graphics_context_set_fill_color(ctx, fill);
      graphics_fill_circle(ctx, center, rad);
      graphics_context_set_stroke_color(ctx, ink);
      graphics_context_set_stroke_width(ctx, 1);
      graphics_draw_circle(ctx, center, rad - 3);
      icons_draw(ctx, sl->header.icon_id, center, compact ? 14 : 20, ink, fill);
    } else {
      int radius = (s == SLOT_BACK) ? 6 : (r.size.h / 2);
      graphics_context_set_fill_color(ctx, fill);
      graphics_fill_rect(ctx, r, radius, (s == SLOT_BACK) ? GCornersLeft : GCornersAll);
      if (submenu_active) {
        graphics_context_set_stroke_color(ctx, GColorWhite);
        graphics_context_set_stroke_width(ctx, 1);
        graphics_draw_round_rect(ctx, r, radius);
      }
      draw_item_content(ctx, r, &sl->header, fill, ink, fonts, compact);
    }
  }

  // Live BACK+KEY shift layer overlay (3 full-width pills + glowing conduit from BACK)
  if (g.back_shift_active) {
    draw_back_shift_overlay(ctx, &g, state, fonts, compact);
  }

  // Animated Submenu Overlay: Circle smoothly sliding open into a full-width horizontal pill!
  if (submenu_active) {
    SlotId sid = (SlotId)state->open_submenu_slot;
    const LauncherSlot *sl = model_get_slot(state->profile, sid);
    if (sl && sl->kind == SLOT_KIND_SUBMENU) {
      GRect origin_r = submenu_origin_circle(&g, bounds, sid);
      GRect target_r = submenu_expanded_rect(&g, bounds, sid);
      GRect cur = lerp_rect(origin_r, target_r, state->submenu_progress);

      int radius = cur.size.h / 2;
      GColor pill_bg = layout_palette_color((PaletteColorId)sl->header.color_id, false);
      GColor pill_ink = layout_ink_for_fill(pill_bg);

      graphics_context_set_fill_color(ctx, GColorBlack);
      graphics_fill_rect(ctx, grect_inset(cur, GEdgeInsets(-3)), radius + 3, GCornersAll);

      graphics_context_set_fill_color(ctx, pill_bg);
      graphics_fill_rect(ctx, cur, radius, GCornersAll);
      graphics_context_set_stroke_color(ctx, GColorWhite);
      graphics_context_set_stroke_width(ctx, 2);
      graphics_draw_round_rect(ctx, cur, radius);

      int count = sl->sub_count;
      if (count < 1) count = 1;
      if (count > MAX_SUB_ITEMS) count = MAX_SUB_ITEMS;

      if (state->submenu_progress > (ANIMATION_NORMALIZED_MAX * 35) / 100) {
        int inner_x = cur.origin.x + 8;
        int inner_w = cur.size.w - 16;
        int cell_w = inner_w / count;
        static const char *btn_marks[3] = { "UP", "SEL", "DN" };

        for (int i = 0; i < count; i++) {
          GRect cell = GRect(inner_x + i * cell_w + 2, cur.origin.y + 4,
                             cell_w - 4, cur.size.h - 8);
          bool flashed = (state->flash_slot == sid && state->flash_sub_idx == i);
          bool empty_sub = (sl->subs[i].label[0] == '\0' && sl->subs[i].builtin_target == BUILTIN_NONE);
          int cr = (cell.size.h < cell.size.w ? cell.size.h : cell.size.w) / 3;

          if (empty_sub) {
            graphics_context_set_fill_color(ctx, GColorBlack);
            graphics_fill_rect(ctx, cell, cr, GCornersAll);
            graphics_context_set_stroke_color(ctx, GColorWhite);
            graphics_context_set_stroke_width(ctx, 1);
            graphics_draw_round_rect(ctx, cell, cr);
            graphics_context_set_text_color(ctx, GColorWhite);
            graphics_draw_text(ctx, "+", fonts->font_md,
                               GRect(cell.origin.x, cell.origin.y + 8, cell.size.w, 22),
                               GTextOverflowModeFill, GTextAlignmentCenter, NULL);
            graphics_draw_text(ctx, btn_marks[i], fonts->font_sm,
                               GRect(cell.origin.x, cell.origin.y + cell.size.h - 15,
                                     cell.size.w, 15),
                               GTextOverflowModeFill, GTextAlignmentCenter, NULL);
          } else {
            GColor item_col = flashed ? GColorWhite :
              layout_palette_color((PaletteColorId)sl->subs[i].color_id, false);
            GColor item_ink = layout_ink_for_fill(item_col);

            graphics_context_set_fill_color(ctx, item_col);
            graphics_fill_rect(ctx, cell, cr, GCornersAll);

            GRect content_cell = GRect(cell.origin.x, cell.origin.y + 1,
                                       cell.size.w, cell.size.h - 16);
            draw_item_content(ctx, content_cell, &sl->subs[i], item_col, item_ink, fonts, true);

            graphics_context_set_text_color(ctx, item_ink);
            graphics_draw_text(ctx, btn_marks[i], fonts->font_sm,
                               GRect(cell.origin.x, cell.origin.y + cell.size.h - 15,
                                     cell.size.w, 15),
                               GTextOverflowModeFill, GTextAlignmentCenter, NULL);
          }
        }
      } else {
        icons_draw(ctx, sl->header.icon_id,
                   GPoint(cur.origin.x + cur.size.w / 2, cur.origin.y + cur.size.h / 2),
                   compact ? 14 : 20, pill_ink, pill_bg);
      }
    }
  }
}

HitResult layout_hit_test(GRect bounds, const LayoutState *state, GPoint pt) {
  HitResult res = { .kind = HIT_NONE, .slot = SLOT_BACK, .sub_idx = 0 };
  LcarsGeom g;
  compute_geom(bounds, state, &g);

  if (state->open_submenu_slot >= 0) {
    SlotId sid = (SlotId)state->open_submenu_slot;
    const LauncherSlot *sl = model_get_slot(state->profile, sid);
    GRect target_r = submenu_expanded_rect(&g, bounds, sid);
    if (!grect_contains_point(&target_r, &pt)) {
      res.kind = HIT_DISMISS_SUBMENU;
      return res;
    }
    int count = (sl && sl->sub_count > 0) ? sl->sub_count : 1;
    if (count > MAX_SUB_ITEMS) count = MAX_SUB_ITEMS;
    int inner_x = target_r.origin.x + 8;
    int inner_w = target_r.size.w - 16;
    int rel_x = pt.x - inner_x;
    if (rel_x < 0) rel_x = 0;
    int idx = (rel_x * count) / (inner_w > 0 ? inner_w : 1);
    if (idx >= count) idx = count - 1;
    res.kind = HIT_SUB_ITEM;
    res.slot = sid;
    res.sub_idx = (uint8_t)idx;
    return res;
  }

  // Test B+ Shift Toggle button in top-left elbow
  if (g.back_shift_btn.size.w > 0) {
    GRect br = grect_inset(g.back_shift_btn, GEdgeInsets(-3));
    if (grect_contains_point(&br, &pt)) {
      res.kind = HIT_BACK_SHIFT_TOGGLE;
      return res;
    }
  }

  // When BACK shift view is active, hit-test BACK + the 3 full-width BACK chord pills
  if (g.back_shift_active) {
    GRect bkr = grect_inset(g.slot_rects[SLOT_BACK], GEdgeInsets(-3));
    if (grect_contains_point(&bkr, &pt)) {
      res.kind = HIT_SLOT;
      res.slot = SLOT_BACK;
      return res;
    }
    for (int i = 0; i < 3; i++) {
      SlotId sid = (SlotId)(SLOT_COMBO_BACK_UP + i);
      GRect r = grect_inset(g.slot_rects[sid], GEdgeInsets(-3));
      if (r.size.w > 0 && grect_contains_point(&r, &pt)) {
        res.kind = HIT_SLOT;
        res.slot = sid;
        return res;
      }
    }
    return res;
  }

  // Test primary slots
  for (int s = 0; s < NUM_PRIMARY_SLOTS; s++) {
    GRect r = grect_inset(g.slot_rects[s], GEdgeInsets(-3));
    if (grect_contains_point(&r, &pt)) {
      res.kind = HIT_SLOT;
      res.slot = (SlotId)s;
      return res;
    }
  }

  // Test visible chord pills (right-side + resting BACK spine/elbow tiles)
  for (int c = SLOT_COMBO_UP_DOWN; c < NUM_SLOTS; c++) {
    GRect r = g.slot_rects[c];
    if (r.size.w > 0) {
      GRect hr = grect_inset(r, GEdgeInsets(-2));
      if (grect_contains_point(&hr, &pt)) {
        res.kind = HIT_SLOT;
        res.slot = (SlotId)c;
        return res;
      }
    }
  }

  return res;
}

#endif // PBL_RECT
