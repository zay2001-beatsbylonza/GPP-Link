// GPP Link Desktop (VST3 and AU): send a bounced beat from your DAW to Get Producers Paid,
// your Beats folder or an MPC, through the GPP Link hub. By BeatsbyLonza. MIT licence.
// Built with DPF (DISTRHO Plugin Framework, ISC licence).
#ifndef DISTRHO_PLUGIN_INFO_H_INCLUDED
#define DISTRHO_PLUGIN_INFO_H_INCLUDED

#define DISTRHO_PLUGIN_BRAND   "BeatsbyLonza"
#define DISTRHO_PLUGIN_NAME    "GPP Link"
#define DISTRHO_PLUGIN_URI     "https://github.com/zay2001-beatsbylonza/GPP-Link"
#define DISTRHO_PLUGIN_CLAP_ID "com.beatsbylonza.gpplink.desktop"

// AU codes (4 characters each): manufacturer, plugin
#define DISTRHO_PLUGIN_BRAND_ID  Bbyl
#define DISTRHO_PLUGIN_UNIQUE_ID GpLk

#define DISTRHO_PLUGIN_HAS_UI             1
#define DISTRHO_PLUGIN_IS_RT_SAFE         1
#define DISTRHO_PLUGIN_NUM_INPUTS         2
#define DISTRHO_PLUGIN_NUM_OUTPUTS        2
#define DISTRHO_PLUGIN_WANT_STATE         1   // remembers the picked file with the session
#define DISTRHO_UI_FILE_BROWSER           1   // PICK FILE opens the computer's own file window
#define DISTRHO_UI_USER_RESIZABLE         1
#define DISTRHO_UI_USE_NANOVG             1
#define DISTRHO_UI_DEFAULT_WIDTH          720
#define DISTRHO_UI_DEFAULT_HEIGHT         450
#define DISTRHO_PLUGIN_VST3_CATEGORIES    "Fx|Tools|Stereo"

#endif
