# dc_apply_sanitizers (<target>)
# Adds sanitizer flags to a target according to DC_ENABLE_SANITIZERS and DC_ENABLE_RTSAN.
function (dc_apply_sanitizers target)
    if (DC_ENABLE_SANITIZERS)
        if (MSVC)
            target_compile_options (${target} PRIVATE /fsanitize=address)
        else()
            target_compile_options (${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
            target_link_options (${target} PRIVATE -fsanitize=address,undefined)

            if (CMAKE_CXX_COMPILER_ID MATCHES "Clang")
                # Narrow exceptions for third-party code; see the file for each reason.
                target_compile_options (${target} PRIVATE
                    "-fsanitize-ignorelist=${CMAKE_CURRENT_FUNCTION_LIST_DIR}/ubsan-ignorelist.txt")
            endif()
        endif()
    endif()

    if (DC_ENABLE_RTSAN)
        if (MSVC OR NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
            message (FATAL_ERROR "RealtimeSanitizer needs Clang >= 20 and is not available on Windows")
        endif()
        target_compile_options (${target} PRIVATE -fsanitize=realtime)
        target_link_options (${target} PRIVATE -fsanitize=realtime)

        if (APPLE)
            # Homebrew Clang emits Objective-C msgSend stubs that the system linker cannot resolve
            # in JUCE's .mm files (compiled as CXX). The flags only matter for those files, so the
            # driver's "unused argument" note for plain C++ files is expected here.
            target_compile_options (${target} PRIVATE
                -fno-objc-msgsend-selector-stubs
                -fno-objc-msgsend-class-selector-stubs
                -Wno-unused-command-line-argument)
        endif()
    endif()
endfunction()

# dc_apply_warnings (<target>)
# Strict warnings for our own code (never applied to JUCE or other dependencies).
function (dc_apply_warnings target)
    if (MSVC)
        target_compile_options (${target} PRIVATE /W4 /WX /permissive-)
    else()
        target_compile_options (${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion -Werror)
    endif()
endfunction()
