#include "layout.h"

GColor layout_palette_color(PaletteColorId id, bool ds9_style) {
#if defined(PBL_COLOR)
  if (ds9_style) {
    // Deep Space Nine / Cardassian (Terok Nor) warm amber, terracotta, muted slate-violet
    static const uint8_t ds9_colors[PAL_COUNT] = {
      GColorRajahARGB8,          // PAL_GOLD: warm Cardassian amber
      GColorOrangeARGB8,         // PAL_PEACH: burnt terracotta
      GColorLibertyARGB8,        // PAL_LAVENDER: Cardassian slate-violet
      GColorPictonBlueARGB8,     // PAL_SKY: sensor cyan-blue
      GColorSunsetOrangeARGB8,   // PAL_CORAL: Cardassian alert red-orange
      GColorBrassARGB8,          // PAL_MINT: metallic olive-gold
      GColorChromeYellowARGB8,   // PAL_AMBER: bright gold
      GColorLightGrayARGB8,      // PAL_SLATE: metallic hull gray
    };
    return (GColor){ .argb = ds9_colors[id % PAL_COUNT] };
  } else {
    // Classic TNG / Voyager LCARS palette
    static const uint8_t lcars_colors[PAL_COUNT] = {
      GColorChromeYellowARGB8,   // PAL_GOLD
      GColorRajahARGB8,          // PAL_PEACH
      GColorBabyBlueEyesARGB8,   // PAL_LAVENDER
      GColorPictonBlueARGB8,     // PAL_SKY
      GColorSunsetOrangeARGB8,   // PAL_CORAL
      GColorMelonARGB8,          // PAL_MINT / warm salmon
      GColorOrangeARGB8,         // PAL_AMBER
      GColorLightGrayARGB8,      // PAL_SLATE
    };
    return (GColor){ .argb = lcars_colors[id % PAL_COUNT] };
  }
#else
  (void)id;
  (void)ds9_style;
  return GColorWhite;
#endif
}

GColor layout_ink_for_fill(GColor fill) {
#if defined(PBL_COLOR)
  int r = (fill.argb >> 4) & 3;
  int g = (fill.argb >> 2) & 3;
  int b = fill.argb & 3;
  int lum = r * 3 + g * 5 + b * 2; // 0..30
  return (lum >= 12) ? GColorBlack : GColorWhite;
#else
  return gcolor_equal(fill, GColorWhite) ? GColorBlack : GColorWhite;
#endif
}
