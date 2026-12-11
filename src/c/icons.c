#include "icons.h"
#include <string.h>

static CustomIconRecord s_custom_icons[MAX_CUSTOM_ICONS];

void icons_init(void) {
  memset(s_custom_icons, 0, sizeof(s_custom_icons));
  for (int i = 0; i < MAX_CUSTOM_ICONS; i++) {
    uint32_t key = PERSIST_KEY_ICON_BASE + i;
    if (persist_exists(key)) {
      int n = persist_read_data(key, &s_custom_icons[i], sizeof(CustomIconRecord));
      if (n != (int)sizeof(CustomIconRecord) || !s_custom_icons[i].valid) {
        memset(&s_custom_icons[i], 0, sizeof(CustomIconRecord));
      }
    }
  }
}

void icons_clear_all(void) {
  memset(s_custom_icons, 0, sizeof(s_custom_icons));
  for (int i = 0; i < MAX_CUSTOM_ICONS; i++) {
    persist_delete(PERSIST_KEY_ICON_BASE + i);
  }
}

bool icons_store_custom(uint8_t idx, uint8_t width, uint8_t height, uint8_t bpp,
                        const uint8_t *payload, size_t payload_len) {
  if (idx >= MAX_CUSTOM_ICONS) return false;
  if (width == 0 || height == 0 || width > 24 || height > 24) return false;
  if (bpp != 1 && bpp != 4) return false;

  CustomIconRecord *rec = &s_custom_icons[idx];
  memset(rec, 0, sizeof(*rec));
  rec->width = width;
  rec->height = height;
  rec->bpp = bpp;

  if (bpp == 1) {
    size_t row_bytes = (width + 7) / 8;
    size_t needed = row_bytes * height;
    if (needed > CUSTOM_ICON_MAX_PIXELS || payload_len < needed) return false;
    memcpy(rec->pixels, payload, needed);
  } else {
    // Payload: 16 palette bytes + packed 4-bpp pixels (2 pixels per byte, high nibble first)
    size_t row_bytes = (width + 1) / 2;
    size_t pix_bytes = row_bytes * height;
    if (pix_bytes > CUSTOM_ICON_MAX_PIXELS ||
        payload_len < CUSTOM_ICON_PALETTE_SIZE + pix_bytes) {
      return false;
    }
    memcpy(rec->palette, payload, CUSTOM_ICON_PALETTE_SIZE);
    memcpy(rec->pixels, payload + CUSTOM_ICON_PALETTE_SIZE, pix_bytes);
  }

  rec->valid = 1;
  persist_write_data(PERSIST_KEY_ICON_BASE + idx, rec, sizeof(CustomIconRecord));
  return true;
}

