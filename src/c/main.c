#include <pebble.h>
#include "model.h"
#include "icons.h"
#include "layout.h"
#include "input.h"
#include "assign_picker.h"

#define SUBMENU_ANIM_MS 210
#define FLASH_DURATION_MS 180
#define OFFLINE_HINT_MS 1200

static Window *s_window;
static Layer *s_canvas;
static LayoutFonts s_fonts;
static LayoutState s_state;

static Animation *s_sub_anim = NULL;
static int32_t s_anim_from = 0;
static int32_t s_anim_to = 0;
static bool s_anim_closing = false;

static AppTimer *s_flash_timer = NULL;
static AppTimer *s_offline_timer = NULL;

static void mark_dirty(void) {
  if (s_canvas) layer_mark_dirty(s_canvas);
}

static void clear_flash_cb(void *data) {
  (void)data;
  s_flash_timer = NULL;
  s_state.flash_slot = -1;
  s_state.flash_sub_idx = -1;
  mark_dirty();
}

static void trigger_flash(SlotId slot, int8_t sub_idx) {
  if (s_flash_timer) app_timer_cancel(s_flash_timer);
  s_state.flash_slot = (int8_t)slot;
  s_state.flash_sub_idx = sub_idx;
  mark_dirty();
  s_flash_timer = app_timer_register(FLASH_DURATION_MS, clear_flash_cb, NULL);
}

static void clear_offline_cb(void *data) {
  (void)data;
  s_offline_timer = NULL;
  s_state.offline_hint = false;
  mark_dirty();
}

static void show_offline_hint(void) {
  if (s_offline_timer) app_timer_cancel(s_offline_timer);
  s_state.offline_hint = true;
  mark_dirty();
  s_offline_timer = app_timer_register(OFFLINE_HINT_MS, clear_offline_cb, NULL);
}

static void sub_anim_update(Animation *anim, const AnimationProgress progress) {
  (void)anim;
  int64_t delta = (int64_t)(s_anim_to - s_anim_from);
  s_state.submenu_progress = s_anim_from + (int32_t)((delta * (int64_t)progress) / ANIMATION_NORMALIZED_MAX);
  mark_dirty();
}

static void sub_anim_stopped(Animation *anim, bool finished, void *context) {
  (void)context;
  if (finished && s_anim_closing) {
    s_state.open_submenu_slot = -1;
    s_state.submenu_progress = 0;
    mark_dirty();
  }
  if (s_sub_anim == anim) {
    s_sub_anim = NULL;
  }
  animation_destroy(anim);
}

static const AnimationImplementation s_sub_anim_impl = {
  .update = sub_anim_update,
};

static void animate_submenu(SlotId slot, bool opening) {
  if (s_sub_anim) {
    animation_unschedule(s_sub_anim);
    s_sub_anim = NULL;
  }

  if (opening) {
    s_state.open_submenu_slot = (int8_t)slot;
    s_anim_from = s_state.submenu_progress;
    s_anim_to = ANIMATION_NORMALIZED_MAX;
    s_anim_closing = false;
  } else {
    if (s_state.open_submenu_slot < 0) return;
    s_anim_from = s_state.submenu_progress;
    s_anim_to = 0;
    s_anim_closing = true;
  }

  s_sub_anim = animation_create();
  animation_set_implementation(s_sub_anim, &s_sub_anim_impl);
  animation_set_duration(s_sub_anim, SUBMENU_ANIM_MS);
  animation_set_curve(s_sub_anim, opening ? AnimationCurveEaseOut : AnimationCurveEaseIn);
  animation_set_handlers(s_sub_anim, (AnimationHandlers){
    .stopped = sub_anim_stopped,
  }, NULL);
  animation_schedule(s_sub_anim);
}

static void send_launch_action(LaunchProfile profile, SlotId slot, uint8_t sub_idx,
                               uint8_t builtin_target) {
  if (builtin_target == BUILTIN_EXIT_LOCAL) {
    window_stack_pop_all(true);
    return;
  }

  if (!connection_service_peek_pebble_app_connection()) {
    vibes_double_pulse();
    show_offline_hint();
    return;
  }

  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) == APP_MSG_OK) {
    uint32_t packed = ((uint32_t)profile << 16) | ((uint32_t)slot << 8) | (uint32_t)sub_idx;
    dict_write_uint32(iter, MESSAGE_KEY_KEY_TRIGGER_ACTION, packed);
    dict_write_uint8(iter, MESSAGE_KEY_KEY_TRIGGER_BUILTIN, builtin_target);
    app_message_outbox_send();
  }
}

