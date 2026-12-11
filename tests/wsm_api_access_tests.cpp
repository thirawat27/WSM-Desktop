// Who may use the daemon's API, which requests run side by side, and reading macOS's network check.
#include "wsm/port_forwards.hpp"
#include "wsm/api_access.hpp"
#include "wsm/guest_network.hpp"
#include <map>
#include <cstdio>
using namespace wsm::runtime;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

static std::string request(const char* first, const char* headers) { return std::string(first) + " HTTP/1.1\r\n" + headers + "\r\n"; }

int main() {
    // WSM's own page, its programs, and scripts.
    CHECK(api_request_allowed(request("POST /api/vm/stop", "Host: 127.0.0.1:17421\r\nOrigin: http://127.0.0.1:17421\r\nSec-Fetch-Site: same-origin\r\n")));
    CHECK(api_request_allowed(request("POST /api/vm/start", "Host: 127.0.0.1\r\nContent-Length: 0\r\n")));
    CHECK(api_request_allowed(request("GET /api/health", "host:localhost:17421\r\n")));
    CHECK(api_request_allowed(request("GET /", "Host: localhost:17421\r\nSec-Fetch-Site: cross-site\r\n")));
    // A web site, plainly, by a form or picture without Origin, sandboxed, and by DNS rebinding.
    CHECK(!api_request_allowed(request("POST /api/provision/delete", "Host: 127.0.0.1:17421\r\nOrigin: https://example.com\r\n")));
    CHECK(!api_request_allowed(request("GET /api/apps", "Host: 127.0.0.1:17421\r\nSec-Fetch-Site: cross-site\r\n")));
    CHECK(!api_request_allowed(request("POST /api/vm/stop", "Host: 127.0.0.1:17421\r\nOrigin: null\r\n")));
    CHECK(!api_request_allowed(request("POST /api/vm/stop", "Host: evil.example:17421\r\n")));
    CHECK(!api_request_allowed(request("POST /api/vm/stop", "Host: 127.0.0.1:17421\r\nOrigin: http://127.0.0.1:3000\r\n")));
    CHECK(!api_request_allowed(request("POST /api/vm/stop", "Host: 127.0.0.1:17421\r\nORIGIN: http://127.0.0.1:17421.example.com\r\n")));
    // A header named in the body is no header.
    CHECK(api_request_allowed(request("POST /api/apps/launch", "Host: 127.0.0.1\r\n") + "x\r\nOrigin: https://example.com\r\n"));

    CHECK(api_request_independent("GET", "/api/vm/status") && !api_request_independent("POST", "/api/vm/stop"));
    CHECK(api_request_independent("GET", "/ui/app.js") && api_request_independent("POST", "/api/usb/attach"));
    CHECK(!api_request_independent("POST", "/api/setup/storage") && !api_request_independent("GET", "/api/apps"));
    CHECK(api_request_uses_apps("/api/apps") && api_request_uses_apps("/api/apps/launch"));
    CHECK(!api_request_uses_apps("/api/apps/install/status") && !api_request_uses_apps("/api/settings/start-menu-folder"));

    CHECK(url_decode("a%20b+c%2Fd") == "a b c/d");
    CHECK(url_decode("%zz%4") == "%zz%4");                        // used to end the daemon

    auto n = parse_guest_network("TIME 1000\nADDRESS 10.0.2.15\nGATEWAY 10.0.2.2\nWEB 200 0.040632 0.050941\nSHARE mounted\n", 1075);
    CHECK(n.answered && n.address == "10.0.2.15" && n.gateway == "10.0.2.2" && n.internet && n.dns_ms == 41 && n.connect_ms == 10);
    CHECK(n.clock_behind_s == 75 && n.share == "mounted");
    n = parse_guest_network("TIME 1000\nADDRESS \nGATEWAY \nWEB 000 0.000000 0.000000\nSHARE broken\n", 1000);
    CHECK(n.answered && n.address.empty() && !n.internet && n.dns_ms == -1 && n.share == "broken");
    CHECK(!parse_guest_network("", 5).answered);
    {
        using namespace wsm::runtime;
        const std::vector<int> ours{17421, 2222};
        const std::vector<PortForward> have{{8080, 80, false}};
        CHECK(port_forward_problem({3000, 3000, false}, have, ours).empty());
        CHECK(!port_forward_problem({8080, 81, false}, have, ours).empty());       // taken in the list
        CHECK(!port_forward_problem({2222, 80, false}, have, ours).empty());       // WSM's own
        CHECK(!port_forward_problem({80, 80, false}, have, ours).empty() && !port_forward_problem({70000, 80, false}, have, ours).empty());
        CHECK(!port_forward_problem({3000, 0, false}, have, ours).empty());
        CHECK(port_forward_problem({3022, 22, false}, have, ours).empty() && !port_forward_problem({3022, 22, true}, have, ours).empty());
        const std::vector<PortForward> all{{8080, 80, false}, {3000, 3000, true}};
        CHECK(parse_port_forwards(port_forwards_text(all)) == all);
        CHECK(parse_port_forwards("8080 80 pc\r\nrubbish\n1 2\n8080 81 pc\n9000 90 everyone\n9001 91 lan -x\n").size() == 2);

        // A QEMU that behaves like the real one: says something only when it fails.
        std::map<std::string, std::string> rules;
        std::string busy;
        int commands = 0;
        const auto qemu = [&](const std::string& c, std::string& printed) {
            ++commands;
            const auto at = c.rfind(' ');
            const std::string rule = c.substr(at + 1);
            if (c.rfind("hostfwd_add net0 ", 0) == 0) {
                const std::string host = rule.substr(0, rule.find("-:"));
                if (host == busy || rules.count(host)) printed = "could not set up host forwarding rule\\r\\n";
                else { rules[host] = rule.substr(rule.find("-:") + 2); printed.clear(); }
            } else printed = rules.erase(rule) ? "host forwarding rule removed" : "not found";
            return true;
        };
        PortForwards live;
        rules["tcp:127.0.0.1:8080"] = "80";                  // from WSM's last run
        CHECK(live.apply(all, qemu).empty());
        CHECK(rules.size() == 2 && rules["tcp:127.0.0.1:8080"] == "80" && rules["tcp:0.0.0.0:3000"] == "3000");
        commands = 0;
        CHECK(live.apply(all, qemu).empty() && commands == 0);     // nothing to change
        CHECK(live.apply({all[1]}, qemu).empty() && rules.size() == 1);
        busy = "tcp:127.0.0.1:8080";
        CHECK(live.apply(all, qemu) == std::vector<int>{8080});
        busy.clear();
        CHECK(live.apply(all, qemu).empty() && rules.size() == 2);
        rules.clear(); live.macos_restarted();
        CHECK(live.apply(all, qemu).empty() && rules.size() == 2);
    }
    printf(failures ? "%d failures\n" : "all passed\n", failures);
    return failures != 0;
}
