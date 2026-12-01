/* =========================================================
 * Module  : ota_config (net)
 * Purpose : Where firmware updates may come from.
 *           The cart refuses any OTA link that does not start
 *           with this prefix (plus: every image must carry a
 *           valid signature from the team's private key).
 * EDIT    : set YOUR GitHub account and the PUBLIC firmware
 *           repository (only signed .bin files go there; the
 *           source code repository stays private).
 *           Release link format:
 *           https://github.com/<user>/<repo>/releases/download/v0.13.1/packcheck.bin
 * ========================================================= */
#pragma once

namespace ota_config {

constexpr const char* URL_PREFIX =
        "https://github.com/Pack-Check/packcheck-firmware/releases/download/";

} // namespace ota_config