static void send_watch_assign_to_phone(const AssignResult *res) {
  if (!res || !connection_service_peek_pebble_app_connection()) return;
  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) == APP_MSG_OK) {
    uint8_t packed[6] = {
      (uint8_t)res->profile,
      (uint8_t)res->slot,
      res->sub_idx,
      res->kind,
      res->catalog_idx,
      res->builtin_target
    };
    dict_write_data(iter, MESSAGE_KEY_KEY_WATCH_ASSIGN, packed, sizeof(packed));
    app_message_outbox_send();
  }
}

static void on_assign_complete(const AssignResult *res) {
  send_watch_assign_to_phone(res);
  if (res && res->kind == SLOT_KIND_NONE && res->sub_idx == SUB_IDX_DIRECT &&
      s_state.open_submenu_slot == (int8_t)res->slot) {
    s_state.open_submenu_slot = -1;
    s_state.submenu_progress = 0;
  }
  input_reconfigure(s_window);
  mark_dirty();
}

static void on_slot_edit(SlotId slot) {
  const LauncherSlot *sl = model_get_slot(s_state.profile, slot);
  bool assigned = (sl && sl->kind != SLOT_KIND_NONE);
  vibes_double_pulse();
  assign_picker_open(s_state.profile, slot, SUB_IDX_DIRECT, assigned, on_assign_complete);
}

static void on_submenu_item_edit(SlotId submenu_slot, uint8_t sub_idx) {
  const LauncherSlot *sl = model_get_slot(s_state.profile, submenu_slot);
  if (!sl || sl->kind != SLOT_KIND_SUBMENU || sub_idx >= MAX_SUB_ITEMS) {
    return;
  }
  bool assigned = (sl->subs[sub_idx].label[0] != '\0' ||
                   sl->subs[sub_idx].builtin_target != BUILTIN_NONE);
  vibes_double_pulse();
  assign_picker_open(s_state.profile, submenu_slot, sub_idx, assigned, on_assign_complete);
}

static void on_slot_trigger(SlotId slot) {
  const LauncherSlot *sl = model_get_slot(s_state.profile, slot);
  if (!sl || sl->kind == SLOT_KIND_NONE) {
    if (slot == SLOT_BACK) {
      window_stack_pop_all(true);
      return;
    }
    // Unassigned slot -> open in-app Assign Picker!
    vibes_short_pulse();
    assign_picker_open(s_state.profile, slot, SUB_IDX_DIRECT, false, on_assign_complete);
    return;
  }

  vibes_short_pulse();

  if (sl->kind == SLOT_KIND_SUBMENU) {
    animate_submenu(slot, true);
    return;
  }

  trigger_flash(slot, -1);
  send_launch_action(s_state.profile, slot, SUB_IDX_DIRECT, sl->header.builtin_target);
}

static void on_submenu_item(SlotId submenu_slot, uint8_t sub_idx) {
  const LauncherSlot *sl = model_get_slot(s_state.profile, submenu_slot);
  if (!sl || sl->kind != SLOT_KIND_SUBMENU || sub_idx >= MAX_SUB_ITEMS) {
    return;
  }

  bool empty_sub = (sl->subs[sub_idx].label[0] == '\0' &&
                    sl->subs[sub_idx].builtin_target == BUILTIN_NONE);
  if (empty_sub) {
    vibes_short_pulse();
    assign_picker_open(s_state.profile, submenu_slot, sub_idx, false, on_assign_complete);
    return;
  }

  vibes_short_pulse();
  trigger_flash(submenu_slot, (int8_t)sub_idx);
  send_launch_action(s_state.profile, submenu_slot, sub_idx, sl->subs[sub_idx].builtin_target);
}

static void on_submenu_close(void) {
  animate_submenu((SlotId)s_state.open_submenu_slot, false);
}

static void on_exit(void) {
  window_stack_pop_all(true);
}

static void on_idle_progress(int16_t pct) {
  if (s_state.idle_progress_pct != pct) {
    s_state.idle_progress_pct = pct;
    mark_dirty();
  }
}

static void on_back_shift_changed(bool active) {
  if (s_state.back_shift_active != active) {
    s_state.back_shift_active = active;
    mark_dirty();
  }
}

static const LayoutState *get_state(void) {
  return &s_state;
}

static void get_bounds(GRect *out) {
  *out = s_canvas ? layer_get_bounds(s_canvas) : GRectZero;
}

