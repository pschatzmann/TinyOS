#pragma once
// Compatibility header for the desktop build: TinyEMail includes
// <TinyFontsGPU.h>, which the published TinyFonts does not provide. It is only
// added to the include path when TinyFonts has no such header (see
// cmake/Dependencies.cmake).
#include "TinyGPU.h"
#include "TinyFonts.h"
#include "TinyFonts/Integrations/TinyGPU.h"
#include "TinyFonts/Fonts/Lato8.h"
#include "TinyFonts/Fonts/Lato10.h"
#include "TinyFonts/Fonts/Lato12.h"
#include "TinyFonts/Fonts/Lato16.h"
#include "TinyFonts/Fonts/Lato32.h"
