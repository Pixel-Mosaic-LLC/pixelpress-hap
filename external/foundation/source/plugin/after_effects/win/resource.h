//{{NO_DEPENDENCIES}}
// Microsoft Developer Studio generated include file.
// Used by IO_PiPL.rc
//

// Next default values for new objects
// 
#ifdef APSTUDIO_INVOKED
#ifndef APSTUDIO_READONLY_SYMBOLS
#define _APS_NEXT_RESOURCE_VALUE        101
#define _APS_NEXT_COMMAND_VALUE         40001
#define _APS_NEXT_CONTROL_VALUE         1000
#define _APS_NEXT_SYMED_VALUE           101
#endif
#endif

#ifndef IDC_STATIC
#define IDC_STATIC              -1
#endif

#define PLACEHOLDERx
#ifdef PLACEHOLDER
#define OPTIONS_CAPTION_NAME "Options"
#define AEX_FILE_DESCRIPTION "AfterEffects output module"
#define AEX_INTERNAL_NAME "AfterEffectsPlugin\0"
#define AEX_ORIGINAL_FILENAME "AEXPlugin.aex\0"
#define AEX_PRODUCT_NAME "AEXPlugin\0"
#elif defined(__GNUC__)
// MinGW windres doesn't join string literals: CMake writes the finished strings (FOUNDATION_RC_*)
#include "rc_strings.h"
#define OPTIONS_CAPTION_NAME FOUNDATION_RC_CAPTION
#define AEX_FILE_DESCRIPTION FOUNDATION_RC_DESCRIPTION
#define AEX_INTERNAL_NAME FOUNDATION_RC_INTERNAL_NAME
#define AEX_ORIGINAL_FILENAME FOUNDATION_RC_ORIGINAL_FILENAME
#define AEX_PRODUCT_NAME FOUNDATION_RC_PRODUCT_NAME
#else
#define OPTIONS_CAPTION_NAME FOUNDATION_CODEC_NAME##" Options"
#define AEX_FILE_DESCRIPTION "AfterEffects output module to export "##FOUNDATION_CODEC_NAME##"\0"
#define AEX_INTERNAL_NAME FOUNDATION_CODEC_NAME##"AfterEffectsPlugin\0"
#define AEX_ORIGINAL_FILENAME FOUNDATION_CODEC_NAME##"AEXPlugin.aex\0"
#define AEX_PRODUCT_NAME FOUNDATION_CODEC_NAME##"\0"
#endif
