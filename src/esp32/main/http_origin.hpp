#pragma once
#include "esp_http_server.h"

namespace openosc::companion {
// Host names this module: the address the request's connection arrived on, or its mDNS name
// (http_host.hpp). A request with no Host is no browser's and passes. Checked for every request, a
// GET too: under another name the page would belong to that name's site.
bool httpOwnHost(httpd_req_t *req);
// A GET that came under another name: 302 to the same path at the address its connection arrived on.
esp_err_t httpRedirectHome(httpd_req_t *req);
// A POST: under this module's own name and, when the browser says where it comes from, from a page
// of that same name.
bool httpSameOrigin(httpd_req_t *req);
}
