#include "input.h"

#define BIT_UP     (1 << 0)
#define BIT_SELECT (1 << 1)
#define BIT_DOWN   (1 << 2)
#define BIT_BACK   (1 << 3)

#define IDLE_TICK_MS 250
#define SETTINGS_LEASE_MS 35000
#define BACK_DOUBLE_WINDOW_MS 260

static InputCallbacks s_cb;
static uint8_t s_held_mask = 0;
static bool s_multi_seen = false;
static bool s_combo_fired = false;
static int8_t s_pending_combo_slot = -1;
static int8_t s_latched_combo_slot = -1;
static int8_t s_pending_sub_idx = -1;
static AppTimer *s_chord_timer = NULL;

static bool s_back_shift_locked = false;
static bool s_back_shift_reported = false;
static bool s_swallow_back_up = false;
static AppTimer *s_back_double_timer = NULL;

static AppTimer *s_idle_timer = NULL;
static int32_t s_idle_total_ms = 0;
static int32_t s_idle_remaining_ms = 0;

static bool s_settings_open = false;
static AppTimer *s_settings_lease_timer = NULL;

#if defined(PBL_TOUCH)
#define TOUCH_LONG_PRESS_MS 550
#define TOUCH_DRIFT_LIMIT_SQ (16 * 16)

static bool s_touch_subscribed = false;
static AppTimer *s_touch_long_timer = NULL;
static GPoint s_touch_down_pt;
static HitResult s_touch_down_hit;
static bool s_touch_long_fired = false;

static void cancel_touch_long_timer(void) {
  if (s_touch_long_timer) {
    app_timer_cancel(s_touch_long_timer);
    s_touch_long_timer = NULL;
  }
}

static void touch_long_press_cb(void *data) {
  (void)data;
  s_touch_long_timer = NULL;
  s_touch_long_fired = true;

  if (s_touch_down_hit.kind == HIT_SLOT) {
    if (s_cb.on_slot_edit) s_cb.on_slot_edit(s_touch_down_hit.slot);
  } else if (s_touch_down_hit.kind == HIT_SUB_ITEM) {
    if (s_cb.on_submenu_item_edit) {
      s_cb.on_submenu_item_edit(s_touch_down_hit.slot, s_touch_down_hit.sub_idx);
    }
  }
}
#endif

static uint8_t button_to_bit(ButtonId btn) {
  switch (btn) {
    case BUTTON_ID_UP: return BIT_UP;
    case BUTTON_ID_SELECT: return BIT_SELECT;
    case BUTTON_ID_DOWN: return BIT_DOWN;
    case BUTTON_ID_BACK: return BIT_BACK;
    default: return 0;
  }
}

static SlotId button_to_slot(ButtonId btn) {
  switch (btn) {
    case BUTTON_ID_BACK: return SLOT_BACK;
    case BUTTON_ID_UP: return SLOT_UP;
    case BUTTON_ID_SELECT: return SLOT_SELECT;
    case BUTTON_ID_DOWN: return SLOT_DOWN;
    default: return SLOT_SELECT;
  }
}

static SlotId button_to_back_chord(ButtonId btn) {
  switch (btn) {
    case BUTTON_ID_UP: return SLOT_COMBO_BACK_UP;
    case BUTTON_ID_SELECT: return SLOT_COMBO_BACK_SELECT;
    case BUTTON_ID_DOWN: return SLOT_COMBO_BACK_DOWN;
    default: return SLOT_BACK;
  }
}

static int8_t mask_to_combo_slot(uint8_t mask) {
  if (mask == (BIT_UP | BIT_DOWN)) return (int8_t)SLOT_COMBO_UP_DOWN;
  if (mask == (BIT_UP | BIT_SELECT)) return (int8_t)SLOT_COMBO_UP_SELECT;
  if (mask == (BIT_SELECT | BIT_DOWN)) return (int8_t)SLOT_COMBO_SELECT_DOWN;
  if (model_back_chords_enabled()) {
    if (mask == (BIT_BACK | BIT_UP)) return (int8_t)SLOT_COMBO_BACK_UP;
    if (mask == (BIT_BACK | BIT_SELECT)) return (int8_t)SLOT_COMBO_BACK_SELECT;
    if (mask == (BIT_BACK | BIT_DOWN)) return (int8_t)SLOT_COMBO_BACK_DOWN;
  }
  return -1;
}

