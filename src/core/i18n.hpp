#pragma once

// Device name for user-visible texts.
#ifdef PORTAL_TARGET_RG40XXV
#define PORTAL_DEVICE_NAME "Anbernic RG40XXV"
#define PORTAL_DEVICE_NAME_UC "ANBERNIC RG40XXV"
#elif defined(PORTAL_TARGET_TG3040)
#define PORTAL_DEVICE_NAME "Trimui Brick"
#define PORTAL_DEVICE_NAME_UC "TRIMUI BRICK"
#elif defined(PORTAL_TARGET_TG5040)
#define PORTAL_DEVICE_NAME "Trimui Smart Pro"
#define PORTAL_DEVICE_NAME_UC "TRIMUI SMART PRO"
#else
#define PORTAL_DEVICE_NAME "Trimui Smart Pro S"
#define PORTAL_DEVICE_NAME_UC "TRIMUI SMART PRO S"
#endif

#include <string>

#include "core/config.hpp"

namespace portal {

// Loads per-language translation files from <assets_root>/lang/<code>.lang.
// Built-in English/German strings always remain available as fallbacks.
void init_i18n(const std::string& assets_root);

const char* tr(Language lang, const char* key);

}  // namespace portal
