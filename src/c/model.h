#pragma once

#include <pebble.h>

#define NUM_PROFILES 9
#define NUM_SLOTS 10
#define NUM_PRIMARY_SLOTS 4
#define MAX_SUB_ITEMS 3
#define LABEL_MAX_LEN 12
#define PROFILE_NAME_LEN 12

#define SUB_IDX_DIRECT 0xFF

// Persist key allocation
#define PERSIST_KEY_GLOBALS 1
#define PERSIST_KEY_PROFILE_NAMES 2
#define PERSIST_KEY_SLOT_BASE 100        // 100 + profile * 8 + slot (for slots 0..6)
#define PERSIST_KEY_ICON_BASE 200        // 200 + custom_icon_idx (up to 224 bytes each)
#define PERSIST_KEY_BACK_CHORD_BASE 300  // 300 + profile * 4 + (slot - 7) (for BACK chords 7..9)

#define MAX_CUSTOM_ICONS 16
#define CUSTOM_ICON_FLAG_BASE 128   // icon_id >= 128 => custom icon index (icon_id - 128)

typedef enum {
  PROFILE_DEFAULT = 0,
  PROFILE_TAP_UP = 1,
  PROFILE_TAP_DOWN = 2,
  PROFILE_HOLD_UP = 3,
  PROFILE_HOLD_SELECT = 4,
  PROFILE_HOLD_DOWN = 5,
  PROFILE_HOLD_BACK = 6,
  PROFILE_COMBO_UP_DOWN = 7,
  PROFILE_COMBO_BACK_UP = 8,
} LaunchProfile;

typedef enum {
  SLOT_BACK = 0,
  SLOT_UP = 1,
  SLOT_SELECT = 2,
  SLOT_DOWN = 3,
  SLOT_COMBO_UP_DOWN = 4,
  SLOT_COMBO_UP_SELECT = 5,
  SLOT_COMBO_SELECT_DOWN = 6,
  SLOT_COMBO_BACK_UP = 7,
  SLOT_COMBO_BACK_SELECT = 8,
  SLOT_COMBO_BACK_DOWN = 9,
} SlotId;

typedef enum {
  SLOT_KIND_NONE = 0,
  SLOT_KIND_ACTION = 1,
  SLOT_KIND_SUBMENU = 2,
} SlotKind;

typedef enum {
  DISPLAY_ICON_LABEL = 0,
  DISPLAY_ICON_ONLY = 1,
  DISPLAY_LABEL_ONLY = 2,
} DisplayMode;

// Built-in default targets so out-of-the-box menus launch real system apps/shortcuts
// even before the user opens the settings page.
typedef enum {
  BUILTIN_NONE = 0,
  BUILTIN_ALARMS = 1,
  BUILTIN_WEATHER = 2,
  BUILTIN_HEALTH = 3,
  BUILTIN_WORKOUT = 4,
  BUILTIN_MUSIC = 5,
  BUILTIN_NOTIFICATIONS = 6,
  BUILTIN_SETTINGS = 7,
  BUILTIN_WATCHFACES = 8,
  BUILTIN_TIMELINE_FUTURE = 9,
  BUILTIN_TIMELINE_PAST = 10,
  BUILTIN_QUIET_TIME = 11,
  BUILTIN_AIRPLANE = 12,
  BUILTIN_BACKLIGHT = 13,
  BUILTIN_TOUCH_TOGGLE = 14,
  BUILTIN_CLEAR_NOTIFS = 15,
  BUILTIN_PREVIOUS_APP = 16,
  BUILTIN_EXIT_LOCAL = 17,
} BuiltinTarget;

// Built-in vector icon IDs (0..127)
typedef enum {
  ICON_GENERIC = 0,
  ICON_ALARMS = 1,
  ICON_WEATHER = 2,
  ICON_HEALTH = 3,
  ICON_WORKOUT = 4,
  ICON_MUSIC = 5,
  ICON_NOTIFICATIONS = 6,
  ICON_SETTINGS = 7,
  ICON_TIMELINE = 8,
  ICON_QUIET_TIME = 9,
  ICON_AIRPLANE = 10,
  ICON_BACKLIGHT = 11,
  ICON_TIMER = 12,
  ICON_COMPASS = 13,
  ICON_HOME = 14,
  ICON_DELTA = 15,
  ICON_SUBMENU = 16,
  ICON_BACK = 17,
  ICON_TOUCH = 18,
  ICON_WATCHFACE = 19,
  ICON_BUILTIN_COUNT
} BuiltinIconId;

