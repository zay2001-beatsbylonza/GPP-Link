// GPP Link for MPC 3 (controller mode): the engine against a real hub, as MPC 3 would use it.
// tests/controller_test.sh runs it (HOME points at a temporary folder).
#include "../desktop-plugin/GPPLinkEngine.hpp"
#include <cstdio>

using namespace gpplink;
static int fails = 0;
static void check(bool ok, const char* what, const std::string& got = "")
{
    std::printf("%s  %s%s%s\n", ok ? "PASS" : "FAIL", what, got.empty() ? "" : "  -> ", got.c_str());
    if (!ok) fails++;
}

template <class F> static EngineView waitFor(Engine& e, F cond, int secs)
{
    EngineView v;
    for (int i = 0; i < secs * 20; ++i)
    {
        e.view(v);
        if (cond(v)) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return v;
}

static int find(const std::vector<std::string>& v, const std::string& name)
{
    for (size_t i = 0; i < v.size(); ++i) if (v[i].compare(0, name.size(), name) == 0) return (int)i;
    return -1;
}

int main(int argc, char** argv)
{
    const std::string extra = argc > 1 ? argv[1] : "";
    Engine e;
    e.start();
    float bufL[256] = {}, bufR[256] = {};
    const float* in[2] = { bufL, bufR };
    float* out[2] = { bufL, bufR };
    e.setSampleRate(44100);

    EngineView v = waitFor(e, [](const EngineView& v) { return v.connected && !v.names[kListMac].empty() && !v.names[kListStems].empty() && !v.names[kListMpc].empty(); }, 15);
    check(v.connected, "finds the hub on this computer", v.status);
    const int beat = find(v.names[kListMac], "Night Drive.wav");
    check(beat >= 0, "lists the computer's beats (Computer Files)");
    check(find(v.names[kListStems], "Night Drive Stems") >= 0, "lists stems folders (Computer Stems)");
    check(find(v.names[kListMpc], "Export 1.wav") >= 0, "lists To Computer (From MPC)");

    // SEND TO MPC: the beat lands in From Computer, and shows on the RECEIVED tab
    e.setPick(kListMac, beat);
    e.press(kBtnToMpc);
    v = waitFor(e, [](const EngineView& v) { return find(v.names[kListRecv], "Night Drive.wav") >= 0 && !v.lit[kBtnToMpc]; }, 10);
    check(find(v.names[kListRecv], "Night Drive.wav") >= 0, "SEND TO MPC lands in From Computer", v.status);

    // SEND TO FOLDER and SEND TO GPP with the From MPC pick
    e.setPick(kListMpc, find(v.names[kListMpc], "Export 1.wav"));
    e.press(kBtnToFolder);
    v = waitFor(e, [](const EngineView& v) { return !v.lit[kBtnToFolder]; }, 10);
    check(v.status.find("Sent Export 1.wav") == 0, "SEND TO FOLDER", v.status);
    e.press(kBtnToGpp);
    v = waitFor(e, [](const EngineView& v) { return !v.lit[kBtnToGpp]; }, 10);
    check(v.status.find("Sent to GPP") == 0, "SEND TO GET PRODUCERS PAID", v.status);
    e.press(kBtnToStems);
    v = waitFor(e, [](const EngineView& v) { return !v.lit[kBtnToStems]; }, 10);
    check(v.status.find("Sent 2 stems") == 0, "SEND STEMS TO GET PRODUCERS PAID", v.status);

    // PICK FILE: a bounce anywhere goes to the top of From MPC
    if (!extra.empty())
    {
        e.setPinned(extra);
        v = waitFor(e, [](const EngineView& v) { return !v.names[kListMpc].empty() && v.names[kListMpc][0].find("(picked)") != std::string::npos; }, 5);
        check(!v.names[kListMpc].empty() && v.names[kListMpc][0].find("Bounce.wav") == 0 && v.pick[kListMpc] == 0, "PICK FILE goes to the top of From MPC",
              v.names[kListMpc].empty() ? "" : v.names[kListMpc][0]);
        e.press(kBtnToFolder);
        v = waitFor(e, [](const EngineView& v) { return !v.lit[kBtnToFolder]; }, 10);
        check(v.status.find("Sent Bounce.wav") == 0, "sends the picked file", v.status);
    }

    // RECEIVED tab: send the received beat back to the computer
    e.setPick(kListRecv, find(v.names[kListRecv], "Night Drive.wav"));
    e.press(kBtnRecvFolder);
    v = waitFor(e, [](const EngineView& v) { return !v.lit[kBtnRecvFolder]; }, 10);
    check(v.status.find("Sent Night Drive.wav") == 0, "RECEIVED: SEND TO FOLDER", v.status);

    // the cassette: PLAY the received beat (the hub turns it into WAV), feed some audio blocks
    e.press(kBtnPlay);
    for (int i = 0; i < 100; ++i) { e.process(in, out, 256); std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
    v = waitFor(e, [](const EngineView& v) { return v.lit[kBtnPlay] || v.status.find("Can't") != std::string::npos; }, 10);
    check(v.lit[kBtnPlay], "PLAY plays the cassette", v.status);
    e.press(kBtnPlay);
    v = waitFor(e, [](const EngineView& v) { return !v.lit[kBtnPlay]; }, 5);
    check(!v.lit[kBtnPlay], "PLAY again stops it", v.status);

    // something sent from the hub page (queued for "MPC Controller") arrives by itself
    std::printf("READY\n");
    std::fflush(stdout);
    v = waitFor(e, [](const EngineView& v) { return find(v.names[kListRecv], "Phone Pick.wav") >= 0; }, 15);
    check(find(v.names[kListRecv], "Phone Pick.wav") >= 0, "beats sent from the hub page arrive in From Computer", v.status);

    std::printf(fails ? "controller test: %d FAILED\n" : "controller test: all checks passed\n", fails);
    return fails ? 1 : 0;
}
