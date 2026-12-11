#pragma once

#include <pebble.h>
#include "model.h"

#define CUSTOM_ICON_MAX_PIXELS 200
#define CUSTOM_ICON_PALETTE_SIZE 16

typedef struct __attribute__((packed)) {
  uint8_t width;
  uint8_t height;
  uint8_t bpp;      // 1 = monochrome tintable mask, 4 = 16-color GColor8 palette (idx 0 transparent)
  uint8_t valid;
  uint8_t palette[CUSTOM_ICON_PALETTE_SIZE];
  uint8_t pixels[CUSTOM_ICON_MAX_PIXELS];
} CustomIconRecord;

void icons_init(void);
void icons_clear_all(void);

// Store a fetched/uploaded custom icon into RAM + persist (idx: 0..MAX_CUSTOM_ICONS-1)
bool icons_store_custom(uint8_t idx, uint8_t width, uint8_t height, uint8_t bpp,
                        const uint8_t *payload, size_t payload_len);

// Draw either a built-in vector icon (0..127) or custom icon (128..135) centered at `center`
// inside a `size x size` box, using `ink` color for monochrome/vector glyphs.
void icons_draw(GContext *ctx, uint8_t icon_id, GPoint center, int size, GColor ink, GColor bg);