static void notify_back_shift(void) {
  bool active = model_back_chords_enabled() &&
                (s_back_shift_locked || ((s_held_mask & BIT_BACK) != 0));
  if (active != s_back_shift_reported) {
    s_back_shift_reported = active;
    if (s_cb.on_back_shift_changed) {
      s_cb.on_back_shift_changed(active);
    }
  }
}

static void cancel_back_double_timer(void) {
  if (s_back_double_timer) {
    app_timer_cancel(s_back_double_timer);
    s_back_double_timer = NULL;
  }
}

static void back_double_timeout_cb(void *data) {
  (void)data;
  s_back_double_timer = NULL;
  if (s_cb.on_slot_trigger) {
    s_cb.on_slot_trigger(SLOT_BACK);
  }
}

static void cancel_chord_timer(void) {
  if (s_chord_timer) {
    app_timer_cancel(s_chord_timer);
    s_chord_timer = NULL;
  }
  s_pending_combo_slot = -1;
}

static void idle_tick_cb(void *data) {
  (void)data;
  s_idle_timer = NULL;
  if (s_idle_total_ms <= 0) return;

  s_idle_remaining_ms -= IDLE_TICK_MS;
  if (s_idle_remaining_ms <= 0) {
    if (s_cb.on_idle_progress) s_cb.on_idle_progress(0);
    if (s_cb.on_exit) s_cb.on_exit();
    return;
  }

  int16_t pct = (int16_t)((s_idle_remaining_ms * 100) / s_idle_total_ms);
  if (s_cb.on_idle_progress) s_cb.on_idle_progress(pct);
  s_idle_timer = app_timer_register(IDLE_TICK_MS, idle_tick_cb, NULL);
}

static void settings_lease_expired_cb(void *data) {
  (void)data;
  s_settings_lease_timer = NULL;
  s_settings_open = false;
  input_reset_idle_timer();
}

void input_set_settings_open(bool open) {
  if (s_settings_lease_timer) {
    app_timer_cancel(s_settings_lease_timer);
    s_settings_lease_timer = NULL;
  }
  s_settings_open = open;
  if (open) {
    // Pause auto-exit while settings is open; auto-resume after 35s if no heartbeat arrives
    if (s_idle_timer) {
      app_timer_cancel(s_idle_timer);
      s_idle_timer = NULL;
    }
    s_idle_total_ms = 0;
    s_idle_remaining_ms = 0;
    if (s_cb.on_idle_progress) s_cb.on_idle_progress(-1);
    s_settings_lease_timer = app_timer_register(SETTINGS_LEASE_MS, settings_lease_expired_cb, NULL);
  } else {
    input_reset_idle_timer();
  }
}

void input_reset_idle_timer(void) {
  if (s_idle_timer) {
    app_timer_cancel(s_idle_timer);
    s_idle_timer = NULL;
  }

  if (s_settings_open) {
    s_idle_total_ms = 0;
    s_idle_remaining_ms = 0;
    if (s_cb.on_idle_progress) s_cb.on_idle_progress(-1);
    return;
  }

  const LayoutState *st = s_cb.get_state ? s_cb.get_state() : NULL;
  const LauncherModel *m = model_get();
  bool should_run = false;
  if (st && m->globals.back_timeout_sec > 0) {
    should_run = model_profile_has_back_action(st->profile) || m->globals.always_auto_exit;
  }

  if (!should_run) {
    s_idle_total_ms = 0;
    s_idle_remaining_ms = 0;
    if (s_cb.on_idle_progress) s_cb.on_idle_progress(-1);
    return;
  }

  s_idle_total_ms = (int32_t)m->globals.back_timeout_sec * 1000;
  s_idle_remaining_ms = s_idle_total_ms;
  if (s_cb.on_idle_progress) s_cb.on_idle_progress(100);
  s_idle_timer = app_timer_register(IDLE_TICK_MS, idle_tick_cb, NULL);
}

