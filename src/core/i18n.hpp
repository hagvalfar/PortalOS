#pragma once

#include <string>

#include "core/config.hpp"

namespace portal {

// Loads per-language translation files from <assets_root>/lang/<code>.lang.
// Built-in English/German strings always remain available as fallbacks.
void init_i18n(const std::string& assets_root);

const char* tr(Language lang, const char* key);

}  // namespace portal
