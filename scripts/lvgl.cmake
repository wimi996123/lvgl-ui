cmake_minimum_required(VERSION 3.25)
set(rev "2d4f6d437706e2033b07379863cac0b8e07068af")
set(expected "cabe6a8bb56ea08ae9fff05f8ec434082a5a20ea388e052c8b55e52e710d661c")
set(cache "${CMAKE_CURRENT_LIST_DIR}/../build/deps")
set(archive "${cache}/lvgl-${rev}.zip")
set(lvgl_root "${cache}/lvgl-${rev}")
if(NOT EXISTS "${archive}")
    if(NOT CMAKE_SCRIPT_MODE_FILE)
        message(FATAL_ERROR "Run cmake -P scripts/lvgl.cmake from the skill root first. See doc/preview.md for offline setup.")
    endif()
    file(MAKE_DIRECTORY "${cache}")
    message(STATUS "Downloading LVGL ${rev} (~117 MiB) from GitHub")
    if(WIN32)
        find_program(pwsh NAMES pwsh REQUIRED)
        execute_process(COMMAND "${pwsh}" -NoProfile -NonInteractive -Command
            "Invoke-WebRequest -Uri https://codeload.github.com/lvgl/lvgl/zip/${rev} -OutFile lvgl-${rev}.zip.part -TimeoutSec 300 -ErrorAction Stop"
            WORKING_DIRECTORY "${cache}" COMMAND_ERROR_IS_FATAL ANY)
    else()
        find_program(curl NAMES curl REQUIRED)
        execute_process(COMMAND "${curl}"
            --fail --location --silent --show-error
            --proto "=https" --proto-redir "=https" --tlsv1.2
            --connect-timeout 30 --max-time 300
            --retry 2 --retry-delay 2 --retry-max-time 300
            --output "${archive}.part"
            "https://codeload.github.com/lvgl/lvgl/zip/${rev}"
            WORKING_DIRECTORY "${cache}" COMMAND_ERROR_IS_FATAL ANY)
    endif()
    file(SHA256 "${archive}.part" downloaded)
    if(NOT downloaded STREQUAL expected)
        message(FATAL_ERROR "Unverified download: ${downloaded}. Archive was not installed.")
    endif()
    file(RENAME "${archive}.part" "${archive}")
endif()
file(SHA256 "${archive}" actual)
if(NOT actual STREQUAL expected)
    message(FATAL_ERROR "Unexpected LVGL archive SHA256: ${actual}. Check the source before replacing ${archive}.")
endif()
if(NOT EXISTS "${lvgl_root}/.extracted")
    file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${cache}"
         PATTERNS "lvgl-${rev}/src/*" "lvgl-${rev}/include/*" "lvgl-${rev}/*.h" "lvgl-${rev}/LICENCE.txt" "lvgl-${rev}/COPYRIGHTS.md")
    if(NOT EXISTS "${lvgl_root}/lvgl.h" OR NOT EXISTS "${lvgl_root}/src/lv_init.c")
        message(FATAL_ERROR "Incomplete LVGL source tree")
    endif()
    file(TOUCH "${lvgl_root}/.extracted")
endif()
message(STATUS "LVGL: ${lvgl_root}")
