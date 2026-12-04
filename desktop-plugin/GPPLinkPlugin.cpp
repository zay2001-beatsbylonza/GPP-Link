// GPP Link Desktop: the sound side. By BeatsbyLonza. MIT licence.
// Audio passes straight through untouched; the plugin only remembers which file you picked.
// While it's on a track it checks in with the hub every few seconds, so the hub page
// shows "GPP Link desktop plugin: connected" (even with the plugin window closed).
// sockets first: on Windows winsock2.h has to come before anything that pulls in windows.h
#include "HubClient.hpp"
#include "DistrhoPlugin.hpp"

#include <atomic>
#include <chrono>
#include <memory>
#include <thread>

START_NAMESPACE_DISTRHO

class GPPLinkPlugin : public Plugin
{
public:
    GPPLinkPlugin() : Plugin(0, 0, 1)
    {
        // detached, with its own stop flag: closing the DAW never waits on the network
        std::shared_ptr<std::atomic<bool>> quit = quit_;
        std::thread([quit] {
            while (!*quit)
            {
                gpplink::hubRequest("GET", "/api/hello", "", nullptr, nullptr, 2);
                for (int i = 0; i < 50 && !*quit; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }).detach();
    }
    ~GPPLinkPlugin() override { *quit_ = true; }

protected:
    const char* getLabel() const override { return "GPPLink"; }
    const char* getDescription() const override
    {
        return "Send a bounced beat to Get Producers Paid, your Beats folder or an MPC, through the GPP Link hub.";
    }
    const char* getMaker() const override { return "BeatsbyLonza"; }
    const char* getHomePage() const override { return DISTRHO_PLUGIN_URI; }
    const char* getLicense() const override { return "MIT"; }
    uint32_t getVersion() const override { return d_version(1, 3, 0); }

    void initState(uint32_t index, State& state) override
    {
        if (index != 0) return;
        state.key = "file";
        state.label = "Picked file";
        state.defaultValue = "";
        state.hints = kStateIsHostReadable;
    }
    void setState(const char*, const char*) override {}   // only the screen uses it

    void run(const float** inputs, float** outputs, uint32_t frames) override
    {
        for (int c = 0; c < 2; ++c)
            if (outputs[c] != inputs[c])
                for (uint32_t i = 0; i < frames; ++i) outputs[c][i] = inputs[c][i];
    }

private:
    std::shared_ptr<std::atomic<bool>> quit_ = std::make_shared<std::atomic<bool>>(false);

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GPPLinkPlugin)
};

Plugin* createPlugin() { return new GPPLinkPlugin(); }

END_NAMESPACE_DISTRHO