static void chord_timer_cb(void *data) {
  (void)data;
  s_chord_timer = NULL;
  if (s_pending_combo_slot < 0) return;

  SlotId combo = (SlotId)s_pending_combo_slot;
  s_pending_combo_slot = -1;

  const LayoutState *st = s_cb.get_state ? s_cb.get_state() : NULL;
  const LauncherSlot *sl = st ? model_get_slot(st->profile, combo) : NULL;
  if (sl && sl->kind != SLOT_KIND_NONE) {
    // Assigned combo: fire immediately once chord hold window completes
    s_combo_fired = true;
    s_latched_combo_slot = -1;
    if (s_cb.on_slot_trigger) {
      s_cb.on_slot_trigger(combo);
    }
  } else {
    // Unassigned combo: buzz to acknowledge chord, then open Assign Picker cleanly
    // once all held buttons are released so SELECT cannot leak into the picker.
    s_latched_combo_slot = (int8_t)combo;
    vibes_short_pulse();
  }
}

static void raw_down_handler(ClickRecognizerRef recognizer, void *context) {
  (void)context;
  ButtonId btn = click_recognizer_get_button_id(recognizer);
  const LayoutState *st = s_cb.get_state ? s_cb.get_state() : NULL;
  if (!st) return;

  input_reset_idle_timer();

  // When a submenu pill is open: BACK closes submenu, right buttons select sub-item on release.
  if (st->open_submenu_slot >= 0) {
    if (btn == BUTTON_ID_BACK) {
      s_swallow_back_up = true;
      if (s_cb.on_submenu_close) s_cb.on_submenu_close();
      return;
    }
    s_pending_sub_idx = (btn == BUTTON_ID_UP) ? 0 : (btn == BUTTON_ID_SELECT) ? 1 : 2;
    return;
  }

  // Handle second press of double-BACK exit immediately when BACK chords are enabled
  if (btn == BUTTON_ID_BACK && s_back_double_timer) {
    cancel_back_double_timer();
    s_swallow_back_up = true;
    s_back_shift_locked = false;
    notify_back_shift();
    if (s_cb.on_exit) s_cb.on_exit();
    return;
  }

  uint8_t bit = button_to_bit(btn);
  if (s_held_mask == 0) {
    s_multi_seen = false;
    s_combo_fired = false;
    s_latched_combo_slot = -1;
  }
  s_held_mask |= bit;

  if (btn == BUTTON_ID_BACK) {
    notify_back_shift();
  }

  // Count how many subscribed buttons are currently held
  int count = ((s_held_mask & BIT_UP) ? 1 : 0) +
              ((s_held_mask & BIT_SELECT) ? 1 : 0) +
              ((s_held_mask & BIT_DOWN) ? 1 : 0) +
              ((s_held_mask & BIT_BACK) ? 1 : 0);

  if (count >= 2) {
    s_multi_seen = true;
    cancel_back_double_timer();
    cancel_chord_timer();
    int8_t combo = mask_to_combo_slot(s_held_mask);
    if (combo >= 0) {
      s_latched_combo_slot = combo;
      uint32_t hold_ms = (uint32_t)model_get()->globals.combo_window_ms_10 * 10;
      if (hold_ms < 80) hold_ms = 80;
      if (hold_ms > 600) hold_ms = 600;
      s_pending_combo_slot = combo;
      s_chord_timer = app_timer_register(hold_ms, chord_timer_cb, NULL);
    }
    return;
  }

  // Always defer single-button actions to raw_up_handler (release) so chords
  // can always be pressed cleanly regardless of assignment state.
}

