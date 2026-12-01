/**
 * @file time.cpp
 * @brief PdaApps::installTime() and PdaApps::checkTime(): the time of the PDA
 * from NTP and the Time app (Arduino-TimeServices, TinyNTP).
 *
 * The NtpTimeService is a global object: it owns the time engine, the NTP
 * sources, the NTP server and the background task of the NTP queries, which
 * all must live as long as the program.
 *
 * Why a file of its own (see also PdaApps.h): Arduino-TimeServices with its
 * GUI is large; together with the other apps the translation unit would be
 * too large for the ESP32 linker ("l32r: literal target out of range"), and
 * the other files do not need its headers. Without TINYOS_WITH_TIME the file
 * is empty.
 */
#include "PdaApps.h"

#if TINYOS_WITH_TIME
#include "TinyOS/Apps/NtpTimeService.h"

static tinyos::NtpTimeService ntpTime;

void PdaApps::installTime(tinyos::TinyOS& os) { ntpTime.install(os, TINYOS_NTP_PORT); }

void PdaApps::checkTime() { ntpTime.checkTime(); }
#endif
