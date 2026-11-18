cmake_minimum_required(VERSION 3.16)

# Shared components come from the sentinel-components submodule at components/ (sapp_*,
# tab5_board, ...). ESP-IDF adds a project's components/ dir to the search path automatically;
# run `git submodule update --init` after cloning.
#
# Build only what div's `main` actually requires (recursively), not every component found
# under components/. This keeps the KVM-only capture components (tc358743, usb_host_uvc) out
# of the build.
set(COMPONENTS main)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# The project name is what Sentinel matches when a newer build is installed ("Update") and
# what its update check compares; keep it stable.
project(sentinel-div)

# Built for size (the image has to fit Sentinel's free pool), but LVGL's software renderer is
# what the on-screen UI waits on: -O2 for that one component.
idf_component_get_property(lvgl_lib lvgl__lvgl COMPONENT_LIB)
target_compile_options(${lvgl_lib} PRIVATE -O2)
