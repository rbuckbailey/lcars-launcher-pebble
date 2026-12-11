#include "assign_picker.h"
#include "layout.h"
#include <string.h>

typedef struct {
  BuiltinTarget target;
  uint8_t icon_id;
  PaletteColorId color_id;
  const char *title;
  const char *label;
  const char *subtitle;
} BuiltinChoice;

static const BuiltinChoice s_builtins[] = {
  { BUILTIN_ALARMS,          ICON_ALARMS,        PAL_GOLD,     "Alarms",          "ALARMS",   "System app" },
  { BUILTIN_WEATHER,         ICON_WEATHER,       PAL_AMBER,    "Weather",         "WEATHER",  "System app" },
  { BUILTIN_HEALTH,          ICON_HEALTH,        PAL_LAVENDER, "Health",          "HEALTH",   "System app" },
  { BUILTIN_WORKOUT,         ICON_WORKOUT,       PAL_CORAL,    "Workout",         "WORKOUT",  "System app" },
  { BUILTIN_MUSIC,           ICON_MUSIC,         PAL_MINT,     "Music",           "MUSIC",    "System app" },
  { BUILTIN_NOTIFICATIONS,   ICON_NOTIFICATIONS, PAL_SKY,      "Notifications",   "NOTIFS",   "System app" },
  { BUILTIN_SETTINGS,        ICON_SETTINGS,      PAL_PEACH,    "Settings",        "SETTINGS", "System app" },
  { BUILTIN_WATCHFACES,      ICON_WATCHFACE,     PAL_SLATE,    "Watchfaces",      "FACES",    "System app" },
  { BUILTIN_TIMELINE_FUTURE, ICON_TIMELINE,      PAL_SKY,      "Timeline Future", "TIMELINE", "Shortcut" },
  { BUILTIN_TIMELINE_PAST,   ICON_TIMELINE,      PAL_LAVENDER, "Timeline Past",   "PAST",     "Shortcut" },
  { BUILTIN_QUIET_TIME,      ICON_QUIET_TIME,    PAL_LAVENDER, "Quiet Time",      "QUIET",    "Toggle" },
  { BUILTIN_AIRPLANE,        ICON_AIRPLANE,      PAL_CORAL,    "Airplane Mode",   "AIRPLANE", "Toggle" },
  { BUILTIN_BACKLIGHT,       ICON_BACKLIGHT,     PAL_GOLD,     "Backlight",       "LIGHT",    "Toggle" },
  { BUILTIN_TOUCH_TOGGLE,    ICON_TOUCH,         PAL_SKY,      "Touch Input",     "TOUCH",    "Toggle" },
  { BUILTIN_CLEAR_NOTIFS,    ICON_NOTIFICATIONS, PAL_PEACH,    "Clear Notifs",    "CLEAR",    "Shortcut" },
  { BUILTIN_PREVIOUS_APP,    ICON_BACK,          PAL_SLATE,    "Previous App",    "BACK APP", "Navigation" },
};

#define NUM_BUILTINS ((int)(sizeof(s_builtins) / sizeof(s_builtins[0])))

#define PICKER_READY_DELAY_MS 220

static Window *s_window = NULL;
static MenuLayer *s_menu = NULL;
static AppTimer *s_ready_timer = NULL;
static bool s_picker_ready = false;

static void picker_ready_cb(void *data) {
  (void)data;
  s_ready_timer = NULL;
  s_picker_ready = true;
}

static LaunchProfile s_profile;
static SlotId s_slot;
static uint8_t s_sub_idx;
static bool s_show_clear = false;
static AssignCompleteCb s_on_complete = NULL;

static bool allow_submenu_option(void) {
  return s_sub_idx == SUB_IDX_DIRECT;
}

static PaletteColorId pick_slot_color(SlotId slot, uint8_t sub_idx) {
  static const PaletteColorId colors[7] = {
    PAL_CORAL, PAL_GOLD, PAL_PEACH, PAL_LAVENDER, PAL_SKY, PAL_MINT, PAL_AMBER
  };
  if (sub_idx != SUB_IDX_DIRECT) {
    return colors[(sub_idx + 1) % 7];
  }
  return colors[(unsigned)slot % 7];
}

