# Local compatibility modification to SFML 3.0.2, not a spatial algorithm.
# New macOS versions can return null from CGDisplayModeCopyPixelEncoding.
# Use the modern desktop default (32 bpp) before CFStringCompare/CFRelease.
set(source "${SFML_SOURCE_DIR}/src/SFML/Window/macOS/cg_sf_conversion.mm")
file(READ "${source}" contents)
set(original "    CFStringRef pixEnc = CGDisplayModeCopyPixelEncoding(mode);")
set(patched "${original}\n    // CloudIndex macOS compatibility guard (modified SFML source).\n    if (!pixEnc)\n        return 32;")
string(FIND "${contents}" "CloudIndex macOS compatibility guard" already_patched)
if(already_patched EQUAL -1)
    string(FIND "${contents}" "${original}" match)
    if(match EQUAL -1)
        message(FATAL_ERROR "SFML macOS compatibility patch no longer matches the pinned source")
    endif()
    string(REPLACE "${original}" "${patched}" contents "${contents}")
    file(WRITE "${source}" "${contents}")
endif()
