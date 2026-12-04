// The GPP Link desktop plugin's sender against a real hub: tests/desktop_test.sh runs it.
#include "../desktop-plugin/DesktopLink.hpp"
#include <cstdio>
#include <thread>

using namespace gpplink;
static int fails = 0;
static void check(bool ok, const char* what, const std::string& got)
{
    std::printf("%s  %s%s%s\n", ok ? "PASS" : "FAIL", what, got.empty() ? "" : "  -> ", got.c_str());
    if (!ok) fails++;
}

static LinkView waitFor(DesktopLink& l, bool (*cond)(const LinkView&), int secs)
{
    LinkView v;
    for (int i = 0; i < secs * 10; ++i)
    {
        v = l.view();
        if (cond(v)) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return v;
}

int main(int argc, char** argv)
{
    if (argc < 2) { std::fprintf(stderr, "usage: desktop_link_test <beat file>\n"); return 2; }
    const std::string beat = argv[1];
    DesktopLink l;
    l.start();
    LinkView v = waitFor(l, [](const LinkView& v) { return v.hubOk && !v.mpcs.empty(); }, 10);
    check(v.hubOk, "finds the hub on this computer", v.hubName);
    check(v.mpcs.size() == 1 && v.mpcs[0] == "Live III", "lists the MPC that has GPP Link open", v.mpcs.empty() ? "" : v.mpcs[0]);
    check(!v.gppConnected, "Get Producers Paid not connected (test hub)", "");

    auto idle = [](const LinkView& v) { return !v.busy && v.status.find("Sending") == std::string::npos && !v.status.empty(); };
    check(l.send(Dest::Folder, beat), "SEND TO FOLDER starts", "");
    v = waitFor(l, idle, 10);
    check(v.status.find("From DAW/") != std::string::npos && !v.statusBad, "SEND TO FOLDER saves in From DAW", v.status);

    l.say("");
    check(l.send(Dest::Gpp, beat), "SEND TO GPP starts", "");
    v = waitFor(l, idle, 10);
    check(v.status.find("Get Producers Paid") != std::string::npos && !v.statusBad, "SEND TO GPP goes to the drafts folder", v.status);

    l.say("");
    check(l.send(Dest::Mpc, beat, "Live III"), "SEND TO MPC starts", "");
    v = waitFor(l, idle, 10);
    check(v.status.find("On its way to Live III") != std::string::npos && !v.statusBad, "SEND TO MPC queues it for the MPC", v.status);

    l.say("");
    check(l.send(Dest::Gpp, "/no/such/file.wav"), "a missing file", "");
    v = waitFor(l, idle, 10);
    check(v.statusBad, "says it can't open a missing file", v.status);

    l.stop();
    std::printf(fails ? "desktop link test: %d FAILED\n" : "desktop link test: all checks passed\n", fails);
    return fails ? 1 : 0;
}