static void raw_up_handler(ClickRecognizerRef recognizer, void *context) {
  (void)context;
  ButtonId btn = click_recognizer_get_button_id(recognizer);
  const LayoutState *st = s_cb.get_state ? s_cb.get_state() : NULL;

  if (btn == BUTTON_ID_BACK && s_swallow_back_up) {
    s_swallow_back_up = false;
    s_held_mask &= (uint8_t)(~BIT_BACK);
    notify_back_shift();
    return;
  }

  if (s_pending_sub_idx >= 0 && btn != BUTTON_ID_BACK) {
    uint8_t idx = (uint8_t)s_pending_sub_idx;
    s_pending_sub_idx = -1;
    if (st && st->open_submenu_slot >= 0 && s_cb.on_submenu_item) {
      s_cb.on_submenu_item((SlotId)st->open_submenu_slot, idx);
    }
    return;
  }

  uint8_t bit = button_to_bit(btn);

  bool was_only_button = (s_held_mask == bit) && !s_multi_seen;
  s_held_mask &= (uint8_t)(~bit);

  // Cancel chord hold timer if user released early (still triggers latched combo on final release)
  if (s_chord_timer) {
    cancel_chord_timer();
  }

  if (btn == BUTTON_ID_BACK) {
    notify_back_shift();
  }

  if (s_held_mask == 0) {
    int8_t combo_to_fire = (!s_combo_fired) ? s_latched_combo_slot : -1;
    bool fire_single = was_only_button && !s_combo_fired && (combo_to_fire < 0);
    s_multi_seen = false;
    s_combo_fired = false;
    s_latched_combo_slot = -1;

    if (st && st->open_submenu_slot < 0) {
      if (combo_to_fire >= 0) {
        s_back_shift_locked = false;
        notify_back_shift();
        if (s_cb.on_slot_trigger) s_cb.on_slot_trigger((SlotId)combo_to_fire);
      } else if (fire_single) {
        if (btn == BUTTON_ID_BACK) {
          if (s_back_shift_locked) {
            // Dismiss touch-locked BACK shift overlay cleanly instead of exiting
            s_back_shift_locked = false;
            notify_back_shift();
          } else if (model_profile_has_back_action(st->profile)) {
            if (model_get()->globals.double_back_exit) {
              cancel_back_double_timer();
              s_back_double_timer = app_timer_register(BACK_DOUBLE_WINDOW_MS, back_double_timeout_cb, NULL);
            } else if (s_cb.on_slot_trigger) {
              s_cb.on_slot_trigger(SLOT_BACK);
            }
          } else {
            if (s_cb.on_exit) s_cb.on_exit();
          }
        } else if (s_back_shift_locked && model_back_chords_enabled()) {
          s_back_shift_locked = false;
          notify_back_shift();
          if (s_cb.on_slot_trigger) s_cb.on_slot_trigger(button_to_back_chord(btn));
        } else {
          if (s_cb.on_slot_trigger) s_cb.on_slot_trigger(button_to_slot(btn));
        }
      }
    }
  }
}

static void back_single_handler(ClickRecognizerRef recognizer, void *context) {
  (void)recognizer;
  (void)context;
  const LayoutState *st = s_cb.get_state ? s_cb.get_state() : NULL;
  if (!st) return;

  input_reset_idle_timer();

  // BACK always closes an open submenu first
  if (st->open_submenu_slot >= 0) {
    if (s_cb.on_submenu_close) s_cb.on_submenu_close();
    return;
  }

  if (model_profile_has_back_action(st->profile)) {
    if (s_cb.on_slot_trigger) s_cb.on_slot_trigger(SLOT_BACK);
  } else {
    if (s_cb.on_exit) s_cb.on_exit();
  }
}

static void back_double_handler(ClickRecognizerRef recognizer, void *context) {
  (void)recognizer;
  (void)context;
  if (s_cb.on_exit) s_cb.on_exit();
}

static void click_config_provider(void *context) {
  (void)context;
  window_raw_click_subscribe(BUTTON_ID_UP, raw_down_handler, raw_up_handler, NULL);
  window_raw_click_subscribe(BUTTON_ID_SELECT, raw_down_handler, raw_up_handler, NULL);
  window_raw_click_subscribe(BUTTON_ID_DOWN, raw_down_handler, raw_up_handler, NULL);

  if (model_back_chords_enabled()) {
    window_raw_click_subscribe(BUTTON_ID_BACK, raw_down_handler, raw_up_handler, NULL);
  } else {
    window_single_click_subscribe(BUTTON_ID_BACK, back_single_handler);
    const LayoutState *st = s_cb.get_state ? s_cb.get_state() : NULL;
    if (st && model_profile_has_back_action(st->profile) && model_get()->globals.double_back_exit) {
      window_multi_click_subscribe(BUTTON_ID_BACK, 2, 2, 260, true, back_double_handler);
    }
  }
}

