// The window list from macOS (window_list.hpp): damaged entries are left out and never throw.
#include "wsm/window_list.hpp"

#include <cstdio>
#include <string>

using wsm::runtime::parse_window_list;

static int failures = 0;
static void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}

int main() {
    const std::string good = "12|501|0|-40|25|800|600|Notes|com.apple.Notes|7;";
    const auto all = parse_window_list(good + "13|502|101|1|2|3|4|Finder|com.apple.finder|0;");
    check(all.size() == 2, "two entries");
    check(all.size() == 2 && all[0].wid == 12 && all[0].pid == 501 && all[0].layer == 0 && all[0].x == -40 && all[0].y == 25 &&
          all[0].w == 800 && all[0].h == 600 && all[0].owner == "Notes" && all[0].bundle == "com.apple.Notes" && all[0].parent == 7,
          "every field of an entry");
    check(all.size() == 2 && all[1].wid == 13 && all[1].layer == 101, "entries keep their order");
    const auto shorter = parse_window_list("12|501|0|0|0|800|600|Notes");
    check(shorter.size() == 1 && shorter[0].bundle.empty() && shorter[0].parent == 0, "bundle and parent may be missing");
    check(parse_window_list("").empty() && parse_window_list("\x01").empty(), "no windows, or disconnected");
    for (const char* bad : {"ssh: connect failed;", "ssh: a|b|c|d|e|f|g|h|i|0;", "12|501|0|NaN|0|800|600|Notes|b|0;",
                            "99999999999999|501|0|0|0|800|600|Notes|b|0;", "12|501|0|0|0|2147483647|600|Notes|b|0;",
                            "12|501|0|undefined|0|800|600|Notes|b|0;", "|||||||||;", "12|501|0;"})
        check(parse_window_list(bad + good).size() == 1, bad);
    std::printf(failures ? "%d failed\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
