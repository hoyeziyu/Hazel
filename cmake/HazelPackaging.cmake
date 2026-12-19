# Install the runnable Windows apps that POST_BUILD already laid out next to each exe.
# CPack then zips that install tree. Tests and benchmarks stay out of the package.

set(CPACK_PACKAGE_NAME "Hazel")
set(CPACK_PACKAGE_VENDOR "Hazel")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Hazel game engine (Windows + OpenGL)")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/hoho965191737/Hazel")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_SOURCE_DIR}/LICENSE")
set(CPACK_GENERATOR "ZIP")
set(CPACK_PACKAGE_FILE_NAME "Hazel-${PROJECT_VERSION}-Windows")
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY ON)
set(CPACK_ARCHIVE_COMPONENT_INSTALL OFF)

install(FILES
    "${CMAKE_SOURCE_DIR}/README.md"
    "${CMAKE_SOURCE_DIR}/LICENSE"
    DESTINATION .
)

# install(CODE) runs in script mode, where CMAKE_SOURCE_DIR is empty.
# Bake the bin root at configure time and keep the config name for install time.
set(HAZEL_PACKAGE_BIN_ROOT "${CMAKE_SOURCE_DIR}/bin")
install(CODE "
    set(_config \"\${CMAKE_INSTALL_CONFIG_NAME}\")
    if(NOT _config)
        set(_config \"Release\")
    endif()

    set(_bin \"${HAZEL_PACKAGE_BIN_ROOT}/\${_config}-windows-x86_64\")
    foreach(_app Hazelnut Hazel-Runtime Hazel-Launcher Sandbox Tools)
        set(_src \"\${_bin}/\${_app}\")
        if(NOT EXISTS \"\${_src}\")
            message(WARNING \"Skip packaging \${_app}: \${_src} is missing\")
            continue()
        endif()

        file(INSTALL
            DESTINATION \"\${CMAKE_INSTALL_PREFIX}\"
            TYPE DIRECTORY
            FILES \"\${_src}\"
            PATTERN \"*.pdb\" EXCLUDE
            PATTERN \"*.ilk\" EXCLUDE
            PATTERN \"*.exp\" EXCLUDE
            PATTERN \"*.log\" EXCLUDE
            PATTERN \"*.err\" EXCLUDE
            PATTERN \"shots\" EXCLUDE
            PATTERN \"Intermediates\" EXCLUDE
        )
    endforeach()
")

include(CPack)
