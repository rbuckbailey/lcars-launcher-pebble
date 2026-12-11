#include "layout.h"
#include "icons.h"

#if defined(PBL_ROUND)

// DS9 / Cardassian (Terok Nor) Round Layout for Gabbro (260x260)
// Angles use Pebble convention: 0 = 12 o'clock, increasing clockwise (TRIG_MAX_ANGLE = 360 deg).

static int32_t deg_to_trig(int deg) {
  return (int32_t)(((int64_t)TRIG_MAX_ANGLE * deg) / 360);
}

static GPoint polar_point(GPoint center, int radius, int32_t angle) {
  return GPoint(
    center.x + (sin_lookup(angle) * radius) / TRIG_MAX_RATIO,
    center.y - (cos_lookup(angle) * radius) / TRIG_MAX_RATIO
  );
}

static bool chord_is_visible(LaunchProfile profile, SlotId sid) {
  const LauncherSlot *sl = model_get_slot(profile, sid);
  if (sl && sl->kind != SLOT_KIND_NONE) return true;
  return model_get()->globals.show_unassigned_chords != 0;
}

static bool back_chord_is_visible(LaunchProfile profile, SlotId sid) {
  if (!model_back_chords_enabled()) return false;
  return chord_is_visible(profile, sid);
}

typedef struct {
  GPoint center;
  int dial_r;
  int pod_ring_r;
  int pod_r;
  int arc_mid_r;
  int arc_thick;
  bool any_chord_visible;
  bool back_chords_enabled;
  bool any_back_chord_visible;
  bool back_shift_active;
  int trunk_near_x;
  int trunk_far_x;
  GRect back_shift_btn;
  GPoint slot_centers[NUM_SLOTS];
  GRect slot_rects[NUM_SLOTS];
  int slot_angles_deg[NUM_SLOTS];
} Ds9Geom;

