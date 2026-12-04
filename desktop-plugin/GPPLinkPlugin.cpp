// GPP Link Desktop: the sound side. By BeatsbyLonza. MIT licence.
// Audio passes straight through untouched; the plugin only remembers which file you picked.
#include "DistrhoPlugin.hpp"

START_NAMESPACE_DISTRHO

class GPPLinkPlugin : public Plugin
{
public:
    GPPLinkPlugin() : Plugin(0, 0, 1) {}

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
    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GPPLinkPlugin)
};

Plugin* createPlugin() { return new GPPLinkPlugin(); }

END_NAMESPACE_DISTRHO
