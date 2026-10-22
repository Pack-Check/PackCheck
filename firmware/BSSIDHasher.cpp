#include "BSSIDHasher.h"
#include <mbedtls/md.h>
#include "SecurityManager.h"
// TEMPORARY TEST KEY.
// We will move this out of the firmware source when we do secure secret storage.


String hashBSSID(const String& bssid)
{
    String hmacKey = securityManager.getHmacKey();

    if (hmacKey.isEmpty())
    {
        Serial.println("ERROR: HMAC secret not provisioned.");
        return "";
    }

    String canonicalBssid = bssid;
    canonicalBssid.trim();
    canonicalBssid.toLowerCase();

    const mbedtls_md_info_t* mdInfo =
        mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);

    if (mdInfo == nullptr)
    {
        Serial.println("ERROR: SHA-256 unavailable.");
        return "";
    }

    unsigned char hmac[32];

    int result = mbedtls_md_hmac(
        mdInfo,
        reinterpret_cast<const unsigned char*>(hmacKey.c_str()),
        hmacKey.length(),
        reinterpret_cast<const unsigned char*>(canonicalBssid.c_str()),
        canonicalBssid.length(),
        hmac
    );

    if (result != 0)
    {
        Serial.println("ERROR: HMAC calculation failed.");
        return "";
    }

    char hexHash[65];

    for (int i = 0; i < 32; i++)
    {
        sprintf(&hexHash[i * 2], "%02x", hmac[i]);
    }

    hexHash[64] = '\0';

    return String(hexHash);
}