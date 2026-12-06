/* The implementation of miniaudio, with only what Ritournelle uses: playback devices.
   Systems: WASAPI then DirectSound (Windows), Core Audio (macOS), PulseAudio (which PipeWire provides too)
   then ALSA (Linux). On Linux the libraries are loaded at run time: no development package is needed. */
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE
#define MA_ENABLE_ONLY_SPECIFIC_BACKENDS
#define MA_ENABLE_WASAPI
#define MA_ENABLE_DSOUND
#define MA_ENABLE_COREAUDIO
#define MA_ENABLE_PULSEAUDIO
#define MA_ENABLE_ALSA
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
