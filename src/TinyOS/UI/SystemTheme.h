#pragma once
// TinyFonts.h first: the Arduino library discovery finds a library by its top level header
#include "TinyFonts.h"
#include "TinyFonts/Fonts/Lato8.h"
#include "TinyFonts/Fonts/Lato10.h"
#include "TinyFonts/Fonts/Lato12.h"
#include "TinyFonts/Fonts/Lato16.h"
#include "TinyFonts/Fonts/Lato32.h"
#include "TinyFonts/Integrations/TinyGPU.h"
#include "TinyOS/Config.h"

namespace tinyos {

/// The TinyFonts fonts of the system (Lato, Latin-1).
struct SystemFonts {
  static tinyfonts::TinyGPUFont<RGB>& tiny() {
    static tinyfonts::TinyGPUFont<RGB> font(tinyfonts::Lato8);
    return font;
  }
  static tinyfonts::TinyGPUFont<RGB>& small() {
    static tinyfonts::TinyGPUFont<RGB> font(tinyfonts::Lato10);
    return font;
  }
  static tinyfonts::TinyGPUFont<RGB>& body() {
    static tinyfonts::TinyGPUFont<RGB> font(tinyfonts::Lato12);
    return font;
  }
  static tinyfonts::TinyGPUFont<RGB>& title() {
    static tinyfonts::TinyGPUFont<RGB> font(tinyfonts::Lato16);
    return font;
  }
  static tinyfonts::TinyGPUFont<RGB>& large() {
    static tinyfonts::TinyGPUFont<RGB> font(tinyfonts::Lato32);
    return font;
  }
};

/// The TinyFonts typography of the system, the same as the e-mail app:
/// label Lato 12, body Lato 16, title Lato 16, headline Lato 32.
inline tinymd::Typography<RGB> systemTypography() {
  return tinymd::Typography<RGB>{&SystemFonts::body(), &SystemFonts::title(), &SystemFonts::title(),
                                 &SystemFonts::large()};
}

/// A smaller TinyFonts typography for apps that are laid out for TinyGPU's
/// bitmap fonts (5x7, 8x8, 12x12, 16x24): label Lato 8, body Lato 10, title
/// Lato 12, headline Lato 32.
inline tinymd::Typography<RGB> compactTypography() {
  return tinymd::Typography<RGB>{&SystemFonts::tiny(), &SystemFonts::small(), &SystemFonts::body(),
                                 &SystemFonts::large()};
}

/// The system theme: the Material 3 baseline colors (light or dark) with the
/// TinyFonts typography (Lato).
inline Theme systemTheme(bool dark) {
  Theme theme = tinymd::defaultTheme<RGB>();
  theme.colors = dark ? tinymd::darkColorScheme<RGB>() : tinymd::lightColorScheme<RGB>();
  theme.typography = systemTypography();
  return theme;
}

// measuring text (TinyMaterialDesign): textWidth(), textHeight(), ellipsize()
using tinymd::ellipsize;
using tinymd::textHeight;
using tinymd::textWidth;

}  // namespace tinyos