// Palette indices mapped differently for TNG LCARS (rect) vs DS9 Cardassian (round)
typedef enum {
  PAL_GOLD = 0,
  PAL_PEACH = 1,
  PAL_LAVENDER = 2,
  PAL_SKY = 3,
  PAL_CORAL = 4,
  PAL_MINT = 5,
  PAL_AMBER = 6,
  PAL_SLATE = 7,
  PAL_COUNT
} PaletteColorId;

typedef struct __attribute__((packed)) {
  uint8_t builtin_target;
  uint8_t display_mode;
  uint8_t icon_id;
  uint8_t color_id;
  char label[LABEL_MAX_LEN];
} LauncherItem;

typedef struct __attribute__((packed)) {
  uint8_t kind;
  uint8_t sub_count;
  LauncherItem header;
  LauncherItem subs[MAX_SUB_ITEMS];
} LauncherSlot;

typedef struct __attribute__((packed)) {
  uint8_t version;
  uint8_t per_key_menus;        // 1 = detect Quick Launch key for unique profile
  uint8_t back_timeout_sec;     // Auto-exit timeout when BACK slot is assigned (0 = disabled, default 10)
  uint8_t double_back_exit;     // 1 = double-click BACK exits immediately when BACK is assigned
  uint8_t combo_window_ms_10;   // Combo hold/chord window in units of 10ms (default 20 = 200ms)
  uint8_t show_unassigned_chords; // 1 = show unassigned chord flowchart pills on screen
  uint8_t always_auto_exit;     // 1 = run auto-exit timeout even when BACK is unassigned
  uint8_t enable_back_chords;   // 1 = enable BACK+UP/SELECT/DOWN chords & UI
} LauncherGlobals;

typedef struct {
  LauncherGlobals globals;
  char profile_names[NUM_PROFILES][PROFILE_NAME_LEN];
  LauncherSlot slots[NUM_PROFILES][NUM_SLOTS];
  uint8_t profile_has_custom[NUM_PROFILES]; // bitmask/flag: 1 if profile has any non-empty slot
} LauncherModel;

#define MAX_CATALOG_APPS 48
#define CATALOG_NAME_LEN 18

typedef struct {
  uint8_t type; // 0 = watchapp, 1 = watchface
  char name[CATALOG_NAME_LEN];
} CatalogApp;

void model_init(void);
LauncherModel *model_get(void);
LaunchProfile model_detect_launch_profile(void);
LaunchProfile model_resolve_profile(LaunchProfile requested);
const LauncherSlot *model_get_slot(LaunchProfile profile, SlotId slot);
const char *model_get_profile_name(LaunchProfile profile);

bool model_profile_has_combo_for_button(LaunchProfile profile, ButtonId button);
bool model_profile_has_back_action(LaunchProfile profile);
bool model_back_chords_enabled(void);
bool model_profile_has_any_back_chord(LaunchProfile profile);

// In-app assignment helpers (persist immediately on watch)
void model_assign_direct(LaunchProfile profile, SlotId slot, BuiltinTarget builtin_target,
                         uint8_t icon_id, PaletteColorId color_id, const char *label);
void model_assign_submenu(LaunchProfile profile, SlotId slot, uint8_t icon_id,
                          PaletteColorId color_id, const char *label);
void model_assign_sub_item(LaunchProfile profile, SlotId slot, uint8_t sub_idx,
                           BuiltinTarget builtin_target, uint8_t icon_id,
                           PaletteColorId color_id, const char *label);
void model_clear_slot(LaunchProfile profile, SlotId slot);
void model_clear_sub_item(LaunchProfile profile, SlotId slot, uint8_t sub_idx);

// Locker app catalog synced from PKJS into watch RAM for in-app Assign Picker
int model_catalog_count(void);
const CatalogApp *model_catalog_get(int idx);

// Handle AppMessage config updates from PKJS
bool model_handle_inbox(DictionaryIterator *iter);
