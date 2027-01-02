cmake_minimum_required(VERSION 3.16)
set(PROJECT_VER "1.0.0")
# Build only what main needs.
set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# The updater compares this name, so do not change it between versions.
project(zexa-player)