static void inbox_received_handler(DictionaryIterator *iter, void *context) {
  (void)context;
  Tuple *t_settings = dict_find(iter, MESSAGE_KEY_KEY_SETTINGS_OPEN);
  if (t_settings) {
    input_set_settings_open(t_settings->value->int32 != 0);
  } else if (dict_find(iter, MESSAGE_KEY_KEY_GLOBAL_CFG) ||
             dict_find(iter, MESSAGE_KEY_KEY_SLOT_PACK) ||
             dict_find(iter, MESSAGE_KEY_KEY_PROFILE_NAME) ||
             dict_find(iter, MESSAGE_KEY_KEY_ICON_META) ||
             dict_find(iter, MESSAGE_KEY_KEY_CLEAR_PROFILE) ||
             dict_find(iter, MESSAGE_KEY_KEY_SYNC_DONE)) {
    // Renew settings-open lease during any config sync message
    input_set_settings_open(true);
  }

  if (model_handle_inbox(iter)) {
    // The installed-app catalog only feeds the Assign Picker; PKJS resends it on every launch.
    if (dict_find(iter, MESSAGE_KEY_KEY_CATALOG_START) ||
        dict_find(iter, MESSAGE_KEY_KEY_CATALOG_ITEM)) {
      if (assign_picker_is_open()) assign_picker_refresh_catalog();
      return;
    }
    s_state.profile = model_resolve_profile(model_detect_launch_profile());
    if (s_state.open_submenu_slot >= 0) {
      const LauncherSlot *sl = model_get_slot(s_state.profile, (SlotId)s_state.open_submenu_slot);
      if (!sl || sl->kind != SLOT_KIND_SUBMENU) {
        s_state.open_submenu_slot = -1;
        s_state.submenu_progress = 0;
      }
    }
    if (assign_picker_is_open()) {
      assign_picker_refresh_catalog();
    } else {
      input_reconfigure(s_window);
      mark_dirty();
    }
  }
}

static void canvas_update_proc(Layer *layer, GContext *ctx) {
  layout_draw(ctx, layer_get_bounds(layer), &s_state, &s_fonts);
}

static void window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);

#if defined(PBL_ROUND)
  s_fonts.font_sm = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_TNG_14));
  s_fonts.font_md = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_TNG_18));
  s_fonts.font_lg = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_DS9_18));
#else
  s_fonts.font_sm = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_TNG_14));
  s_fonts.font_md = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_TNG_18));
  s_fonts.font_lg = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_TNG_22));
#endif

  s_canvas = layer_create(bounds);
  layer_set_update_proc(s_canvas, canvas_update_proc);
  layer_add_child(root, s_canvas);

  input_init(window, (InputCallbacks){
    .on_slot_trigger = on_slot_trigger,
    .on_slot_edit = on_slot_edit,
    .on_submenu_item = on_submenu_item,
    .on_submenu_item_edit = on_submenu_item_edit,
    .on_submenu_close = on_submenu_close,
    .on_exit = on_exit,
    .on_idle_progress = on_idle_progress,
    .on_back_shift_changed = on_back_shift_changed,
    .get_state = get_state,
    .get_bounds = get_bounds,
  });
}

static void window_appear(Window *window) {
  (void)window;
  input_set_active(true);
  mark_dirty();
}

static void window_disappear(Window *window) {
  (void)window;
  input_set_active(false);
}

static void window_unload(Window *window) {
  (void)window;
  input_deinit();
  if (s_sub_anim) {
    animation_unschedule(s_sub_anim);
    s_sub_anim = NULL;
  }
  if (s_flash_timer) {
    app_timer_cancel(s_flash_timer);
    s_flash_timer = NULL;
  }
  if (s_offline_timer) {
    app_timer_cancel(s_offline_timer);
    s_offline_timer = NULL;
  }
  layer_destroy(s_canvas);
  s_canvas = NULL;
  fonts_unload_custom_font(s_fonts.font_sm);
  fonts_unload_custom_font(s_fonts.font_md);
  fonts_unload_custom_font(s_fonts.font_lg);
}

static void init(void) {
  model_init();

  memset(&s_state, 0, sizeof(s_state));
  s_state.profile = model_resolve_profile(model_detect_launch_profile());
  s_state.open_submenu_slot = -1;
  s_state.flash_slot = -1;
  s_state.flash_sub_idx = -1;
  s_state.idle_progress_pct = -1;

  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_window_handlers(s_window, (WindowHandlers){
    .load = window_load,
    .appear = window_appear,
    .disappear = window_disappear,
    .unload = window_unload,
  });

#if defined(PBL_TOUCH)
  app_touch_navigation_enable(true);
#endif

  app_message_register_inbox_received(inbox_received_handler);
  app_message_open(1024, 128);

  window_stack_push(s_window, true);
}

static void deinit(void) {
  window_destroy(s_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
