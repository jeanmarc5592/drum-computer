#pragma once

// Marks real-time entry points. Write it after the parameter list, because it belongs to the
// function type: void render (...) noexcept DC_NONBLOCKING;
// RealtimeSanitizer (Clang >= 20) checks every call made inside a function with this attribute;
// other compilers ignore the marker.
#if defined(__has_cpp_attribute)
    #if __has_cpp_attribute(clang::nonblocking)
        #define DC_NONBLOCKING [[clang::nonblocking]]
    #endif
#endif

#ifndef DC_NONBLOCKING
    #define DC_NONBLOCKING
#endif
