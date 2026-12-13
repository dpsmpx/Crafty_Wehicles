// Single translation unit: preserve internal linkage and avoid parsing the
// header-heavy engine separately for each JNI group. No JNI ABI changes.
#include "native_app_state.inc"
#include "native_lifecycle.inc"
#include "native_frame.inc"
#include "native_gallery_benchmark.inc"
#include "native_audio.inc"
#include "native_editor.inc"
#include "native_replay.inc"
#include "native_storage.inc"
#include "native_catalog_discovery.inc"
