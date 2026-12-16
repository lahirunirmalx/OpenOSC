// Wireless Module request screening (src/esp32/main/http_host.hpp):
// - a page is served only under the module's own names: the address the connection arrived on and
//   the mDNS name, case-insensitive, with the default port left out or the arrival port given;
// - any other Host (DNS rebinding, the access point's catch-all DNS) is not the module's;
// - the raw SCPI port drops a browser's opening (an HTTP method and its space, or a TLS hello) and
//   passes SCPI, waiting only while the bytes so far are the start of a method.
#include "../../src/esp32/main/http_host.hpp"
#include <cstring>
#include <initializer_list>
#include <unity.h>

using namespace openosc::companion::http;

namespace {
Opening open(const char *text) { return opening(reinterpret_cast<const uint8_t *>(text), std::strlen(text)); }

void test_own_address_and_name_pass() {
    TEST_ASSERT_TRUE(ownHost("192.168.4.1", "192.168.4.1", "openosc.local", 80));
    TEST_ASSERT_TRUE(ownHost("192.168.4.1:80", "192.168.4.1", "openosc.local", 80));
    TEST_ASSERT_TRUE(ownHost("openosc.local", "192.168.4.1", "openosc.local", 80));
    TEST_ASSERT_TRUE(ownHost("OpenOSC.Local", "192.168.4.1", "openosc.local", 80));
    TEST_ASSERT_TRUE(ownHost("openosc.local.", "192.168.4.1", "openosc.local", 80)); // The DNS root dot.
    TEST_ASSERT_TRUE(ownHost("openosc.local:8080", "", "openosc.local", 8080));
}
void test_other_names_fail() {
    TEST_ASSERT_FALSE(ownHost("attacker.example", "192.168.4.1", "openosc.local", 80));
    TEST_ASSERT_FALSE(ownHost("connectivitycheck.gstatic.com", "192.168.4.1", "openosc.local", 80));
    TEST_ASSERT_FALSE(ownHost("openosc.local.attacker.example", "192.168.4.1", "openosc.local", 80));
    TEST_ASSERT_FALSE(ownHost("192.168.4.10", "192.168.4.1", "openosc.local", 80));
    TEST_ASSERT_FALSE(ownHost("192.168.4.1.", "192.168.4.1", "openosc.local", 80)); // An address has no root dot.
    TEST_ASSERT_FALSE(ownHost("192.168.4.1:8080", "192.168.4.1", "openosc.local", 80)); // Not the arrival port.
    TEST_ASSERT_FALSE(ownHost("192.168.4.1:80x", "192.168.4.1", "openosc.local", 80));
    TEST_ASSERT_FALSE(ownHost("", "", "openosc.local", 80));
}
void test_unknown_address_leaves_only_the_mdns_name() {
    TEST_ASSERT_FALSE(ownHost("192.168.4.1", "", "openosc.local", 80));
    TEST_ASSERT_TRUE(ownHost("openosc.local", "", "openosc.local", 80));
}
void test_browser_openings_are_dropped() {
    for (const char *text : {"GET / HTTP/1.1", "POST /x", "PUT ", "DELETE ", "OPTIONS ", "PATCH /", "HEAD /"})
        TEST_ASSERT_EQUAL_INT(int(Opening::Browser), int(open(text)));
    const uint8_t hello[] = {0x16, 0x03, 0x01};
    TEST_ASSERT_EQUAL_INT(int(Opening::Browser), int(opening(hello, sizeof hello)));
}
void test_scpi_passes() {
    for (const char *text : {"*IDN?\n", "MEAS:VOLT?\n", ":SYST:ERR?\n", "GETX", "PUTS", "OPT?\n", "\n"})
        TEST_ASSERT_EQUAL_INT(int(Opening::Scpi), int(open(text)));
}
void test_method_prefix_waits() {
    for (const char *text : {"G", "GE", "GET", "P", "PO", "OPTIONS", "DEL"})
        TEST_ASSERT_EQUAL_INT(int(Opening::Undecided), int(open(text)));
    const uint8_t none[1]{};
    TEST_ASSERT_EQUAL_INT(int(Opening::Undecided), int(opening(none, 0))); // Nothing yet: wait.
}
void test_opening_buffer_holds_the_longest_method() { TEST_ASSERT_EQUAL_UINT(std::strlen("OPTIONS "), OpeningBytes); }
} // namespace

void setUp() {}
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_own_address_and_name_pass);
    RUN_TEST(test_other_names_fail);
    RUN_TEST(test_unknown_address_leaves_only_the_mdns_name);
    RUN_TEST(test_browser_openings_are_dropped);
    RUN_TEST(test_scpi_passes);
    RUN_TEST(test_method_prefix_waits);
    RUN_TEST(test_opening_buffer_holds_the_longest_method);
    return UNITY_END();
}
