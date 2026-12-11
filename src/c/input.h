#pragma once

#include <pebble.h>
#include "model.h"
#include "layout.h"

typedef struct {
  void (*on_slot_trigger)(SlotId slot);
  void (*on_slot_edit)(SlotId slot);
  void (*on_submenu_item)(SlotId submenu_slot, uint8_t sub_idx);
  void (*on_submenu_item_edit)(SlotId submenu_slot, uint8_t sub_idx);
  void (*on_submenu_close)(void);
  void (*on_exit)(void);
  void (*on_idle_progress)(int16_t pct_remaining);
  void (*on_back_shift_changed)(bool active);
  const LayoutState *(*get_state)(void);
  void (*get_bounds)(GRect *out);
} InputCallbacks;

void input_init(Window *window, InputCallbacks callbacks);
void input_deinit(void);
void input_reconfigure(Window *window);
void input_set_active(bool active);
void input_set_settings_open(bool open);
void input_reset_idle_timer(void);
