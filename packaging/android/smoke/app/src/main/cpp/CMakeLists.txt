# native code of an app that builds against the Prefab package of the archive
cmake_minimum_required(VERSION 3.22)
project(smoke C)

find_package(monero_c REQUIRED CONFIG)

add_library(smoke SHARED smoke.c)
target_link_libraries(smoke monero_c::monero_c)
