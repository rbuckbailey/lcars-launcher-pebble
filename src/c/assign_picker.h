#pragma once

#include <pebble.h>
#include "model.h"

typedef struct {
  LaunchProfile profile;
  SlotId slot;
  uint8_t sub_idx;        // SUB_IDX_DIRECT or 0..2
  uint8_t kind;           // SLOT_KIND_NONE (cleared), SLOT_KIND_ACTION, or SLOT_KIND_SUBMENU
  uint8_t catalog_idx;    // 0..MAX_CATALOG_APPS-1 if locker app chosen, else 0xFF
  uint8_t builtin_target; // BuiltinTarget if system app/shortcut chosen, else 0
} AssignResult;

typedef void (*AssignCompleteCb)(const AssignResult *result);

void assign_picker_open(LaunchProfile profile, SlotId slot, uint8_t sub_idx,
                        bool show_clear, AssignCompleteCb on_complete);
bool assign_picker_is_open(void);
void assign_picker_refresh_catalog(void);