static bool draw_custom_icon(GContext *ctx, uint8_t idx, GPoint center, int max_size, GColor ink) {
  if (idx >= MAX_CUSTOM_ICONS) return false;
  const CustomIconRecord *rec = &s_custom_icons[idx];
  if (!rec->valid || rec->width == 0 || rec->height == 0) return false;

  int draw_w = rec->width;
  int draw_h = rec->height;
  if (max_size > 0 && draw_w > max_size + 2) {
    draw_w = max_size;
    draw_h = (rec->height * max_size) / rec->width;
    if (draw_h < 1) draw_h = 1;
  }

  int x0 = center.x - draw_w / 2;
  int y0 = center.y - draw_h / 2;

  if (rec->bpp == 1) {
    int row_bytes = (rec->width + 7) / 8;
    graphics_context_set_stroke_color(ctx, ink);
    for (int dy = 0; dy < draw_h; dy++) {
      int sy = (dy * rec->height) / draw_h;
      const uint8_t *row = rec->pixels + sy * row_bytes;
      for (int dx = 0; dx < draw_w; dx++) {
        int sx = (dx * rec->width) / draw_w;
        if (row[sx >> 3] & (0x80 >> (sx & 7))) {
          graphics_draw_pixel(ctx, GPoint(x0 + dx, y0 + dy));
        }
      }
    }
    return true;
  }

  // 4-bpp palettized bitmap (index 0 = transparent)
  int row_bytes = (rec->width + 1) / 2;
  for (int dy = 0; dy < draw_h; dy++) {
    int sy = (dy * rec->height) / draw_h;
    const uint8_t *row = rec->pixels + sy * row_bytes;
    for (int dx = 0; dx < draw_w; dx++) {
      int sx = (dx * rec->width) / draw_w;
      uint8_t packed = row[sx >> 1];
      uint8_t ci = (sx & 1) ? (packed & 0x0F) : (packed >> 4);
      if (ci == 0) continue;
      uint8_t argb = rec->palette[ci];
#if defined(PBL_COLOR)
      GColor c = (GColor){ .argb = argb };
      if (c.a == 0) continue;
      graphics_context_set_stroke_color(ctx, c);
      graphics_draw_pixel(ctx, GPoint(x0 + dx, y0 + dy));
#else
      // On B&W (flint), threshold luminance against ink
      int r = (argb >> 4) & 3;
      int g = (argb >> 2) & 3;
      int b = argb & 3;
      int lum = r * 3 + g * 5 + b * 2;
      if (lum >= 8) {
        graphics_context_set_stroke_color(ctx, ink);
        graphics_draw_pixel(ctx, GPoint(x0 + dx, y0 + dy));
      }
#endif
    }
  }
  return true;
}