static void compute_ds9_geom(GRect b, const LayoutState *state, Ds9Geom *g) {
  LaunchProfile profile = state->profile;
  g->center = GPoint(b.size.w / 2, b.size.h / 2);
  g->dial_r = b.size.w / 2;
  g->pod_ring_r = (g->dial_r * 66) / 100;   // ~86px on 260x260
  g->pod_r = (g->dial_r * 21) / 100;        // ~27px radius (54px diameter circles)
  g->arc_mid_r = (g->dial_r * 66) / 100;
  g->arc_thick = g->pod_r * 2;

  g->back_chords_enabled = model_back_chords_enabled();
  g->back_shift_active = g->back_chords_enabled && state->back_shift_active &&
                         (state->open_submenu_slot < 0);

  for (int i = 0; i < NUM_SLOTS; i++) {
    g->slot_rects[i] = GRectZero;
    g->slot_centers[i] = g->center;
  }

  bool vis_ud = !g->back_shift_active && chord_is_visible(profile, SLOT_COMBO_UP_DOWN);
  bool vis_us = !g->back_shift_active && chord_is_visible(profile, SLOT_COMBO_UP_SELECT);
  bool vis_sd = !g->back_shift_active && chord_is_visible(profile, SLOT_COMBO_SELECT_DOWN);
  g->any_chord_visible = vis_ud || vis_us || vis_sd;

  bool vis_bu = !g->back_shift_active && back_chord_is_visible(profile, SLOT_COMBO_BACK_UP);
  bool vis_bs = !g->back_shift_active && back_chord_is_visible(profile, SLOT_COMBO_BACK_SELECT);
  bool vis_bd = !g->back_shift_active && back_chord_is_visible(profile, SLOT_COMBO_BACK_DOWN);
  g->any_back_chord_visible = vis_bu || vis_bs || vis_bd;

  g->back_shift_btn = g->back_chords_enabled
    ? GRect(g->center.x - 23, b.size.h - 46, 46, 22)
    : GRectZero;

  g->slot_angles_deg[SLOT_BACK] = 270;
  g->slot_angles_deg[SLOT_UP] = 52;
  g->slot_angles_deg[SLOT_SELECT] = 90;
  g->slot_angles_deg[SLOT_DOWN] = 128;
  g->slot_angles_deg[SLOT_COMBO_UP_DOWN] = 270;
  g->slot_angles_deg[SLOT_COMBO_UP_SELECT] = 315;
  g->slot_angles_deg[SLOT_COMBO_SELECT_DOWN] = 225;
  g->slot_angles_deg[SLOT_COMBO_BACK_UP] = 52;
  g->slot_angles_deg[SLOT_COMBO_BACK_SELECT] = 90;
  g->slot_angles_deg[SLOT_COMBO_BACK_DOWN] = 128;

  bool dense = g->any_chord_visible && g->any_back_chord_visible;

  // Primary 4 slots (and BACK+KEY full-width shift slots when back_shift_active)
  for (int s = 0; s < NUM_PRIMARY_SLOTS; s++) {
    int r_dist = g->pod_ring_r;
    if (s == SLOT_SELECT) r_dist = g->pod_ring_r + 6;
    if (s == SLOT_BACK) {
      if (g->back_shift_active) r_dist = g->dial_r - 36;
      else if (dense) r_dist = g->dial_r - 27;
      else if (g->any_chord_visible) r_dist = g->dial_r - 24;
      else if (g->any_back_chord_visible) r_dist = g->dial_r - 32;
      else r_dist = g->pod_ring_r - 2;
    }

    GPoint ctr = polar_point(g->center, r_dist, deg_to_trig(g->slot_angles_deg[s]));
    g->slot_centers[s] = ctr;

    if (s == SLOT_BACK) {
      const LauncherSlot *sl = model_get_slot(profile, SLOT_BACK);
      if (g->back_shift_active) {
        int br = 20;
        g->slot_rects[s] = GRect(ctr.x - br, ctr.y - br, br * 2, br * 2);
      } else {
        int br = dense ? 16 : ((g->any_chord_visible || g->any_back_chord_visible) ? 18 : 26);
        if (sl && sl->kind == SLOT_KIND_ACTION && sl->header.display_mode != DISPLAY_ICON_ONLY &&
            !g->any_chord_visible && !g->any_back_chord_visible) {
          g->slot_rects[s] = GRect(ctr.x - 26, ctr.y - 23, 84, 46);
        } else {
          g->slot_rects[s] = GRect(ctr.x - br, ctr.y - br, br * 2, br * 2);
        }
      }
      continue;
    }

    SlotId target_slot = g->back_shift_active ? (SlotId)(SLOT_COMBO_BACK_UP + (s - SLOT_UP)) : (SlotId)s;
    const LauncherSlot *sl = model_get_slot(profile, target_slot);
    g->slot_centers[target_slot] = ctr;

    if (sl && sl->kind == SLOT_KIND_SUBMENU) {
      g->slot_rects[target_slot] = GRect(ctr.x - g->pod_r, ctr.y - g->pod_r, g->pod_r * 2, g->pod_r * 2);
    } else {
      int pw = dense ? 78
                     : (g->any_chord_visible ? 84
                                             : ((sl && sl->kind == SLOT_KIND_ACTION) ? 118 : 112));
      int ph = 44;
      int right_edge = ctr.x + g->pod_r + 6;
      if (right_edge > b.size.w - 6) right_edge = b.size.w - 6;
      g->slot_rects[target_slot] = GRect(right_edge - pw, ctr.y - ph / 2, pw, ph);
    }
  }

  // Left-flowing Right-Side Chord Flowchart Column
  if (dense) {
    g->trunk_far_x = 142;
    g->trunk_near_x = 147;
    g->slot_rects[SLOT_COMBO_UP_SELECT] = vis_us ? GRect(85, 68, 52, 32) : GRectZero;
    g->slot_rects[SLOT_COMBO_UP_DOWN] = vis_ud ? GRect(85, 114, 52, 32) : GRectZero;
    g->slot_rects[SLOT_COMBO_SELECT_DOWN] = vis_sd ? GRect(85, 160, 52, 32) : GRectZero;
  } else {
    g->trunk_far_x = 126;
    g->trunk_near_x = 133;
    g->slot_rects[SLOT_COMBO_UP_SELECT] = vis_us ? GRect(58, 68, 60, 32) : GRectZero;
    g->slot_rects[SLOT_COMBO_UP_DOWN] = vis_ud ? GRect(52, 114, 60, 32) : GRectZero;
    g->slot_rects[SLOT_COMBO_SELECT_DOWN] = vis_sd ? GRect(58, 160, 60, 32) : GRectZero;
  }

  for (int c = SLOT_COMBO_UP_DOWN; c <= SLOT_COMBO_SELECT_DOWN; c++) {
    GRect cr = g->slot_rects[c];
    g->slot_centers[c] = GPoint(cr.origin.x + cr.size.w / 2, cr.origin.y + cr.size.h / 2);
  }

  // Resting BACK Chord micro-pods around BACK (open upper-left, center-left, lower-left pockets)
  if (g->back_chords_enabled && !g->back_shift_active && g->any_back_chord_visible) {
    int br_ud = dense ? 16 : 18;
    int br_s = dense ? 15 : 18;
    GPoint c_bu = dense ? GPoint(52, 76) : GPoint(66, 74);
    GPoint c_bs = dense ? GPoint(64, 130) : GPoint(86, 130);
    GPoint c_bd = dense ? GPoint(52, 184) : GPoint(66, 186);

    if (vis_bu) {
      g->slot_centers[SLOT_COMBO_BACK_UP] = c_bu;
      g->slot_rects[SLOT_COMBO_BACK_UP] = GRect(c_bu.x - br_ud, c_bu.y - br_ud, br_ud * 2, br_ud * 2);
    }
    if (vis_bs) {
      g->slot_centers[SLOT_COMBO_BACK_SELECT] = c_bs;
      g->slot_rects[SLOT_COMBO_BACK_SELECT] = GRect(c_bs.x - br_s, c_bs.y - br_s, br_s * 2, br_s * 2);
    }
    if (vis_bd) {
      g->slot_centers[SLOT_COMBO_BACK_DOWN] = c_bd;
      g->slot_rects[SLOT_COMBO_BACK_DOWN] = GRect(c_bd.x - br_ud, c_bd.y - br_ud, br_ud * 2, br_ud * 2);
    }
  }
}

static void submenu_arc_angles(SlotId slot, int32_t progress, int *start_deg, int *end_deg,
                               int *anchor_deg) {
  int target_start, target_end, anchor;
  if (slot == SLOT_BACK) {
    anchor = 270;
    target_start = 214;
    target_end = 326;
  } else if (slot == SLOT_UP || slot == SLOT_COMBO_BACK_UP) {
    anchor = 52;
    target_start = 34;
    target_end = 146;
  } else if (slot == SLOT_DOWN || slot == SLOT_COMBO_BACK_DOWN) {
    anchor = 128;
    target_start = 34;
    target_end = 146;
  } else {
    anchor = 90;
    target_start = 34;
    target_end = 146;
  }

  int32_t p = progress;
  if (p < 0) p = 0;
  if (p > ANIMATION_NORMALIZED_MAX) p = ANIMATION_NORMALIZED_MAX;

  *anchor_deg = anchor;
  *start_deg = anchor + ((target_start - anchor) * p) / ANIMATION_NORMALIZED_MAX;
  *end_deg = anchor + ((target_end - anchor) * p) / ANIMATION_NORMALIZED_MAX;
}

