#include "model.h"
#include "icons.h"
#include <string.h>

#define MODEL_GLOBALS_VERSION 3

static LauncherModel s_model;
static CatalogApp s_catalog[MAX_CATALOG_APPS];
static int s_catalog_count = 0;

static void copy_upper(char *dst, size_t dst_size, const char *src) {
  if (!dst || dst_size == 0) return;
  size_t i = 0;
  if (src) {
    while (src[i] && i < dst_size - 1) {
      char c = src[i];
      if (c >= 'a' && c <= 'z') c = (char)(c - 32);
      dst[i++] = c;
    }
  }
  dst[i] = '\0';
}

static void init_item(LauncherItem *item, BuiltinTarget target, DisplayMode mode,
                      uint8_t icon_id, PaletteColorId color_id, const char *label) {
  memset(item, 0, sizeof(*item));
  item->builtin_target = (uint8_t)target;
  item->display_mode = (uint8_t)mode;
  item->icon_id = icon_id;
  item->color_id = (uint8_t)color_id;
  copy_upper(item->label, LABEL_MAX_LEN, label);
}

static void load_empty_state(void) {
  memset(&s_model, 0, sizeof(s_model));

  s_model.globals.version = MODEL_GLOBALS_VERSION;
  s_model.globals.per_key_menus = 1;
  s_model.globals.back_timeout_sec = 10;
  s_model.globals.double_back_exit = 1;
  s_model.globals.combo_window_ms_10 = 22; // 220ms
  s_model.globals.show_unassigned_chords = 0;
  s_model.globals.always_auto_exit = 0;
  s_model.globals.enable_back_chords = 0;

  static const char *default_names[NUM_PROFILES] = {
    "LCARS 47",
    "TAP UP",
    "TAP DOWN",
    "HOLD UP",
    "HOLD SEL",
    "HOLD DOWN",
    "HOLD BACK",
    "UP+DOWN",
    "BACK+UP",
  };
  for (int p = 0; p < NUM_PROFILES; p++) {
    strncpy(s_model.profile_names[p], default_names[p], PROFILE_NAME_LEN - 1);
  }
  // All slots start unassigned (SLOT_KIND_NONE) when fresh.
}

static void refresh_profile_flags(void) {
  for (int p = 0; p < NUM_PROFILES; p++) {
    uint8_t any = 0;
    for (int s = 0; s < NUM_SLOTS; s++) {
      if (s_model.slots[p][s].kind != SLOT_KIND_NONE) {
        any = 1;
        break;
      }
    }
    s_model.profile_has_custom[p] = any;
  }
}

static uint32_t slot_persist_key(LaunchProfile profile, SlotId slot) {
  if (slot >= SLOT_COMBO_BACK_UP) {
    return PERSIST_KEY_BACK_CHORD_BASE + (uint32_t)profile * 4 + (uint32_t)(slot - SLOT_COMBO_BACK_UP);
  }
  return PERSIST_KEY_SLOT_BASE + (uint32_t)profile * 8 + (uint32_t)slot;
}

static void persist_slot(LaunchProfile profile, SlotId slot) {
  uint32_t key = slot_persist_key(profile, slot);
  const LauncherSlot *sl = &s_model.slots[profile][slot];
  if (sl->kind == SLOT_KIND_NONE) {
    persist_delete(key);
  } else {
    persist_write_data(key, sl, sizeof(LauncherSlot));
  }
}

static void load_from_persist(void) {
  if (persist_exists(PERSIST_KEY_GLOBALS)) {
    LauncherGlobals g;
    int read_len = persist_read_data(PERSIST_KEY_GLOBALS, &g, sizeof(g));
    if (read_len == (int)sizeof(g) && g.version == MODEL_GLOBALS_VERSION) {
      s_model.globals = g;
    }
  }

  if (persist_exists(PERSIST_KEY_PROFILE_NAMES)) {
    char saved_names[NUM_PROFILES][PROFILE_NAME_LEN];
    memset(saved_names, 0, sizeof(saved_names));
    int n = persist_read_data(PERSIST_KEY_PROFILE_NAMES, saved_names, sizeof(saved_names));
    int count = (n > 0) ? (n / PROFILE_NAME_LEN) : 0;
    if (count > NUM_PROFILES) count = NUM_PROFILES;
    for (int p = 0; p < count; p++) {
      if (saved_names[p][0]) {
        strncpy(s_model.profile_names[p], saved_names[p], PROFILE_NAME_LEN - 1);
        s_model.profile_names[p][PROFILE_NAME_LEN - 1] = '\0';
      }
    }
  }

  for (int p = 0; p < NUM_PROFILES; p++) {
    for (int s = 0; s < NUM_SLOTS; s++) {
      uint32_t key = slot_persist_key((LaunchProfile)p, (SlotId)s);
      if (persist_exists(key)) {
        persist_read_data(key, &s_model.slots[p][s], sizeof(LauncherSlot));
        s_model.slots[p][s].header.label[LABEL_MAX_LEN - 1] = '\0';
        if (s_model.slots[p][s].sub_count > MAX_SUB_ITEMS) {
          s_model.slots[p][s].sub_count = MAX_SUB_ITEMS;
        }
        for (int i = 0; i < MAX_SUB_ITEMS; i++) {
          s_model.slots[p][s].subs[i].label[LABEL_MAX_LEN - 1] = '\0';
        }
      }
    }
  }
  refresh_profile_flags();
}

