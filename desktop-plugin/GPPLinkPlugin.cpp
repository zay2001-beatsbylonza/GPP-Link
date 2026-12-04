// GPP Link for MPC 3 (controller mode) and other DAWs: the sound side. By BeatsbyLonza. MIT licence.
// Audio passes straight through, plus the cassette preview while it plays. All the work
// (see GPPLinkEngine.hpp) runs on the engine's own thread, started when the DAW turns
// the plugin on.
#include "GPPLinkEngine.hpp"   // first: on Windows winsock2.h must come before windows.h
#include "DistrhoPlugin.hpp"

START_NAMESPACE_DISTRHO

class GPPLinkPlugin : public Plugin
{
public:
    GPPLinkPlugin() : Plugin(0, 0, 1) {}

    gpplink::Engine engine;

protected:
    const char* getLabel() const override { return "GPPLink"; }
    const char* getDescription() const override
    {
        return "Move beats between MPC 3, the Beats folder on your computer and Get Producers Paid.";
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
    void setState(const char* key, const char* value) override
    {
        if (std::strcmp(key, "file") == 0) engine.setPinned(value ? value : "");
    }

    void activate() override
    {
        engine.setSampleRate(getSampleRate());
        engine.start();
    }
    void sampleRateChanged(double sr) override { engine.setSampleRate(sr); }

    void run(const float** inputs, float** outputs, uint32_t frames) override
    {
        engine.process(inputs, outputs, frames);
    }

private:
    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GPPLinkPlugin)
};

Plugin* createPlugin() { return new GPPLinkPlugin(); }

// for the screen (direct access)
gpplink::Engine* gppEngine(void* plugin) { return plugin ? &static_cast<GPPLinkPlugin*>(plugin)->engine : nullptr; }

END_NAMESPACE_DISTRHO
