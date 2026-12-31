#pragma once
#include <stdbool.h>
#include <stdint.h>

// This is the complete set of operations available to the voice session.
// No raw key, URL, filename, credentials or arbitrary command payload.
typedef enum {
    VC_DESKTOP,VC_TIMETABLE,VC_TODAY,VC_TOMORROW,VC_WEEK,VC_NEXT_WEEK,
    VC_NETWORK,VC_FILES,VC_AI,VC_SYSTEM,VC_SETTINGS,VC_ENV,VC_MOTION,
    VC_BRIGHTER,VC_DIMMER,VC_BRIGHTNESS,VC_AUTO,VC_OVERLAY,VC_BACKGROUND,
    VC_SCREEN_ON,VC_SCREEN_OFF,VC_WEATHER,VC_COUNT
} VoiceAction;
typedef struct {VoiceAction action;int percent;} VoiceCommand;
typedef struct {bool ok;char text[96];} VoiceAnswer;
VoiceAnswer leo_voice_submit(VoiceCommand command);
bool voice_session_active(void);
bool voice_local_active(void);