void model_init(void) {
  s_catalog_count = 0;
  memset(s_catalog, 0, sizeof(s_catalog));
  load_empty_state();
  load_from_persist();
  icons_init();
}

LauncherModel *model_get(void) {
  return &s_model;
}

LaunchProfile model_detect_launch_profile(void) {
  if (!s_model.globals.per_key_menus) {
    return PROFILE_DEFAULT;
  }
  if (launch_reason() != APP_LAUNCH_QUICK_LAUNCH) {
    return PROFILE_DEFAULT;
  }

  ButtonId btn = launch_button();
  AppQuickLaunchAction action = launch_get_quick_launch_action();

  if (action == APP_QUICK_LAUNCH_ACTION_TAP) {
    if (btn == BUTTON_ID_UP) return PROFILE_TAP_UP;
    if (btn == BUTTON_ID_DOWN) return PROFILE_TAP_DOWN;
  } else if (action == APP_QUICK_LAUNCH_ACTION_HOLD) {
    if (btn == BUTTON_ID_UP) return PROFILE_HOLD_UP;
    if (btn == BUTTON_ID_SELECT) return PROFILE_HOLD_SELECT;
    if (btn == BUTTON_ID_DOWN) return PROFILE_HOLD_DOWN;
    if (btn == BUTTON_ID_BACK) return PROFILE_HOLD_BACK;
  } else if (action == APP_QUICK_LAUNCH_ACTION_COMBO) {
    // Verified in PebbleOS watchface.c: BACK+UP passes BUTTON_ID_BACK, UP+DOWN passes BUTTON_ID_UP
    if (btn == BUTTON_ID_UP) return PROFILE_COMBO_UP_DOWN;
    if (btn == BUTTON_ID_BACK) return PROFILE_COMBO_BACK_UP;
  }
  return PROFILE_DEFAULT;
}

LaunchProfile model_resolve_profile(LaunchProfile requested) {
  if ((unsigned)requested >= NUM_PROFILES) {
    return PROFILE_DEFAULT;
  }
  // Keep the detected Quick Launch profile active even when empty so in-app Assign
  // can populate that specific Quick Launch key's menu right on the watch.
  if (s_model.globals.per_key_menus) {
    return requested;
  }
  return PROFILE_DEFAULT;
}

const LauncherSlot *model_get_slot(LaunchProfile profile, SlotId slot) {
  if ((unsigned)profile >= NUM_PROFILES || (unsigned)slot >= NUM_SLOTS) {
    return NULL;
  }
  return &s_model.slots[profile][slot];
}

const char *model_get_profile_name(LaunchProfile profile) {
  if ((unsigned)profile >= NUM_PROFILES) {
    return "LCARS 47";
  }
  return s_model.profile_names[profile][0] ? s_model.profile_names[profile] : "LCARS 47";
}

bool model_profile_has_combo_for_button(LaunchProfile profile, ButtonId button) {
  if ((unsigned)profile >= NUM_PROFILES) return false;
  switch (button) {
    case BUTTON_ID_UP:
      return s_model.slots[profile][SLOT_COMBO_UP_DOWN].kind != SLOT_KIND_NONE ||
             s_model.slots[profile][SLOT_COMBO_UP_SELECT].kind != SLOT_KIND_NONE;
    case BUTTON_ID_SELECT:
      return s_model.slots[profile][SLOT_COMBO_UP_SELECT].kind != SLOT_KIND_NONE ||
             s_model.slots[profile][SLOT_COMBO_SELECT_DOWN].kind != SLOT_KIND_NONE;
    case BUTTON_ID_DOWN:
      return s_model.slots[profile][SLOT_COMBO_UP_DOWN].kind != SLOT_KIND_NONE ||
             s_model.slots[profile][SLOT_COMBO_SELECT_DOWN].kind != SLOT_KIND_NONE;
    default:
      return false;
  }
}

bool model_profile_has_back_action(LaunchProfile profile) {
  if ((unsigned)profile >= NUM_PROFILES) return false;
  return s_model.slots[profile][SLOT_BACK].kind != SLOT_KIND_NONE;
}

bool model_back_chords_enabled(void) {
  return s_model.globals.enable_back_chords != 0;
}

