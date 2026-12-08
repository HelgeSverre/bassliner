#ifndef BASSLINER_DISTRHO_PLUGIN_INFO_H
#define BASSLINER_DISTRHO_PLUGIN_INFO_H

#define DISTRHO_PLUGIN_BRAND "Helge Sverre"
#define DISTRHO_PLUGIN_NAME "Bassliner"
#define DISTRHO_PLUGIN_URI "https://helgesver.re/plugins/bassliner"
#define DISTRHO_PLUGIN_CLAP_ID "no.helgesverre.bassliner"
#define DISTRHO_PLUGIN_CLAP_FEATURES "instrument", "synthesizer", "mono", "stereo"

#define DISTRHO_PLUGIN_BRAND_ID Hlgs
#define DISTRHO_PLUGIN_UNIQUE_ID Bsln
#define DISTRHO_PLUGIN_AU_TYPE aumu
#define DISTRHO_PLUGIN_VST3_CATEGORIES "Instrument|Synth|Mono"
#define DISTRHO_PLUGIN_LV2_CATEGORY "lv2:InstrumentPlugin"

#define DISTRHO_PLUGIN_HAS_UI 1
#define DISTRHO_PLUGIN_IS_RT_SAFE 1
#define DISTRHO_PLUGIN_IS_SYNTH 1
#define DISTRHO_PLUGIN_NUM_INPUTS 0
#define DISTRHO_PLUGIN_NUM_OUTPUTS 2
#define DISTRHO_PLUGIN_WANT_MIDI_INPUT 1
#define DISTRHO_PLUGIN_WANT_PROGRAMS 1
#define DISTRHO_PLUGIN_WANT_STATE 1
#define DISTRHO_PLUGIN_WANT_FULL_STATE 1
// The sequencer, the LFOs and the delay follow the tempo and the position
// of the host.
#define DISTRHO_PLUGIN_WANT_TIMEPOS 1
// The editor reads the step that plays from the plugin instance.
#define DISTRHO_PLUGIN_WANT_DIRECT_ACCESS 1

#define DISTRHO_UI_DEFAULT_WIDTH 1240
#define DISTRHO_UI_DEFAULT_HEIGHT 934
#define DISTRHO_UI_FILE_BROWSER 0
#define DISTRHO_UI_USER_RESIZABLE 0
#define DISTRHO_UI_USE_NANOVG 1

#endif
