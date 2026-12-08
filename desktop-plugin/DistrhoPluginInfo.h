// GPP Link for MPC 3 (controller mode) and other DAWs (VST3 and AU): the MPC plugin,
// on a computer. By BeatsbyLonza. MIT licence. Built with DPF (DISTRHO Plugin Framework, ISC licence).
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
#define DISTRHO_PLUGIN_WANT_STATE         1   // remembers a PICK FILE choice with the session
#define DISTRHO_PLUGIN_WANT_DIRECT_ACCESS 1   // the screen talks straight to the plugin's engine
#define DISTRHO_UI_FILE_BROWSER           1   // PICK FILE opens the computer's own file window
#define DISTRHO_UI_USER_RESIZABLE         1
#define DISTRHO_UI_USE_NANOVG             1
#define DISTRHO_UI_DEFAULT_WIDTH          1024
#define DISTRHO_UI_DEFAULT_HEIGHT         550
#define DISTRHO_PLUGIN_VST3_CATEGORIES    "Fx|Tools|Stereo"

#endif
