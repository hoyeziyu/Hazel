project(Sandbox)

# Add source files (.cpp only)
set (SANDBOX_SOURCES
    "src/SandboxApp.cpp"
    "src/ExampleLayer.cpp"
)

# Define executable
add_executable(${PROJECT_NAME} ${SANDBOX_SOURCES})
hazel_set_output_dirs(${PROJECT_NAME})

# Set include directories
target_include_directories(${PROJECT_NAME} PRIVATE ${PROJECT_SOURCE_DIR}/src)
# Compiler standard
target_compile_features(${PROJECT_NAME} PUBLIC cxx_std_17)
# Link libraries
target_link_libraries(${PROJECT_NAME} Hazel::Engine)

# Copy assets next to Sandbox.exe so paths like assets/shaders/... resolve at runtime
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets"
        "$<TARGET_FILE_DIR:${PROJECT_NAME}>/assets"
    COMMENT "Copying Sandbox assets"
)
