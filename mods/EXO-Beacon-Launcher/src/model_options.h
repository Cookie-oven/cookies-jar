/* EXO Beacon Launcher model policy. See LICENSE for original code licensing.
 *
 * EXO_AUTO_MODELS selects per-unit topology detection in the unified release.
 * The older fixed-profile flags remain for regression fixtures. They do not
 * override a detected profile when automatic handling is enabled.
 */
#ifndef EXO_BEACON_MODEL_OPTIONS_H
#define EXO_BEACON_MODEL_OPTIONS_H
#ifndef EXO_AUTO_MODELS
#define EXO_AUTO_MODELS 1
#endif
#ifndef EXO_ENABLE_FEEDBACK
#define EXO_ENABLE_FEEDBACK 1
#endif
#ifndef EXO_NATIVE_AUDIO
#define EXO_NATIVE_AUDIO 1
#endif
#ifndef EXO_PRESERVE_MODEL_VISIBILITY
#define EXO_PRESERVE_MODEL_VISIBILITY 0
#endif
#ifndef EXO_ALIGN_LOADED_LIGHTS
#define EXO_ALIGN_LOADED_LIGHTS 0
#endif
#define EXO_USE_LIGHT_LAYOUT (EXO_AUTO_MODELS || EXO_ALIGN_LOADED_LIGHTS)
#if EXO_PRESERVE_MODEL_VISIBILITY != 0 && EXO_PRESERVE_MODEL_VISIBILITY != 1
#error EXO_PRESERVE_MODEL_VISIBILITY must be 0 or 1
#endif
#if EXO_ALIGN_LOADED_LIGHTS != 0 && EXO_ALIGN_LOADED_LIGHTS != 1
#error EXO_ALIGN_LOADED_LIGHTS must be 0 or 1
#endif
#if EXO_ALIGN_LOADED_LIGHTS && !EXO_PRESERVE_MODEL_VISIBILITY
#error Concept Mech light alignment requires preservation of model visibility
#endif
#endif