// Section order:
//   [optional] Clear Assignment section (top of list when editing an assigned button)
//   [optional] Submenu section (1 row, top-level slots only)
//   [optional] Installed Apps section (catalog_count rows)
//   System Apps & Shortcuts section (NUM_BUILTINS rows)
static int section_clear(void) {
  return s_show_clear ? 0 : -1;
}

static int section_submenu(void) {
  if (!allow_submenu_option()) return -1;
  return s_show_clear ? 1 : 0;
}

static int section_catalog(void) {
  if (model_catalog_count() <= 0) return -1;
  int sec = 0;
  if (s_show_clear) sec++;
  if (allow_submenu_option()) sec++;
  return sec;
}

static int section_builtins(void) {
  int sec = 0;
  if (s_show_clear) sec++;
  if (allow_submenu_option()) sec++;
  if (model_catalog_count() > 0) sec++;
  return sec;
}

static uint16_t get_num_sections_cb(MenuLayer *menu, void *ctx) {
  (void)menu; (void)ctx;
  return (uint16_t)(section_builtins() + 1);
}

static uint16_t get_num_rows_cb(MenuLayer *menu, uint16_t section, void *ctx) {
  (void)menu; (void)ctx;
  if ((int)section == section_clear()) return 1;
  if ((int)section == section_submenu()) return 1;
  if ((int)section == section_catalog()) return (uint16_t)model_catalog_count();
  if ((int)section == section_builtins()) return (uint16_t)NUM_BUILTINS;
  return 0;
}

static int16_t get_header_height_cb(MenuLayer *menu, uint16_t section, void *ctx) {
  (void)menu; (void)section; (void)ctx;
  return MENU_CELL_BASIC_HEADER_HEIGHT;
}

static void draw_header_cb(GContext *ctx, const Layer *cell_layer, uint16_t section, void *data) {
  (void)data;
  const char *title = "SYSTEM & SHORTCUTS";
  if ((int)section == section_clear()) {
    title = "EDIT ASSIGNMENT";
  } else if ((int)section == section_submenu()) {
    title = "SUBMENU";
  } else if ((int)section == section_catalog()) {
    title = "INSTALLED APPS";
  }
#if defined(PBL_ROUND)
  GRect b = layer_get_bounds(cell_layer);
  graphics_context_set_text_color(ctx, layout_palette_color(PAL_PEACH, true));
  graphics_draw_text(ctx, title, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(b.origin.x, b.origin.y, b.size.w, b.size.h),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
#else
  menu_cell_basic_header_draw(ctx, cell_layer, title);
#endif
}

static void draw_row_cb(GContext *ctx, const Layer *cell_layer, MenuIndex *idx, void *data) {
  (void)data;
  if ((int)idx->section == section_clear()) {
    menu_cell_basic_draw(ctx, cell_layer, "Clear", "Unassign this button", NULL);
    return;
  }
  if ((int)idx->section == section_submenu()) {
    menu_cell_basic_draw(ctx, cell_layer, "+ Submenu Circle", "3 expandable slots", NULL);
    return;
  }
  if ((int)idx->section == section_catalog()) {
    const CatalogApp *app = model_catalog_get((int)idx->row);
    if (app) {
      menu_cell_basic_draw(ctx, cell_layer, app->name,
                           app->type == 1 ? "Watchface" : "Watchapp", NULL);
    }
    return;
  }
  if ((int)idx->section == section_builtins() && (int)idx->row < NUM_BUILTINS) {
    const BuiltinChoice *b = &s_builtins[idx->row];
    menu_cell_basic_draw(ctx, cell_layer, b->title, b->subtitle, NULL);
  }
}

static void select_click_cb(MenuLayer *menu, MenuIndex *idx, void *data) {
  (void)menu; (void)data;
  if (!s_picker_ready) return;
  AssignResult res;
  memset(&res, 0, sizeof(res));
  res.profile = s_profile;
  res.slot = s_slot;
  res.sub_idx = s_sub_idx;
  res.catalog_idx = 0xFF;
  res.builtin_target = BUILTIN_NONE;

  PaletteColorId col = pick_slot_color(s_slot, s_sub_idx);

  if ((int)idx->section == section_clear()) {
    res.kind = SLOT_KIND_NONE;
    if (s_sub_idx == SUB_IDX_DIRECT) {
      model_clear_slot(s_profile, s_slot);
    } else {
      model_clear_sub_item(s_profile, s_slot, s_sub_idx);
    }
  } else if ((int)idx->section == section_submenu()) {
    res.kind = SLOT_KIND_SUBMENU;
    model_assign_submenu(s_profile, s_slot, ICON_DELTA, col, "SUBMENU");
  } else if ((int)idx->section == section_catalog()) {
    const CatalogApp *app = model_catalog_get((int)idx->row);
    if (!app) return;
    res.kind = SLOT_KIND_ACTION;
    res.catalog_idx = (uint8_t)idx->row;
    uint8_t ic = (app->type == 1) ? ICON_WATCHFACE : ICON_GENERIC;
    if (s_sub_idx == SUB_IDX_DIRECT) {
      model_assign_direct(s_profile, s_slot, BUILTIN_NONE, ic, col, app->name);
    } else {
      model_assign_sub_item(s_profile, s_slot, s_sub_idx, BUILTIN_NONE, ic, col, app->name);
    }
  } else if ((int)idx->section == section_builtins() && (int)idx->row < NUM_BUILTINS) {
    const BuiltinChoice *b = &s_builtins[idx->row];
    res.kind = SLOT_KIND_ACTION;
    res.builtin_target = (uint8_t)b->target;
    if (s_sub_idx == SUB_IDX_DIRECT) {
      model_assign_direct(s_profile, s_slot, b->target, b->icon_id, b->color_id, b->label);
    } else {
      model_assign_sub_item(s_profile, s_slot, s_sub_idx, b->target, b->icon_id, b->color_id, b->label);
    }
  } else {
    return;
  }

  vibes_short_pulse();
  AssignCompleteCb cb = s_on_complete;
  window_stack_pop(true);
  if (cb) cb(&res);
}

static void picker_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);

  s_menu = menu_layer_create(bounds);
  menu_layer_set_callbacks(s_menu, NULL, (MenuLayerCallbacks){
    .get_num_sections = get_num_sections_cb,
    .get_num_rows = get_num_rows_cb,
    .get_header_height = get_header_height_cb,
    .draw_header = draw_header_cb,
    .draw_row = draw_row_cb,
    .select_click = select_click_cb,
  });