static void draw_ds9_frame(GContext *ctx, GRect b, const Ds9Geom *g,
                           const LayoutState *state, const LayoutFonts *fonts) {
  GColor rim_amber = layout_palette_color(PAL_GOLD, true);
  GColor rim_terra = layout_palette_color(PAL_PEACH, true);
  GColor rim_slate = layout_palette_color(PAL_LAVENDER, true);

  GRect outer = grect_inset(b, GEdgeInsets(3));

  // Top Cardassian segmented crest arc
  graphics_context_set_fill_color(ctx, rim_terra);
  graphics_fill_radial(ctx, outer, GOvalScaleModeFitCircle, 8,
                       deg_to_trig(312), deg_to_trig(344));
  graphics_context_set_fill_color(ctx, rim_amber);
  graphics_fill_radial(ctx, outer, GOvalScaleModeFitCircle, 8,
                       deg_to_trig(348), deg_to_trig(372));
  graphics_context_set_fill_color(ctx, rim_terra);
  graphics_fill_radial(ctx, outer, GOvalScaleModeFitCircle, 8,
                       deg_to_trig(16), deg_to_trig(48));

  // Bottom decorative Cardassian arc
  graphics_context_set_fill_color(ctx, rim_slate);
  graphics_fill_radial(ctx, outer, GOvalScaleModeFitCircle, 6,
                       deg_to_trig(140), deg_to_trig(220));

  // Idle auto-exit countdown arc along bottom rim
  if (state->idle_progress_pct >= 0) {
    int span = (80 * state->idle_progress_pct) / 100;
    if (span > 1) {
      graphics_context_set_fill_color(ctx, layout_palette_color(PAL_CORAL, true));
      graphics_fill_radial(ctx, outer, GOvalScaleModeFitCircle, 7,
                           deg_to_trig(180 - span / 2), deg_to_trig(180 + span / 2));
    }
  }

  // Subtle concentric Cardassian inner hub ring (hidden when chords or shift overlay occupy center)
  if ((!g->any_chord_visible && !g->any_back_chord_visible && !g->back_shift_active) ||
      state->open_submenu_slot >= 0) {
    graphics_context_set_stroke_color(ctx, GColorDarkGray);
    graphics_context_set_stroke_width(ctx, 1);
    graphics_draw_circle(ctx, g->center, 34);
  }

  // Profile header text under the top Cardassian crest
  const char *title = state->offline_hint
    ? "NO PHONE"
    : (g->back_shift_active ? "BACK + KEY" : model_get_profile_name(state->profile));
  graphics_context_set_text_color(ctx, state->offline_hint
    ? GColorSunsetOrange
    : (g->back_shift_active ? GColorWhite : rim_amber));
  graphics_draw_text(ctx, title, fonts->font_lg,
                     GRect(g->center.x - 66, 16, 132, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  // Bottom Cardassian B+ Shift Toggle capsule when BACK chords are enabled
  if (g->back_chords_enabled && state->open_submenu_slot < 0) {
    GRect br = g->back_shift_btn;
    int rad = br.size.h / 2;
    if (g->back_shift_active) {
      graphics_context_set_fill_color(ctx, rim_amber);
      graphics_fill_rect(ctx, br, rad, GCornersAll);
      graphics_context_set_text_color(ctx, GColorBlack);
      graphics_draw_text(ctx, "B+ ON", fonts->font_sm,
                         GRect(br.origin.x, br.origin.y + 3, br.size.w, 16),
                         GTextOverflowModeFill, GTextAlignmentCenter, NULL);
    } else {
      GColor rim = model_profile_has_any_back_chord(state->profile) ? rim_amber : rim_slate;
      graphics_context_set_fill_color(ctx, GColorBlack);
      graphics_fill_rect(ctx, br, rad, GCornersAll);
      graphics_context_set_stroke_color(ctx, rim);
      graphics_context_set_stroke_width(ctx, 1);
      graphics_draw_round_rect(ctx, br, rad);
      graphics_context_set_text_color(ctx, rim);
      graphics_draw_text(ctx, "B+", fonts->font_sm,
                         GRect(br.origin.x, br.origin.y + 3, br.size.w, 16),
                         GTextOverflowModeFill, GTextAlignmentCenter, NULL);
    }
  }
}

static void draw_round_pod_content(GContext *ctx, GRect r, const LauncherItem *item,
                                   GColor fill, GColor ink, const LayoutFonts *fonts) {
  DisplayMode mode = (DisplayMode)item->display_mode;
  bool has_label = item->label[0] != '\0';
  if (!has_label && mode == DISPLAY_LABEL_ONLY) mode = DISPLAY_ICON_ONLY;

  graphics_context_set_text_color(ctx, ink);
  GPoint ctr = GPoint(r.origin.x + r.size.w / 2, r.origin.y + r.size.h / 2);

  if (mode == DISPLAY_ICON_ONLY) {
    icons_draw(ctx, item->icon_id, ctr, r.size.h < 36 ? 16 : 22, ink, fill);
  } else if (mode == DISPLAY_LABEL_ONLY) {
    GFont f = (r.size.w < 74) ? fonts->font_sm : fonts->font_md;
    int fh = (r.size.w < 74) ? 15 : 19;
    graphics_draw_text(ctx, item->label, f,
                       GRect(r.origin.x + 5, ctr.y - fh / 2 - 1, r.size.w - 10, fh + 4),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  } else if (r.size.w >= 86) {
    // Pill-pod: icon on left, crisp label on right
    GFont f = (r.size.w < 100) ? fonts->font_sm : fonts->font_md;
    int fh = (r.size.w < 100) ? 15 : 19;
    icons_draw(ctx, item->icon_id, GPoint(r.origin.x + 17, ctr.y), 18, ink, fill);
    graphics_draw_text(ctx, item->label, f,
                       GRect(r.origin.x + 30, ctr.y - fh / 2 - 1, r.size.w - 36, fh + 4),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  } else if (r.size.h <= 36) {
    // Compact chord pill (60x32): small icon on left + short label
    icons_draw(ctx, item->icon_id, GPoint(r.origin.x + 13, ctr.y), 13, ink, fill);
    graphics_draw_text(ctx, item->label, fonts->font_sm,
                       GRect(r.origin.x + 22, ctr.y - 8, r.size.w - 25, 16),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  } else {
    // Compact circular pod: icon cleanly above label inside circular rim
    icons_draw(ctx, item->icon_id, GPoint(ctr.x, ctr.y - 8), 15, ink, fill);
    graphics_draw_text(ctx, item->label, fonts->font_sm,
                       GRect(r.origin.x + 5, ctr.y + 1, r.size.w - 10, 15),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }
}

static void draw_ds9_connector(GContext *ctx, GRect parent_a, GRect parent_b,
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

  graphics_draw_line(ctx, GPoint(xa, ya), GPoint(trunk_x, ya));
  graphics_draw_line(ctx, GPoint(xb, yb), GPoint(trunk_x, yb));
  graphics_draw_line(ctx, GPoint(trunk_x, ya), GPoint(trunk_x, yb));
  graphics_draw_line(ctx, GPoint(trunk_x, yc), GPoint(xc, yc));
  graphics_fill_circle(ctx, GPoint(trunk_x, yc), 3);
}

static void draw_ds9_chord_flowchart(GContext *ctx, const Ds9Geom *g,
                                     const LayoutState *state, const LayoutFonts *fonts,
                                     bool submenu_active) {
  if (!g->any_chord_visible) return;

  static const char *chord_tags[3] = { "U+D", "U+S", "S+D" };
  static const SlotId chord_ids[3] = {
    SLOT_COMBO_UP_DOWN, SLOT_COMBO_UP_SELECT, SLOT_COMBO_SELECT_DOWN
  };

  // Pass 1: Cardassian flowchart connector traces from right base buttons leftward to chord pills
  for (int i = 0; i < 3; i++) {
    SlotId sid = chord_ids[i];
    GRect cr = g->slot_rects[sid];
    if (cr.size.w <= 0) continue;

    const LauncherSlot *sl = model_get_slot(state->profile, sid);
    bool assigned = (sl && sl->kind != SLOT_KIND_NONE);
    GColor trace_col = submenu_active
      ? GColorDarkGray
      : (assigned ? layout_palette_color((PaletteColorId)sl->header.color_id, true)
                  : layout_palette_color(PAL_SLATE, true));

    if (sid == SLOT_COMBO_UP_DOWN) {
      draw_ds9_connector(ctx, g->slot_rects[SLOT_UP], g->slot_rects[SLOT_DOWN],
                         cr, g->trunk_far_x, -7, 7, trace_col);
    } else if (sid == SLOT_COMBO_UP_SELECT) {
      draw_ds9_connector(ctx, g->slot_rects[SLOT_UP], g->slot_rects[SLOT_SELECT],
                         cr, g->trunk_near_x, 7, -7, trace_col);
    } else {
      draw_ds9_connector(ctx, g->slot_rects[SLOT_SELECT], g->slot_rects[SLOT_DOWN],
                         cr, g->trunk_near_x, 7, -7, trace_col);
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
      GColor rim = submenu_active ? GColorDarkGray : layout_palette_color(PAL_SLATE, true);
      graphics_context_set_fill_color(ctx, GColorBlack);
      graphics_fill_rect(ctx, cr, cr.size.h / 2, GCornersAll);
      graphics_context_set_stroke_color(ctx, rim);
      graphics_context_set_stroke_width(ctx, 2);
      graphics_draw_round_rect(ctx, cr, cr.size.h / 2);
      if (!submenu_active) {
        char buf[10];
        snprintf(buf, sizeof(buf), "+ %s", chord_tags[i]);
        graphics_context_set_text_color(ctx, rim);
        graphics_draw_text(ctx, buf, fonts->font_sm,
                           GRect(cr.origin.x + 4, cr.origin.y + (cr.size.h - 15) / 2 - 1,
                                 cr.size.w - 8, 16),
                           GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
      }
      continue;
    }

    GColor fill = flashed ? GColorWhite : layout_palette_color((PaletteColorId)sl->header.color_id, true);
    if (submenu_active) fill = GColorDarkGray;
    GColor ink = layout_ink_for_fill(fill);

    if (sl->kind == SLOT_KIND_SUBMENU) {
      int rad = cr.size.h / 2;
      GPoint ctr = GPoint(cr.origin.x + cr.size.w / 2, cr.origin.y + cr.size.h / 2);
      graphics_context_set_fill_color(ctx, fill);
      graphics_fill_circle(ctx, ctr, rad);
      graphics_context_set_stroke_color(ctx, ink);
      graphics_context_set_stroke_width(ctx, 1);
      graphics_draw_circle(ctx, ctr, rad - 3);
      icons_draw(ctx, sl->header.icon_id, ctr, rad * 2 - 10, ink, fill);
    } else {
      graphics_context_set_fill_color(ctx, fill);
      graphics_fill_rect(ctx, cr, cr.size.h / 2, GCornersAll);
      draw_round_pod_content(ctx, cr, &sl->header, fill, ink, fonts);
    }
  }
}

static void draw_ds9_back_chord_pods(GContext *ctx, const Ds9Geom *g,
                                     const LayoutState *state, const LayoutFonts *fonts,
                                     bool submenu_active) {
  if (!g->back_chords_enabled || g->back_shift_active || !g->any_back_chord_visible) return;

  static const char *btags[3] = { "B+U", "B+S", "B+D" };
  GPoint bctr = g->slot_centers[SLOT_BACK];

  // Pass 1: Cardassian radial traces from BACK pod outward to resting B+U / B+S / B+D pods
  for (int i = 0; i < 3; i++) {
    SlotId sid = (SlotId)(SLOT_COMBO_BACK_UP + i);
    GRect r = g->slot_rects[sid];
    if (r.size.w <= 0) continue;

    const LauncherSlot *sl = model_get_slot(state->profile, sid);
    bool assigned = (sl && sl->kind != SLOT_KIND_NONE);
    GColor trace_col = submenu_active
      ? GColorDarkGray
      : (assigned ? layout_palette_color((PaletteColorId)sl->header.color_id, true)
                  : layout_palette_color(PAL_SLATE, true));

    GPoint pctr = g->slot_centers[sid];
    graphics_context_set_stroke_color(ctx, trace_col);
    graphics_context_set_stroke_width(ctx, 2);
    graphics_draw_line(ctx, bctr, pctr);
  }

  // Pass 2: Circular micro-pods
  for (int i = 0; i < 3; i++) {
    SlotId sid = (SlotId)(SLOT_COMBO_BACK_UP + i);
    GRect r = g->slot_rects[sid];
    if (r.size.w <= 0) continue;
    if (submenu_active && state->open_submenu_slot == (int8_t)sid) continue;

    GPoint ctr = g->slot_centers[sid];
    int rad = r.size.w / 2;
    const LauncherSlot *sl = model_get_slot(state->profile, sid);
    bool assigned = (sl && sl->kind != SLOT_KIND_NONE);
    bool flashed = (state->flash_slot == (int8_t)sid && state->flash_sub_idx < 0);

    if (!assigned) {
      GColor rim = submenu_active ? GColorDarkGray : layout_palette_color(PAL_SLATE, true);
      graphics_context_set_fill_color(ctx, GColorBlack);
      graphics_fill_circle(ctx, ctr, rad);
      graphics_context_set_stroke_color(ctx, rim);
      graphics_context_set_stroke_width(ctx, 1);
      graphics_draw_circle(ctx, ctr, rad);
      if (!submenu_active) {
        graphics_context_set_text_color(ctx, rim);
        graphics_draw_text(ctx, btags[i], fonts->font_sm,
                           GRect(ctr.x - rad, ctr.y - 8, rad * 2, 16),
                           GTextOverflowModeFill, GTextAlignmentCenter, NULL);
      }
      continue;
    }

    GColor fill = flashed ? GColorWhite : layout_palette_color((PaletteColorId)sl->header.color_id, true);
    if (submenu_active) fill = GColorDarkGray;
    GColor ink = layout_ink_for_fill(fill);

    graphics_context_set_fill_color(ctx, fill);
    graphics_fill_circle(ctx, ctr, rad);
    if (sl->kind == SLOT_KIND_SUBMENU) {
      graphics_context_set_stroke_color(ctx, ink);
      graphics_context_set_stroke_width(ctx, 1);
      graphics_draw_circle(ctx, ctr, rad - 3);
    }
    icons_draw(ctx, sl->header.icon_id, ctr, rad >= 17 ? 16 : 14, ink, fill);
  }
}

static void draw_ds9_back_shift_overlay(GContext *ctx, const Ds9Geom *g,
                                        const LayoutState *state, const LayoutFonts *fonts) {
  static const char *empty_tags[3] = { "+ BACK+UP", "+ BACK+SEL", "+ BACK+DN" };
  GColor bus_col = layout_palette_color(PAL_GOLD, true);
  GPoint bctr = g->slot_centers[SLOT_BACK];

  // Glowing Cardassian conduits fanning from BACK (9 o'clock) to the 3 full-width right pods
  for (int i = 0; i < 3; i++) {
    SlotId sid = (SlotId)(SLOT_COMBO_BACK_UP + i);
    GRect r = g->slot_rects[sid];
    int cy = r.origin.y + r.size.h / 2;
    int mid_x = bctr.x + 36;
    graphics_context_set_stroke_color(ctx, bus_col);
    graphics_context_set_fill_color(ctx, bus_col);
    graphics_context_set_stroke_width(ctx, 2);
    graphics_draw_line(ctx, GPoint(bctr.x + 20, bctr.y), GPoint(mid_x, bctr.y));
    graphics_draw_line(ctx, GPoint(mid_x, bctr.y), GPoint(mid_x, cy));
    graphics_draw_line(ctx, GPoint(mid_x, cy), GPoint(r.origin.x, cy));
    graphics_fill_circle(ctx, GPoint(mid_x, bctr.y), 3);
  }

  for (int i = 0; i < 3; i++) {
    SlotId sid = (SlotId)(SLOT_COMBO_BACK_UP + i);
    GRect r = g->slot_rects[sid];
    GPoint ctr = g->slot_centers[sid];
    const LauncherSlot *sl = model_get_slot(state->profile, sid);
    bool flashed = (state->flash_slot == (int8_t)sid && state->flash_sub_idx < 0);

    if (!sl || sl->kind == SLOT_KIND_NONE) {
      graphics_context_set_fill_color(ctx, GColorBlack);
      graphics_fill_rect(ctx, r, r.size.h / 2, GCornersAll);
      graphics_context_set_stroke_color(ctx, bus_col);
      graphics_context_set_stroke_width(ctx, 2);
      graphics_draw_round_rect(ctx, r, r.size.h / 2);
      graphics_context_set_text_color(ctx, bus_col);
      graphics_draw_text(ctx, empty_tags[i], fonts->font_md,
                         GRect(r.origin.x + 6, r.origin.y + (r.size.h - 19) / 2 - 1,
                               r.size.w - 12, 23),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
      continue;
    }

    GColor fill = flashed ? GColorWhite : layout_palette_color((PaletteColorId)sl->header.color_id, true);
    GColor ink = layout_ink_for_fill(fill);

    if (sl->kind == SLOT_KIND_SUBMENU) {
      int pr = g->pod_r;
      graphics_context_set_fill_color(ctx, fill);
      graphics_fill_circle(ctx, ctr, pr);
      graphics_context_set_stroke_color(ctx, ink);
      graphics_context_set_stroke_width(ctx, 2);
      graphics_draw_circle(ctx, ctr, pr - 4);
      if (sl->header.display_mode == DISPLAY_ICON_ONLY || !sl->header.label[0]) {
        icons_draw(ctx, sl->header.icon_id, ctr, 22, ink, fill);
      } else if (sl->header.display_mode == DISPLAY_LABEL_ONLY) {
        graphics_context_set_text_color(ctx, ink);
        graphics_draw_text(ctx, sl->header.label, fonts->font_sm,
                           GRect(ctr.x - pr + 4, ctr.y - 8, pr * 2 - 8, 16),
                           GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
      } else {
        icons_draw(ctx, sl->header.icon_id, GPoint(ctr.x, ctr.y - 7), 16, ink, fill);
        graphics_context_set_text_color(ctx, ink);
        graphics_draw_text(ctx, sl->header.label, fonts->font_sm,
                           GRect(ctr.x - pr + 4, ctr.y + 3, pr * 2 - 8, 16),
                           GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
      }
    } else {
      graphics_context_set_fill_color(ctx, fill);
      graphics_fill_rect(ctx, r, r.size.h / 2, GCornersAll);
      draw_round_pod_content(ctx, r, &sl->header, fill, ink, fonts);
    }
  }
}

void layout_draw(GContext *ctx, GRect bounds, const LayoutState *state, const LayoutFonts *fonts) {
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  Ds9Geom g;
  compute_ds9_geom(bounds, state, &g);

  draw_ds9_frame(ctx, bounds, &g, state, fonts);

  bool submenu_active = (state->open_submenu_slot >= 0);

  // Draw chord connectors & pods before primary pods
  draw_ds9_back_chord_pods(ctx, &g, state, fonts, submenu_active);
  if (!g.back_shift_active) {
    draw_ds9_chord_flowchart(ctx, &g, state, fonts, submenu_active);
  }

  // Draw primary slots (only SLOT_BACK when BACK shift overlay is active)
  int primary_limit = g.back_shift_active ? 1 : NUM_PRIMARY_SLOTS;
  for (int s = 0; s < primary_limit; s++) {
    const LauncherSlot *sl = model_get_slot(state->profile, (SlotId)s);
    GPoint ctr = g.slot_centers[s];
    GRect r = g.slot_rects[s];

    if (submenu_active && state->open_submenu_slot == s) {
      continue;
    }

    bool flashed = (state->flash_slot == s && state->flash_sub_idx < 0);

    if (s == SLOT_BACK && g.back_shift_active) {
      GColor active_col = layout_palette_color(PAL_GOLD, true);
      graphics_context_set_fill_color(ctx, active_col);
      graphics_fill_circle(ctx, ctr, 20);
      graphics_context_set_stroke_color(ctx, GColorWhite);
      graphics_context_set_stroke_width(ctx, 2);
      graphics_draw_circle(ctx, ctr, 20);
      graphics_context_set_text_color(ctx, GColorBlack);
      graphics_draw_text(ctx, "B+", fonts->font_md,
                         GRect(ctr.x - 18, ctr.y - 10, 36, 20),
                         GTextOverflowModeFill, GTextAlignmentCenter, NULL);
      continue;
    }

    if (!sl || sl->kind == SLOT_KIND_NONE) {
      if (s == SLOT_BACK) {
        int br = r.size.w / 2;
        if (br < 15) br = 15;
        if (br > 17) br = 17;
        graphics_context_set_fill_color(ctx, GColorBlack);
        graphics_fill_circle(ctx, ctr, br);
        graphics_context_set_stroke_color(ctx, GColorDarkGray);
        graphics_context_set_stroke_width(ctx, 2);
        graphics_draw_circle(ctx, ctr, br);
        icons_draw(ctx, ICON_BACK, ctr, 13, GColorLightGray, GColorBlack);
      } else {
        GColor rim = submenu_active ? GColorDarkGray : layout_palette_color(PAL_SLATE, true);
        graphics_context_set_fill_color(ctx, GColorBlack);
        graphics_fill_rect(ctx, r, r.size.h / 2, GCornersAll);
        graphics_context_set_stroke_color(ctx, rim);
        graphics_context_set_stroke_width(ctx, 2);
        graphics_draw_round_rect(ctx, r, r.size.h / 2);
        if (!submenu_active) {
          graphics_context_set_text_color(ctx, rim);
          GFont f = (r.size.w < 96) ? fonts->font_sm : fonts->font_md;
          int fh = (r.size.w < 96) ? 15 : 19;
          graphics_draw_text(ctx, "+ ASSIGN", f,
                             GRect(r.origin.x + 6, r.origin.y + (r.size.h - fh) / 2 - 1,
                                   r.size.w - 12, fh + 4),
                             GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
        }
      }
      continue;
    }

    GColor fill = flashed ? GColorWhite : layout_palette_color((PaletteColorId)sl->header.color_id, true);
    if (submenu_active) fill = GColorDarkGray;
    GColor ink = layout_ink_for_fill(fill);

    if (sl->kind == SLOT_KIND_SUBMENU) {
      int pr = (s == SLOT_BACK && (g.any_chord_visible || g.any_back_chord_visible))
                 ? (r.size.w / 2)
                 : g.pod_r;
      graphics_context_set_fill_color(ctx, fill);
      graphics_fill_circle(ctx, ctr, pr);
      graphics_context_set_stroke_color(ctx, ink);
      graphics_context_set_stroke_width(ctx, 2);
      graphics_draw_circle(ctx, ctr, pr - 4);

      if (pr < 22 || sl->header.display_mode == DISPLAY_ICON_ONLY || !sl->header.label[0]) {
        icons_draw(ctx, sl->header.icon_id, ctr, pr < 22 ? 16 : 22, ink, fill);
      } else if (sl->header.display_mode == DISPLAY_LABEL_ONLY) {
        graphics_context_set_text_color(ctx, ink);
        graphics_draw_text(ctx, sl->header.label, fonts->font_sm,
                           GRect(ctr.x - pr + 4, ctr.y - 8, pr * 2 - 8, 16),
                           GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
      } else {
        icons_draw(ctx, sl->header.icon_id, GPoint(ctr.x, ctr.y - 7), 16, ink, fill);
        graphics_context_set_text_color(ctx, ink);
        graphics_draw_text(ctx, sl->header.label, fonts->font_sm,
                           GRect(ctr.x - pr + 4, ctr.y + 3, pr * 2 - 8, 16),
                           GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
      }
    } else {
      int rad = r.size.h / 2;
      graphics_context_set_fill_color(ctx, fill);
      graphics_fill_rect(ctx, r, rad, GCornersAll);
      draw_round_pod_content(ctx, r, &sl->header, fill, ink, fonts);
    }
  }

  // Live BACK+KEY shift layer overlay
  if (g.back_shift_active) {
    draw_ds9_back_shift_overlay(ctx, &g, state, fonts);
  }

  // Animated DS9 Submenu Overlay: Circle organically sweeping open into a curved radial arc-pill!
  if (submenu_active) {
    SlotId sid = (SlotId)state->open_submenu_slot;
    const LauncherSlot *sl = model_get_slot(state->profile, sid);
    if (sl && sl->kind == SLOT_KIND_SUBMENU) {
      int start_deg = 0, end_deg = 0, anchor_deg = 90;
      submenu_arc_angles(sid, state->submenu_progress, &start_deg, &end_deg, &anchor_deg);

      int outer_r = g.arc_mid_r + g.arc_thick / 2;
      GRect arc_rect = GRect(g.center.x - outer_r, g.center.y - outer_r,
                             outer_r * 2, outer_r * 2);
      GRect halo_rect = grect_inset(arc_rect, GEdgeInsets(-3));
      int cap_r = g.arc_thick / 2;

      GColor pill_bg = layout_palette_color((PaletteColorId)sl->header.color_id, true);
      GColor pill_ink = layout_ink_for_fill(pill_bg);

      GPoint start_cap = polar_point(g.center, g.arc_mid_r, deg_to_trig(start_deg));
      GPoint end_cap = polar_point(g.center, g.arc_mid_r, deg_to_trig(end_deg));

      graphics_context_set_fill_color(ctx, GColorBlack);
      if (end_deg > start_deg) {
        graphics_fill_radial(ctx, halo_rect, GOvalScaleModeFitCircle, g.arc_thick + 6,
                             deg_to_trig(start_deg), deg_to_trig(end_deg));
      }
      graphics_fill_circle(ctx, start_cap, cap_r + 3);
      graphics_fill_circle(ctx, end_cap, cap_r + 3);

      graphics_context_set_fill_color(ctx, pill_bg);
      if (end_deg > start_deg) {
        graphics_fill_radial(ctx, arc_rect, GOvalScaleModeFitCircle, g.arc_thick,
                             deg_to_trig(start_deg), deg_to_trig(end_deg));
      }
      graphics_fill_circle(ctx, start_cap, cap_r);
      graphics_fill_circle(ctx, end_cap, cap_r);

      // Center hub badge
      graphics_context_set_fill_color(ctx, GColorBlack);
      graphics_fill_circle(ctx, g.center, 33);
      graphics_context_set_stroke_color(ctx, pill_bg);
      graphics_context_set_stroke_width(ctx, 1);
      graphics_draw_circle(ctx, g.center, 33);
      graphics_context_set_text_color(ctx, pill_bg);
      graphics_draw_text(ctx, sl->header.label[0] ? sl->header.label : "SUBMENU", fonts->font_sm,
                         GRect(g.center.x - 30, g.center.y - 8, 60, 16),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

      int count = sl->sub_count;
      if (count < 1) count = 1;
      if (count > MAX_SUB_ITEMS) count = MAX_SUB_ITEMS;

      if (state->submenu_progress > (ANIMATION_NORMALIZED_MAX * 35) / 100) {
        int span = end_deg - start_deg;
        for (int i = 0; i < count; i++) {
          int item_deg;
          if (sid == SLOT_BACK) {
            item_deg = (count == 1) ? (start_deg + span / 2) :
                       (end_deg - (span * i) / (count - 1));
          } else {
            item_deg = (count == 1) ? (start_deg + span / 2) :
                       (start_deg + (span * i) / (count - 1));
          }
          GPoint ictr = polar_point(g.center, g.arc_mid_r, deg_to_trig(item_deg));

          bool flashed = (state->flash_slot == sid && state->flash_sub_idx == i);
          bool empty_sub = (sl->subs[i].label[0] == '\0' && sl->subs[i].builtin_target == BUILTIN_NONE);
          int node_r = cap_r - 4;

          if (empty_sub) {
            graphics_context_set_fill_color(ctx, GColorBlack);
            graphics_fill_circle(ctx, ictr, node_r);
            graphics_context_set_stroke_color(ctx, GColorWhite);
            graphics_context_set_stroke_width(ctx, 1);
            graphics_draw_circle(ctx, ictr, node_r);
            graphics_context_set_text_color(ctx, GColorWhite);
            graphics_draw_text(ctx, "+", fonts->font_md,
                               GRect(ictr.x - node_r, ictr.y - 10, node_r * 2, 22),
                               GTextOverflowModeFill, GTextAlignmentCenter, NULL);
          } else {
            GColor item_col = flashed ? GColorWhite :
              layout_palette_color((PaletteColorId)sl->subs[i].color_id, true);
            GColor item_ink = layout_ink_for_fill(item_col);

            graphics_context_set_fill_color(ctx, item_col);
            graphics_fill_circle(ctx, ictr, node_r);
            graphics_context_set_stroke_color(ctx, GColorBlack);
            graphics_context_set_stroke_width(ctx, 1);
            graphics_draw_circle(ctx, ictr, node_r);

            GRect node_rect = GRect(ictr.x - node_r, ictr.y - node_r, node_r * 2, node_r * 2);
            draw_round_pod_content(ctx, node_rect, &sl->subs[i], item_col, item_ink, fonts);
          }
        }
      } else {
        GPoint actr = polar_point(g.center, g.arc_mid_r, deg_to_trig(anchor_deg));
        icons_draw(ctx, sl->header.icon_id, actr, 22, pill_ink, pill_bg);
      }
    }
  }
}

static int point_angle_deg(GPoint center, GPoint pt) {
  int32_t ang = atan2_lookup(pt.x - center.x, center.y - pt.y);
  int deg = (int)((ang * 360L) / TRIG_MAX_ANGLE);
  while (deg < 0) deg += 360;
  return deg % 360;
}

HitResult layout_hit_test(GRect bounds, const LayoutState *state, GPoint pt) {
  HitResult res = { .kind = HIT_NONE, .slot = SLOT_BACK, .sub_idx = 0 };
  Ds9Geom g;
  compute_ds9_geom(bounds, state, &g);

  if (state->open_submenu_slot >= 0) {
    SlotId sid = (SlotId)state->open_submenu_slot;
    const LauncherSlot *sl = model_get_slot(state->profile, sid);
    int start_deg = 0, end_deg = 0, anchor_deg = 90;
    submenu_arc_angles(sid, ANIMATION_NORMALIZED_MAX, &start_deg, &end_deg, &anchor_deg);

    int dx = pt.x - g.center.x;
    int dy = pt.y - g.center.y;
    int dist_sq = dx * dx + dy * dy;
    int r_min = g.arc_mid_r - g.arc_thick / 2 - 10;
    int r_max = g.arc_mid_r + g.arc_thick / 2 + 12;
    if (dist_sq < r_min * r_min || dist_sq > r_max * r_max) {
      res.kind = HIT_DISMISS_SUBMENU;
      return res;
    }

    int deg = point_angle_deg(g.center, pt);
    if (deg < start_deg - 16 || deg > end_deg + 16) {
      res.kind = HIT_DISMISS_SUBMENU;
      return res;
    }

    int count = (sl && sl->sub_count > 0) ? sl->sub_count : 1;
    if (count > MAX_SUB_ITEMS) count = MAX_SUB_ITEMS;
    int span = end_deg - start_deg;
    int best_idx = 0;
    int best_diff = 999;
    for (int i = 0; i < count; i++) {
      int item_deg = (sid == SLOT_BACK)
        ? ((count == 1) ? (start_deg + span / 2) : (end_deg - (span * i) / (count - 1)))
        : ((count == 1) ? (start_deg + span / 2) : (start_deg + (span * i) / (count - 1)));
      int diff = deg - item_deg;
      if (diff < 0) diff = -diff;
      if (diff < best_diff) {
        best_diff = diff;
        best_idx = i;
      }
    }

    res.kind = HIT_SUB_ITEM;
    res.slot = sid;
    res.sub_idx = (uint8_t)best_idx;
    return res;
  }

  // Test bottom Cardassian B+ Shift Toggle capsule
  if (g.back_shift_btn.size.w > 0) {
    GRect br = grect_inset(g.back_shift_btn, GEdgeInsets(-4));
    if (grect_contains_point(&br, &pt)) {
      res.kind = HIT_BACK_SHIFT_TOGGLE;
      return res;
    }
  }

  // When BACK shift view is active, hit-test BACK + the 3 full-width BACK+KEY pods
  if (g.back_shift_active) {
    GRect bkr = grect_inset(g.slot_rects[SLOT_BACK], GEdgeInsets(-4));
    if (grect_contains_point(&bkr, &pt)) {
      res.kind = HIT_SLOT;
      res.slot = SLOT_BACK;
      return res;
    }
    for (int i = 0; i < 3; i++) {
      SlotId sid = (SlotId)(SLOT_COMBO_BACK_UP + i);
      GRect r = grect_inset(g.slot_rects[sid], GEdgeInsets(-4));
      if (r.size.w > 0 && grect_contains_point(&r, &pt)) {
        res.kind = HIT_SLOT;
        res.slot = sid;
        return res;
      }
    }
    return res;
  }

  // Test primary pods
  for (int s = 0; s < NUM_PRIMARY_SLOTS; s++) {
    GRect r = grect_inset(g.slot_rects[s], GEdgeInsets(-4));
    if (grect_contains_point(&r, &pt)) {
      res.kind = HIT_SLOT;
      res.slot = (SlotId)s;
      return res;
    }
  }

  // Test visible chord pods (right-side flowchart + resting BACK micro-pods)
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

#endif // PBL_ROUND