bool model_profile_has_any_back_chord(LaunchProfile profile) {
  if ((unsigned)profile >= NUM_PROFILES) return false;
  for (int s = SLOT_COMBO_BACK_UP; s <= SLOT_COMBO_BACK_DOWN; s++) {
    if (s_model.slots[profile][s].kind != SLOT_KIND_NONE) return true;
  }
  return false;
}

void model_assign_direct(LaunchProfile profile, SlotId slot, BuiltinTarget builtin_target,
                         uint8_t icon_id, PaletteColorId color_id, const char *label) {
  if ((unsigned)profile >= NUM_PROFILES || (unsigned)slot >= NUM_SLOTS) return;
  LauncherSlot *dst = &s_model.slots[profile][slot];
  memset(dst, 0, sizeof(*dst));
  dst->kind = SLOT_KIND_ACTION;
  dst->sub_count = 0;
  init_item(&dst->header, builtin_target, DISPLAY_ICON_LABEL, icon_id, color_id, label);
  persist_slot(profile, slot);
  refresh_profile_flags();
}

void model_assign_submenu(LaunchProfile profile, SlotId slot, uint8_t icon_id,
                          PaletteColorId color_id, const char *label) {
  if ((unsigned)profile >= NUM_PROFILES || (unsigned)slot >= NUM_SLOTS) return;
  LauncherSlot *dst = &s_model.slots[profile][slot];
  memset(dst, 0, sizeof(*dst));
  dst->kind = SLOT_KIND_SUBMENU;
  dst->sub_count = MAX_SUB_ITEMS; // 3 assignable sub-slots (initially empty)
  init_item(&dst->header, BUILTIN_NONE, DISPLAY_ICON_LABEL, icon_id, color_id, label);
  persist_slot(profile, slot);
  refresh_profile_flags();
}

void model_assign_sub_item(LaunchProfile profile, SlotId slot, uint8_t sub_idx,
                           BuiltinTarget builtin_target, uint8_t icon_id,
                           PaletteColorId color_id, const char *label) {
  if ((unsigned)profile >= NUM_PROFILES || (unsigned)slot >= NUM_SLOTS) return;
  if (sub_idx >= MAX_SUB_ITEMS) return;
  LauncherSlot *dst = &s_model.slots[profile][slot];
  if (dst->kind != SLOT_KIND_SUBMENU) return;
  if (dst->sub_count < MAX_SUB_ITEMS) dst->sub_count = MAX_SUB_ITEMS;
  init_item(&dst->subs[sub_idx], builtin_target, DISPLAY_ICON_LABEL, icon_id, color_id, label);
  persist_slot(profile, slot);
  refresh_profile_flags();
}

void model_clear_slot(LaunchProfile profile, SlotId slot) {
  if ((unsigned)profile >= NUM_PROFILES || (unsigned)slot >= NUM_SLOTS) return;
  memset(&s_model.slots[profile][slot], 0, sizeof(LauncherSlot));
  persist_slot(profile, slot);
  refresh_profile_flags();
}

void model_clear_sub_item(LaunchProfile profile, SlotId slot, uint8_t sub_idx) {
  if ((unsigned)profile >= NUM_PROFILES || (unsigned)slot >= NUM_SLOTS) return;
  if (sub_idx >= MAX_SUB_ITEMS) return;
  LauncherSlot *dst = &s_model.slots[profile][slot];
  if (dst->kind != SLOT_KIND_SUBMENU) return;
  memset(&dst->subs[sub_idx], 0, sizeof(LauncherItem));
  persist_slot(profile, slot);
  refresh_profile_flags();
}

int model_catalog_count(void) {
  return s_catalog_count;
}

const CatalogApp *model_catalog_get(int idx) {
  if (idx < 0 || idx >= s_catalog_count) return NULL;
  return &s_catalog[idx];
}

