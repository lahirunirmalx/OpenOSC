#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <strings.h>

// What tells a browser's request for this module from one a foreign page made it send. No ESP-IDF
// here: the rules alone, also run on a host.
namespace openosc::companion::http {
// Host as a client that opened this module by `name` sends it: the name, case-insensitive, with the
// port its connection arrived on or none (a browser leaves the default port out). A DNS name may end
// in its root dot.
inline bool hostIs(const char *host, const char *name, uint16_t port, bool dnsName) {
    const size_t size = std::strlen(name);
    if (!size || strncasecmp(host, name, size)) return false;
    const char *rest = host + size;
    if (dnsName && *rest == '.') ++rest;
    if (!*rest) return true;
    char suffix[8];
    std::snprintf(suffix, sizeof suffix, ":%u", unsigned(port));
    return !std::strcmp(rest, suffix);
}
// The names this module's pages are opened by: the address the connection arrived on (empty: not
// known) and its mDNS name. Any other Host is another site's name that resolved to this module (DNS
// rebinding: that site's page would be this module's origin to the browser) or, on the access point,
// a name its catch-all DNS answered.
inline bool ownHost(const char *host, const char *address, const char *mdnsName, uint16_t port) {
    return (*address && hostIs(host, address, port, false)) || hostIs(host, mdnsName, port, true);
}

// The first bytes of a raw SCPI connection. Any page can make a browser open that port (a
// cross-protocol request): the lines of an HTTP request's body, or text carried in a TLS hello (a
// session ticket), would be taken as commands. Browser: the bytes begin with a method a browser sends
// and its space, or with a TLS handshake record (0x16, no SCPI character). Scpi: they cannot become
// either. Undecided: they are the beginning of a method so far (never a whole command: no method
// holds a line end).
enum class Opening : uint8_t { Undecided, Scpi, Browser };
inline constexpr size_t OpeningBytes = 8; // "OPTIONS ", the longest.
inline Opening opening(const uint8_t *bytes, size_t size) {
    static constexpr const char *Methods[] = {"GET ", "HEAD ", "POST ", "PUT ", "DELETE ", "OPTIONS ", "PATCH "};
    constexpr uint8_t TlsHandshake = 0x16;
    if (size && bytes[0] == TlsHandshake) return Opening::Browser;
    bool begun = false;
    for (const char *method : Methods) {
        const size_t length = std::strlen(method);
        if (size >= length) {
            if (!std::memcmp(bytes, method, length)) return Opening::Browser;
        } else if (!std::memcmp(bytes, method, size)) begun = true;
    }
    return begun ? Opening::Undecided : Opening::Scpi;
}
} // namespace openosc::companion::http