#if defined(PBL_COLOR)
  GColor accent = PBL_IF_ROUND_ELSE(layout_palette_color(PAL_GOLD, true),
                                    layout_palette_color(PAL_GOLD, false));
  menu_layer_set_normal_colors(s_menu, GColorBlack, accent);
  menu_layer_set_highlight_colors(s_menu, accent, GColorBlack);
#else
  menu_layer_set_normal_colors(s_menu, GColorBlack, GColorWhite);
  menu_layer_set_highlight_colors(s_menu, GColorWhite, GColorBlack);
#endif

  menu_layer_set_click_config_onto_window(s_menu, window);
  layer_add_child(root, menu_layer_get_layer(s_menu));

  s_picker_ready = false;
  if (s_ready_timer) app_timer_cancel(s_ready_timer);
  s_ready_timer = app_timer_register(PICKER_READY_DELAY_MS, picker_ready_cb, NULL);
}

static void picker_window_unload(Window *window) {
  (void)window;
  if (s_ready_timer) {
    app_timer_cancel(s_ready_timer);
    s_ready_timer = NULL;
  }
  s_picker_ready = false;
  if (s_menu) {
    menu_layer_destroy(s_menu);
    s_menu = NULL;
  }
  if (s_window) {
    window_destroy(s_window);
    s_window = NULL;
  }
  s_on_complete = NULL;
}

void assign_picker_open(LaunchProfile profile, SlotId slot, uint8_t sub_idx,
                        bool show_clear, AssignCompleteCb on_complete) {
  if (s_window) return;
  s_profile = profile;
  s_slot = slot;
  s_sub_idx = sub_idx;
  s_show_clear = show_clear;
  s_on_complete = on_complete;

  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_window_handlers(s_window, (WindowHandlers){
    .load = picker_window_load,
    .unload = picker_window_unload,
  });
  window_stack_push(s_window, true);
}

bool assign_picker_is_open(void) {
  return s_window != NULL;
}

void assign_picker_refresh_catalog(void) {
  if (s_menu) {
    menu_layer_reload_data(s_menu);
  }
}
