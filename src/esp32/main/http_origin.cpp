#include "http_origin.hpp"
#include "http_host.hpp"
#include "local_name.hpp"
#include "lwip/sockets.h"
#include <cstdio>
#include <cstring>
#include <strings.h>

namespace openosc::companion {
namespace {
constexpr size_t HostBytes = 70;
// The address and port the request's connection arrived on, as a client that opened the page by its
// address has them in Host ("192.168.4.1", 80). False when the socket does not tell: the mDNS name
// alone names the module then.
bool arrivedOn(httpd_req_t *req, char (&address)[INET_ADDRSTRLEN], uint16_t &port) {
    address[0] = 0;
    port = 80;
    sockaddr_storage local{};
    socklen_t size = sizeof local;
    const int fd = httpd_req_to_sockfd(req);
    if (fd < 0 || getsockname(fd, reinterpret_cast<sockaddr *>(&local), &size) != 0) return false;
    in_addr ip{};
    if (local.ss_family == AF_INET) {
        const auto *v4 = reinterpret_cast<const sockaddr_in *>(&local);
        port = ntohs(v4->sin_port);
        ip = v4->sin_addr;
    }
#if LWIP_IPV6
    else if (local.ss_family == AF_INET6) {
        // The server listens on a dual-stack socket: an IPv4 client's address comes mapped (::ffff:a.b.c.d).
        static constexpr uint8_t Mapped[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff};
        const auto *v6 = reinterpret_cast<const sockaddr_in6 *>(&local);
        port = ntohs(v6->sin6_port);
        if (std::memcmp(&v6->sin6_addr, Mapped, sizeof Mapped)) return false;
        std::memcpy(&ip, reinterpret_cast<const uint8_t *>(&v6->sin6_addr) + sizeof Mapped, sizeof ip);
    }
#endif
    else return false;
    if (!inet_ntop(AF_INET, &ip, address, sizeof address)) address[0] = 0;
    return address[0] != 0;
}
const char *mdnsName(char (&name)[sizeof LocalName::Host + sizeof ".local"]) {
    std::snprintf(name, sizeof name, "%s.local", LocalName::Host);
    return name;
}
// Host into `host`. 0: the request has none. 1: this module's. -1: another name, or one too long to be ours.
int named(httpd_req_t *req, char (&host)[HostBytes]) {
    host[0] = 0;
    if (!httpd_req_get_hdr_value_len(req, "Host")) return 0;
    if (httpd_req_get_hdr_value_str(req, "Host", host, sizeof host) != ESP_OK) return -1;
    char address[INET_ADDRSTRLEN], name[sizeof LocalName::Host + sizeof ".local"];
    uint16_t port;
    arrivedOn(req, address, port);
    return http::ownHost(host, address, mdnsName(name), port) ? 1 : -1;
}
} // namespace

bool httpOwnHost(httpd_req_t *req) {
    char host[HostBytes];
    return named(req, host) >= 0;
}
esp_err_t httpRedirectHome(httpd_req_t *req) {
    char address[INET_ADDRSTRLEN], name[sizeof LocalName::Host + sizeof ".local"], location[160];
    uint16_t port;
    const char *home = arrivedOn(req, address, port) ? address : mdnsName(name);
    char authority[INET_ADDRSTRLEN + 8]; // The longer of the two names, ":65535".
    static_assert(sizeof "openosc.local:65535" <= sizeof authority && sizeof LocalName::Host <= sizeof "openosc", "the mDNS name and a port fit");
    if (port == 80) std::snprintf(authority, sizeof authority, "%s", home);
    else std::snprintf(authority, sizeof authority, "%s:%u", home, unsigned(port));
    // The same page there; a target that is no path, or does not fit, goes to the first page.
    const int size = req->uri[0] == '/' ? std::snprintf(location, sizeof location, "http://%s%s", authority, req->uri) : -1;
    if (size < 0 || size >= int(sizeof location)) std::snprintf(location, sizeof location, "http://%s/", authority);
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", location);
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, nullptr, 0);
}
bool httpSameOrigin(httpd_req_t *req) {
    char origin[80], host[HostBytes], expected[80];
    const int own = named(req, host);
    if (own < 0) return false;
    if (!httpd_req_get_hdr_value_len(req, "Origin")) return true;
    if (!own || httpd_req_get_hdr_value_str(req, "Origin", origin, sizeof origin) != ESP_OK) return false;
    const int size = std::snprintf(expected, sizeof expected, "http://%s", host);
    return size >= 0 && size < int(sizeof expected) && !strcasecmp(origin, expected);
}
}