bool model_handle_inbox(DictionaryIterator *iter) {
  bool changed = false;

  Tuple *t_globals = dict_find(iter, MESSAGE_KEY_KEY_GLOBAL_CFG);
  if (t_globals && t_globals->type == TUPLE_BYTE_ARRAY &&
      t_globals->length >= sizeof(LauncherGlobals)) {
    memcpy(&s_model.globals, t_globals->value->data, sizeof(LauncherGlobals));
    s_model.globals.version = MODEL_GLOBALS_VERSION;
    persist_write_data(PERSIST_KEY_GLOBALS, &s_model.globals, sizeof(LauncherGlobals));
    changed = true;
  }

  Tuple *t_clear_icons = dict_find(iter, MESSAGE_KEY_KEY_CLEAR_ICONS);
  if (t_clear_icons) {
    icons_clear_all();
    changed = true;
  }

  Tuple *t_clear = dict_find(iter, MESSAGE_KEY_KEY_CLEAR_PROFILE);
  if (t_clear) {
    int p = (int)t_clear->value->int32;
    if (p == 0xFF) {
      memset(s_model.slots, 0, sizeof(s_model.slots));
      for (int pi = 0; pi < NUM_PROFILES; pi++) {
        for (int si = 0; si < NUM_SLOTS; si++) {
          persist_delete(slot_persist_key((LaunchProfile)pi, (SlotId)si));
        }
      }
      refresh_profile_flags();
      changed = true;
    } else if (p >= 0 && p < NUM_PROFILES) {
      memset(s_model.slots[p], 0, sizeof(s_model.slots[p]));
      for (int si = 0; si < NUM_SLOTS; si++) {
        persist_delete(slot_persist_key((LaunchProfile)p, (SlotId)si));
      }
      refresh_profile_flags();
      changed = true;
    }
  }

  Tuple *t_pname = dict_find(iter, MESSAGE_KEY_KEY_PROFILE_NAME);
  if (t_pname && t_pname->type == TUPLE_BYTE_ARRAY && t_pname->length >= 2) {
    const uint8_t *pbytes = t_pname->value->data;
    uint8_t p = pbytes[0];
    if (p < NUM_PROFILES) {
      memset(s_model.profile_names[p], 0, PROFILE_NAME_LEN);
      size_t copy_len = t_pname->length - 1;
      if (copy_len >= PROFILE_NAME_LEN) copy_len = PROFILE_NAME_LEN - 1;
      memcpy(s_model.profile_names[p], pbytes + 1, copy_len);
      persist_write_data(PERSIST_KEY_PROFILE_NAMES, s_model.profile_names,
                         sizeof(s_model.profile_names));
      changed = true;
    }
  }

  // Packed slot: [profile (1B), slot (1B), LauncherSlot (66B)] = 68 bytes
  Tuple *t_slot = dict_find(iter, MESSAGE_KEY_KEY_SLOT_PACK);
  if (t_slot && t_slot->type == TUPLE_BYTE_ARRAY &&
      t_slot->length >= 2 + sizeof(LauncherSlot)) {
    const uint8_t *sbytes = t_slot->value->data;
    uint8_t p = sbytes[0];
    uint8_t s = sbytes[1];
    if (p < NUM_PROFILES && s < NUM_SLOTS) {
      LauncherSlot *dst = &s_model.slots[p][s];
      memcpy(dst, sbytes + 2, sizeof(LauncherSlot));
      dst->header.label[LABEL_MAX_LEN - 1] = '\0';
      if (dst->sub_count > MAX_SUB_ITEMS) dst->sub_count = MAX_SUB_ITEMS;
      for (int i = 0; i < MAX_SUB_ITEMS; i++) {
        dst->subs[i].label[LABEL_MAX_LEN - 1] = '\0';
      }
      persist_slot((LaunchProfile)p, (SlotId)s);
      refresh_profile_flags();
      changed = true;
    }
  }

  Tuple *t_imeta = dict_find(iter, MESSAGE_KEY_KEY_ICON_META);
  Tuple *t_idata = dict_find(iter, MESSAGE_KEY_KEY_ICON_DATA);
  if (t_imeta && t_idata && t_idata->type == TUPLE_BYTE_ARRAY) {
    uint32_t meta = (uint32_t)t_imeta->value->int32;
    uint8_t idx = meta & 0xFF;
    uint8_t w = (meta >> 8) & 0xFF;
    uint8_t h = (meta >> 16) & 0xFF;
    uint8_t bpp = (meta >> 24) & 0xFF;
    if (icons_store_custom(idx, w, h, bpp, t_idata->value->data, t_idata->length)) {
      changed = true;
    }
  }

  Tuple *t_cstart = dict_find(iter, MESSAGE_KEY_KEY_CATALOG_START);
  if (t_cstart) {
    s_catalog_count = 0;
    memset(s_catalog, 0, sizeof(s_catalog));
  }

  // Catalog item: [idx (1B), type (1B), name_ascii...]
  Tuple *t_citem = dict_find(iter, MESSAGE_KEY_KEY_CATALOG_ITEM);
  if (t_citem && t_citem->type == TUPLE_BYTE_ARRAY && t_citem->length >= 3) {
    const uint8_t *cb = t_citem->value->data;
    uint8_t idx = cb[0];
    if (idx < MAX_CATALOG_APPS) {
      s_catalog[idx].type = cb[1];
      size_t nlen = t_citem->length - 2;
      if (nlen >= CATALOG_NAME_LEN) nlen = CATALOG_NAME_LEN - 1;
      memcpy(s_catalog[idx].name, cb + 2, nlen);
      s_catalog[idx].name[nlen] = '\0';
      if ((int)idx + 1 > s_catalog_count) {
        s_catalog_count = (int)idx + 1;
      }
      changed = true;
    }
  }

  return changed;
}
