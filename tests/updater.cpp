#include "../src/update_policy.h"
#include <iostream>
int main() {
    using namespace social;
    const auto one = ParseStableTag("v0.1.1");
    const auto two = ParseStableTag("v0.1.12");
    const auto three = ParseStableTag("v0.2.0");
    if (!one || !two || !three || !(*three > *two && *two > *one)) return 1;
    for (auto v : {"", "v", "1.2.3", "v1.2", "v1.2.3.4", "v1..3", "v01.2.3", "v1.2.3-dev", "v1.2.3/", "v1.2.+3", "v100000.0.0", "v1.2.-1", "v1.2.3%2F"}) {
        if (ParseStableTag(v)) return 2;
    }
    if (!IsReleaseDigest("cd829cf38428389c8acc774ba7d25bac63945007df06996028fb9a5681f8132e")) return 3;
    if (IsReleaseDigest("abc") || IsReleaseDigest("Xd829cf38428389c8acc774ba7d25bac63945007df06996028fb9a5681f8132e")) return 4;
    std::cout << "19 release policy tests passed\n";
}
