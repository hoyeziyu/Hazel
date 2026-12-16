# QuickJS (quickjs-ng) static library. The upstream CMake file forces a build
# type and -Werror, so the engine compiles only the interpreter sources.
set(HAZEL_QUICKJS_ROOT "${CMAKE_SOURCE_DIR}/vendor/quickjs")

add_library(qjs STATIC
    "${HAZEL_QUICKJS_ROOT}/cutils.c"
    "${HAZEL_QUICKJS_ROOT}/libregexp.c"
    "${HAZEL_QUICKJS_ROOT}/libunicode.c"
    "${HAZEL_QUICKJS_ROOT}/quickjs.c"
    "${HAZEL_QUICKJS_ROOT}/xsum.c"
)

target_include_directories(qjs PUBLIC "${HAZEL_QUICKJS_ROOT}")
target_compile_definitions(qjs PRIVATE WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0601 _CRT_SECURE_NO_WARNINGS)
set_target_properties(qjs PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)

if(MSVC)
    target_compile_options(qjs PRIVATE /w /utf-8)
else()
    target_compile_options(qjs PRIVATE -w)
endif()

add_library(qjs::qjs ALIAS qjs)
