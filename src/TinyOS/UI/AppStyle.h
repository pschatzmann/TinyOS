#pragma once
/**
 * @file AppStyle.h
 * @brief The look of the TinyOS apps, the same as the e-mail app
 * (TinyEMailGUI): a 56 pixel app bar in the primary color (black in dark
 * mode), a grey screen with white cards for the rows of lists, and black text
 * with grey hints in the entry fields.
 */
#include "TinyOS/Config.h"
#include "TinyOS/UI/SystemTheme.h"

namespace tinyos {

struct AppStyle {
  /// Height of the app bar.
  static constexpr int32_t kBarHeight = 56;
  /// Height of a row (a card) in a list.
  static constexpr int32_t kRowHeight = 56;
  /// Gap between the app bar and the first card.
  static constexpr int32_t kGap = 8;
  /// Margin left and right of the cards.
  static constexpr int32_t kMargin = 12;

  /// Height of the items of a menu below the app bar: 44 pixels, less on short
  /// screens so that all items fit (at least 28).
  static int32_t menuItemHeight(int32_t appHeight, int items) {
    if (items <= 0) return 44;
    int32_t h = (appHeight - kBarHeight - 8) / items;
    if (h > 44) h = 44;
    if (h < 28) h = 28;
    return h;
  }

  /// The grey behind the cards.
  static RGB screenColor(bool dark) { return dark ? RGB::fromRGB(48, 48, 48) : RGB::fromRGB(224, 224, 224); }
  /// The background of text ("paper"): white, the surface in dark mode.
  static RGB paperColor(const Theme& theme, bool dark) { return dark ? theme.colors.surface : RGB::fromRGB(255, 255, 255); }
  static bool isDark(const Theme& theme) {
    const RGB bg = theme.colors.background;
    return bg.getRed() + bg.getGreen() + bg.getBlue() < 3 * 128;
  }

  /// The app bar: the primary color with its text color; black in dark mode.
  static void styleAppBar(tinymd::AppBar<RGB>& bar, const Theme& theme) {
    if (isDark(theme)) {
      bar.setColorOverride(RGB::fromRGB(0, 0, 0), theme.colors.onSurface);
    } else {
      bar.setColorOverride(theme.colors.primary, theme.colors.onPrimary);
    }
  }

  /// An app bar over the width with the title, already styled.
  static tinymd::AppBar<RGB> appBar(int32_t width, const char* title, const Theme& theme) {
    tinymd::AppBar<RGB> bar(tinymd::Bounds(0, 0, width, kBarHeight), title);
    styleAppBar(bar, theme);
    return bar;
  }

  /// The bounds of a card of the list at y.
  static tinymd::Bounds card(int32_t width, int32_t y, int32_t height = kRowHeight) {
    return tinymd::Bounds(kMargin, y, width - 2 * kMargin, height);
  }

  /// A list row as a card: white (surface) background, the screen grey as the
  /// gap to the next card, title in Lato 12 and supporting text in Lato 8.
  static void styleCard(tinymd::ListItem<RGB>& row, const Theme& theme) {
    const bool dark = isDark(theme);
    row.setBackgroundColor(theme.colors.surface);
    row.setDivider(true);
    row.setDividerInset(false);
    row.setDividerColor(screenColor(dark));
    row.setTitleFont(SystemFonts::body());
    row.setSubtitleFont(SystemFonts::tiny());
    row.setTitleColor(dark ? theme.colors.onSurface : RGB::fromRGB(0, 0, 0));
  }

  /// Entry fields (TextField, TextArea): black text and grey hints; the colors
  /// of the theme in dark mode.
  template <class Field>
  static void styleField(Field& field, const Theme& theme) {
    const bool dark = isDark(theme);
    field.setColors(dark ? theme.colors.onSurface : RGB::fromRGB(0, 0, 0),
                    dark ? theme.colors.onSurfaceVariant : RGB::fromRGB(158, 158, 158));
  }
};

}  // namespace tinyos