static void draw_builtin_icon(GContext *ctx, uint8_t icon_id, GPoint c, int size,
                              GColor ink, GColor bg) {
  int r = size / 2;
  if (r < 5) r = 5;
  int sw = (size >= 20) ? 2 : 1;

  graphics_context_set_stroke_color(ctx, ink);
  graphics_context_set_fill_color(ctx, ink);
  graphics_context_set_stroke_width(ctx, sw);

  switch ((BuiltinIconId)icon_id) {
    case ICON_ALARMS: {
      // Bell dome + base + top nub + clapper
      graphics_fill_circle(ctx, GPoint(c.x, c.y - r / 5), r * 5 / 9);
      graphics_fill_rect(ctx, GRect(c.x - r * 5 / 9, c.y - r / 5, r * 10 / 9 + 1, r * 3 / 5),
                         0, GCornerNone);
      graphics_fill_rect(ctx, GRect(c.x - r * 3 / 4, c.y + r * 2 / 5, r * 3 / 2 + 1, 2),
                         1, GCornersAll);
      graphics_fill_circle(ctx, GPoint(c.x, c.y - r * 4 / 5), 2);
      graphics_fill_circle(ctx, GPoint(c.x, c.y + r * 3 / 4), 2);
      break;
    }

    case ICON_WEATHER: {
      // Sun upper-left + cloud lower-right
      GPoint sun = GPoint(c.x - r / 4, c.y - r / 4);
      graphics_fill_circle(ctx, sun, r / 3);
      graphics_context_set_stroke_width(ctx, 1);
      for (int i = 0; i < 8; i++) {
        int32_t ang = (TRIG_MAX_ANGLE * i) / 8;
        GPoint p1 = GPoint(sun.x + sin_lookup(ang) * (r / 2) / TRIG_MAX_RATIO,
                           sun.y - cos_lookup(ang) * (r / 2) / TRIG_MAX_RATIO);
        GPoint p2 = GPoint(sun.x + sin_lookup(ang) * (r * 3 / 4) / TRIG_MAX_RATIO,
                           sun.y - cos_lookup(ang) * (r * 3 / 4) / TRIG_MAX_RATIO);
        graphics_draw_line(ctx, p1, p2);
      }
      // Cloud foreground
      graphics_fill_circle(ctx, GPoint(c.x + r / 6, c.y + r / 6), r / 3);
      graphics_fill_circle(ctx, GPoint(c.x + r / 2, c.y + r / 3), r / 4);
      graphics_fill_circle(ctx, GPoint(c.x - r / 6, c.y + r / 3), r / 4);
      graphics_fill_rect(ctx, GRect(c.x - r / 6, c.y + r / 4, r * 2 / 3 + 1, r / 3 + 1),
                         2, GCornersAll);
      break;
    }

    case ICON_HEALTH: {
      // Crisp heart + inner ECG pulse cutout
      int hr = r * 4 / 9;
      graphics_fill_circle(ctx, GPoint(c.x - hr + 1, c.y - r / 5), hr);
      graphics_fill_circle(ctx, GPoint(c.x + hr - 1, c.y - r / 5), hr);
      GPoint tri[3] = {
        GPoint(c.x - r * 4 / 5, c.y - r / 10),
        GPoint(c.x + r * 4 / 5, c.y - r / 10),
        GPoint(c.x, c.y + r * 4 / 5),
      };
      GPathInfo pi = { .num_points = 3, .points = tri };
      GPath *path = gpath_create(&pi);
      if (path) {
        gpath_draw_filled(ctx, path);
        gpath_destroy(path);
      }
      break;
    }

    case ICON_WORKOUT: {
      // Dynamic bolt / energy chevron
      graphics_context_set_stroke_width(ctx, sw + 1);
      graphics_draw_line(ctx, GPoint(c.x + r / 4, c.y - r * 3 / 4), GPoint(c.x - r / 3, c.y + 1));
      graphics_draw_line(ctx, GPoint(c.x - r / 3, c.y + 1), GPoint(c.x + r / 3, c.y - 1));
      graphics_draw_line(ctx, GPoint(c.x + r / 3, c.y - 1), GPoint(c.x - r / 4, c.y + r * 3 / 4));
      break;
    }

    case ICON_MUSIC: {
      // Beamed double eighth note
      int nx1 = c.x - r / 2;
      int nx2 = c.x + r / 2;
      graphics_fill_circle(ctx, GPoint(nx1, c.y + r / 2), r / 4);
      graphics_fill_circle(ctx, GPoint(nx2, c.y + r / 3), r / 4);
      graphics_draw_line(ctx, GPoint(nx1 + r / 5, c.y + r / 2), GPoint(nx1 + r / 5, c.y - r / 2));
      graphics_draw_line(ctx, GPoint(nx2 + r / 5, c.y + r / 3), GPoint(nx2 + r / 5, c.y - r * 2 / 3));
      graphics_context_set_stroke_width(ctx, sw + 1);
      graphics_draw_line(ctx, GPoint(nx1 + r / 5, c.y - r / 2), GPoint(nx2 + r / 5, c.y - r * 2 / 3));
      break;
    }

    case ICON_NOTIFICATIONS: {
      // Speech bubble
      graphics_fill_rect(ctx, GRect(c.x - r * 3 / 4, c.y - r * 2 / 3, r * 3 / 2, r),
                         3, GCornersAll);
      GPoint tail[3] = {
        GPoint(c.x - r / 3, c.y + r / 4),
        GPoint(c.x + r / 6, c.y + r / 4),
        GPoint(c.x - r / 2, c.y + r * 3 / 4),
      };
      GPathInfo pi = { .num_points = 3, .points = tail };
      GPath *path = gpath_create(&pi);
      if (path) {
        gpath_draw_filled(ctx, path);
        gpath_destroy(path);
      }
      break;
    }

    case ICON_SETTINGS: {
      // Gear ring + teeth
      graphics_draw_circle(ctx, c, r / 2);
      for (int i = 0; i < 8; i++) {
        int32_t ang = (TRIG_MAX_ANGLE * i) / 8;
        GPoint p1 = GPoint(c.x + sin_lookup(ang) * (r / 2) / TRIG_MAX_RATIO,
                           c.y - cos_lookup(ang) * (r / 2) / TRIG_MAX_RATIO);
        GPoint p2 = GPoint(c.x + sin_lookup(ang) * (r * 7 / 8) / TRIG_MAX_RATIO,
                           c.y - cos_lookup(ang) * (r * 7 / 8) / TRIG_MAX_RATIO);
        graphics_draw_line(ctx, p1, p2);
      }
      break;
    }

    case ICON_TIMELINE: {
      // Vertical rail with 3 pinned cards
      int lx = c.x - r / 2;
      graphics_draw_line(ctx, GPoint(lx, c.y - r * 3 / 4), GPoint(lx, c.y + r * 3 / 4));
      for (int i = -1; i <= 1; i++) {
        int y = c.y + i * (r / 2);
        graphics_fill_circle(ctx, GPoint(lx, y), 2);
        graphics_fill_rect(ctx, GRect(lx + 4, y - 2, r, 4), 1, GCornersAll);
      }
      break;
    }

    case ICON_QUIET_TIME: {
      // Crescent moon (filled circle masked by bg circle)
      graphics_fill_circle(ctx, c, r * 3 / 4);
      graphics_context_set_fill_color(ctx, bg);
      graphics_fill_circle(ctx, GPoint(c.x + r / 3, c.y - r / 5), r * 3 / 5);
      break;
    }

    case ICON_AIRPLANE: {
      // Fuselage + swept wings + tail
      graphics_draw_line(ctx, GPoint(c.x, c.y - r * 3 / 4), GPoint(c.x, c.y + r * 3 / 4));
      graphics_draw_line(ctx, GPoint(c.x - r * 3 / 4, c.y + r / 6), GPoint(c.x, c.y - r / 4));
      graphics_draw_line(ctx, GPoint(c.x + r * 3 / 4, c.y + r / 6), GPoint(c.x, c.y - r / 4));
      graphics_draw_line(ctx, GPoint(c.x - r / 3, c.y + r * 2 / 3), GPoint(c.x + r / 3, c.y + r * 2 / 3));
      break;
    }

    case ICON_BACKLIGHT: {
      graphics_fill_circle(ctx, c, r / 3);
      for (int i = 0; i < 8; i++) {
        int32_t ang = (TRIG_MAX_ANGLE * i) / 8;
        GPoint p1 = GPoint(c.x + sin_lookup(ang) * (r * 5 / 9) / TRIG_MAX_RATIO,
                           c.y - cos_lookup(ang) * (r * 5 / 9) / TRIG_MAX_RATIO);
        GPoint p2 = GPoint(c.x + sin_lookup(ang) * (r * 7 / 8) / TRIG_MAX_RATIO,
                           c.y - cos_lookup(ang) * (r * 7 / 8) / TRIG_MAX_RATIO);
        graphics_draw_line(ctx, p1, p2);
      }
      break;
    }

    case ICON_TIMER: {
      // Stopwatch circle + top button + hand
      graphics_draw_circle(ctx, GPoint(c.x, c.y + 1), r * 2 / 3);
      graphics_draw_line(ctx, GPoint(c.x - r / 4, c.y - r * 3 / 4), GPoint(c.x + r / 4, c.y - r * 3 / 4));
      graphics_draw_line(ctx, GPoint(c.x, c.y + 1), GPoint(c.x + r / 3, c.y - r / 4));
      break;
    }

    case ICON_COMPASS: {
      graphics_draw_circle(ctx, c, r * 3 / 4);
      GPoint north[3] = {
        GPoint(c.x, c.y - r * 3 / 5),
        GPoint(c.x - r / 4, c.y),
        GPoint(c.x + r / 4, c.y),
      };
      GPathInfo pi = { .num_points = 3, .points = north };
      GPath *path = gpath_create(&pi);
      if (path) {
        gpath_draw_filled(ctx, path);
        gpath_destroy(path);
      }
      graphics_draw_line(ctx, GPoint(c.x, c.y), GPoint(c.x, c.y + r / 2));
      break;
    }

    case ICON_HOME: {
      // Roof + body
      graphics_draw_line(ctx, GPoint(c.x - r * 3 / 4, c.y), GPoint(c.x, c.y - r * 3 / 4));
      graphics_draw_line(ctx, GPoint(c.x + r * 3 / 4, c.y), GPoint(c.x, c.y - r * 3 / 4));
      graphics_fill_rect(ctx, GRect(c.x - r / 2, c.y, r + 1, r * 2 / 3), 0, GCornerNone);
      graphics_context_set_fill_color(ctx, bg);
      graphics_fill_rect(ctx, GRect(c.x - r / 6, c.y + r / 4, r / 3 + 1, r / 2), 0, GCornerNone);
      break;
    }

    case ICON_DELTA: {
      // Iconic Starfleet delta arrowhead
      GPoint pts[4] = {
        GPoint(c.x, c.y - r * 4 / 5),
        GPoint(c.x + r * 3 / 5, c.y + r * 4 / 5),
        GPoint(c.x, c.y + r / 5),
        GPoint(c.x - r * 3 / 5, c.y + r * 4 / 5),
      };
      GPathInfo pi = { .num_points = 4, .points = pts };
      GPath *path = gpath_create(&pi);
      if (path) {
        gpath_draw_filled(ctx, path);
        gpath_destroy(path);
      }
      break;
    }

    case ICON_SUBMENU: {
      // 3 horizontal pill dots indicating expandable submenu
      int d = r / 3;
      if (d < 2) d = 2;
      graphics_fill_circle(ctx, GPoint(c.x - r / 2, c.y), d);
      graphics_fill_circle(ctx, GPoint(c.x, c.y), d);
      graphics_fill_circle(ctx, GPoint(c.x + r / 2, c.y), d);
      break;
    }

    case ICON_BACK: {
      graphics_draw_line(ctx, GPoint(c.x + r / 2, c.y), GPoint(c.x - r / 2, c.y));
      graphics_draw_line(ctx, GPoint(c.x - r / 2, c.y), GPoint(c.x, c.y - r / 2));
      graphics_draw_line(ctx, GPoint(c.x - r / 2, c.y), GPoint(c.x, c.y + r / 2));
      break;
    }

    case ICON_TOUCH: {
      graphics_fill_circle(ctx, c, r / 4);
      graphics_context_set_stroke_width(ctx, 1);
      graphics_draw_circle(ctx, c, r / 2);
      graphics_draw_circle(ctx, c, r * 3 / 4);
      break;
    }

    case ICON_WATCHFACE: {
      graphics_draw_circle(ctx, c, r * 3 / 4);
      graphics_draw_line(ctx, c, GPoint(c.x, c.y - r / 2));
      graphics_draw_line(ctx, c, GPoint(c.x + r / 3, c.y + r / 5));
      break;
    }

    case ICON_GENERIC:
    default: {
      // 2x2 LCARS micro-grid
      int b = r / 2;
      graphics_fill_rect(ctx, GRect(c.x - b - 1, c.y - b - 1, b, b), 2, GCornersAll);
      graphics_fill_rect(ctx, GRect(c.x + 1, c.y - b - 1, b, b), 2, GCornersAll);
      graphics_fill_rect(ctx, GRect(c.x - b - 1, c.y + 1, b, b), 2, GCornersAll);
      graphics_fill_rect(ctx, GRect(c.x + 1, c.y + 1, b, b), 2, GCornersAll);
      break;
    }
  }
}

void icons_draw(GContext *ctx, uint8_t icon_id, GPoint center, int size, GColor ink, GColor bg) {
  if (icon_id >= CUSTOM_ICON_FLAG_BASE) {
    uint8_t custom_idx = icon_id - CUSTOM_ICON_FLAG_BASE;
    if (draw_custom_icon(ctx, custom_idx, center, size, ink)) {
      return;
    }
    icon_id = ICON_GENERIC;
  }
  draw_builtin_icon(ctx, icon_id, center, size, ink, bg);
}