#if defined(PBL_TOUCH)
static void touch_handler(const TouchEvent *event, void *context) {
  (void)context;
  if (!event || !s_cb.get_state || !s_cb.get_bounds) return;

  const LayoutState *st = s_cb.get_state();
  GRect bounds = GRectZero;
  s_cb.get_bounds(&bounds);

  switch (event->type) {
    case TouchEvent_Touchdown: {
      input_reset_idle_timer();
      cancel_touch_long_timer();
      s_touch_long_fired = false;
      s_touch_down_pt = GPoint(event->x, event->y);
      s_touch_down_hit = layout_hit_test(bounds, st, s_touch_down_pt);
      if (s_touch_down_hit.kind == HIT_SLOT || s_touch_down_hit.kind == HIT_SUB_ITEM) {
        s_touch_long_timer = app_timer_register(TOUCH_LONG_PRESS_MS, touch_long_press_cb, NULL);
      }
      break;
    }

    case TouchEvent_PositionUpdate: {
      if (s_touch_long_timer) {
        int dx = event->x - s_touch_down_pt.x;
        int dy = event->y - s_touch_down_pt.y;
        if (dx * dx + dy * dy > TOUCH_DRIFT_LIMIT_SQ) {
          cancel_touch_long_timer();
        }
      }
      break;
    }

    case TouchEvent_Liftoff: {
      cancel_touch_long_timer();
      if (s_touch_long_fired) {
        s_touch_long_fired = false;
        return;
      }

      input_reset_idle_timer();
      HitResult hit = layout_hit_test(bounds, st, GPoint(event->x, event->y));
      switch (hit.kind) {
        case HIT_BACK_SHIFT_TOGGLE:
          if (model_back_chords_enabled()) {
            s_back_shift_locked = !s_back_shift_locked;
            notify_back_shift();
          }
          break;
        case HIT_SLOT:
          if (s_back_shift_locked) {
            s_back_shift_locked = false;
            notify_back_shift();
            if (hit.slot == SLOT_BACK) break;
          }
          if (s_cb.on_slot_trigger) s_cb.on_slot_trigger(hit.slot);
          break;
        case HIT_SUB_ITEM:
          if (s_cb.on_submenu_item) s_cb.on_submenu_item(hit.slot, hit.sub_idx);
          break;
        case HIT_DISMISS_SUBMENU:
          if (s_cb.on_submenu_close) s_cb.on_submenu_close();
          break;
        case HIT_NONE:
        default:
          break;
      }
      break;
    }
  }
}
#endif

void input_init(Window *window, InputCallbacks callbacks) {
  s_cb = callbacks;
  s_held_mask = 0;
  s_multi_seen = false;
  s_combo_fired = false;
  s_pending_combo_slot = -1;

  window_set_click_config_provider(window, click_config_provider);

#if defined(PBL_TOUCH)
  window_set_touch_bridge_disabled(window, true);
#endif
}

void input_set_active(bool active) {
  if (active) {
#if defined(PBL_TOUCH)
    if (!s_touch_subscribed && touch_service_is_enabled()) {
      touch_service_subscribe(touch_handler, NULL);
      s_touch_subscribed = true;
    }
#endif
    input_reset_idle_timer();
  } else {
    cancel_chord_timer();
    cancel_back_double_timer();
    s_held_mask = 0;
    s_multi_seen = false;
    s_combo_fired = false;
    s_latched_combo_slot = -1;
    s_pending_sub_idx = -1;
    s_swallow_back_up = false;
    s_back_shift_locked = false;
    notify_back_shift();
    if (s_idle_timer) {
      app_timer_cancel(s_idle_timer);
      s_idle_timer = NULL;
    }
#if defined(PBL_TOUCH)
    cancel_touch_long_timer();
    s_touch_long_fired = false;
    if (s_touch_subscribed) {
      touch_service_unsubscribe();
      s_touch_subscribed = false;
    }
#endif
  }
}

void input_reconfigure(Window *window) {
  // Keep the press in progress: the firmware still delivers the raw up after the click
  // config is re-applied, so a press that spans a phone sync message must still fire.
  if (!model_back_chords_enabled()) {
    s_back_shift_locked = false;
  }
  notify_back_shift();
  window_set_click_config_provider(window, click_config_provider);
  input_reset_idle_timer();
}

void input_deinit(void) {
  cancel_chord_timer();
  cancel_back_double_timer();
  s_back_shift_locked = false;
  s_back_shift_reported = false;
  s_swallow_back_up = false;
  if (s_settings_lease_timer) {
    app_timer_cancel(s_settings_lease_timer);
    s_settings_lease_timer = NULL;
  }
  s_settings_open = false;
  if (s_idle_timer) {
    app_timer_cancel(s_idle_timer);
    s_idle_timer = NULL;
  }
#if defined(PBL_TOUCH)
  cancel_touch_long_timer();
  s_touch_long_fired = false;
  if (s_touch_subscribed) {
    touch_service_unsubscribe();
    s_touch_subscribed = false;
  }
#endif
}
