/**
 * @file phone.cpp
 * @brief PdaApps::installPhone(): the telephone of TinySIP (calls and text
 * messages over SIP).
 *
 * The PhoneService is a global object: it runs as a TinyOS service for as
 * long as the program runs, so the phone rings and takes messages whichever
 * app is shown (a call that comes in shows the Phone app).
 *
 * Why a file of its own (see also PdaApps.h): the telephone includes the SD
 * library of the Arduino core (SD_MMC.h), which cannot be in the translation
 * unit of the e-mail app (TinyFATFS), and the SIP stack with its audio
 * pipeline is large. Without TINYOS_WITH_PHONE the file is empty.
 */
#include "PdaApps.h"

#if TINYOS_WITH_PHONE
#include "TinyOS/Apps/PhoneApp.h"

void PdaApps::installPhone(tinyos::TinyOS& os, audio_tools::AudioStream& audio) {
  static tinyos::PhoneService phone(audio);  // created on the first call: only with a microphone
  phone.install(os);
}
#endif
