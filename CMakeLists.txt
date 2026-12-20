cmake_minimum_required(VERSION 3.22)

include(qpm_defines.cmake)

set(MOD_ID "autolighter")
set(ANDROID_PLATFORM 29)

project(${COMPILE_ID} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION FALSE)
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

add_compile_options(-fPIE -fPIC -fvisibility=hidden)
add_link_options(-Wl,--exclude-libs,ALL -Wl,--as-needed)

add_compile_definitions(
    VERSION="${MOD_VERSION}"
    MOD_ID="${MOD_ID}"
    UNITY_2021
    CORDL_RUNTIME_FIELD_NULL_CHECKS
)

add_library(
    ${COMPILE_ID}
    SHARED
    src/main.cpp
    src/AutoLighter.cpp
    ${EXTERN_DIR}/includes/beatsaber-hook/shared/inline-hook/And64InlineHook.cpp
)

target_compile_options(${COMPILE_ID} PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-frtti>
    $<$<COMPILE_LANGUAGE:CXX>:-fexceptions>
    $<$<COMPILE_LANGUAGE:CXX>:-fdeclspec>
)
target_include_directories(${COMPILE_ID} PRIVATE include src)
target_include_directories(${COMPILE_ID} PUBLIC ${SHARED_DIR})
target_link_libraries(${COMPILE_ID} PRIVATE -llog)

include(extern.cmake)
