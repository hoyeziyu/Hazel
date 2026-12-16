# Compile Sample TypeScript into one JavaScript file for QuickJS.
set(HAZEL_SAMPLE_SCRIPT_DIR "${CMAKE_SOURCE_DIR}/Hazelnut/SampleProject/assets/Scripts")

add_custom_target(HazelTypeScriptBuild ALL
    COMMAND cmd /c npx --yes -p typescript@5.7.2 tsc -p "${HAZEL_SAMPLE_SCRIPT_DIR}/tsconfig.json"
    WORKING_DIRECTORY "${HAZEL_SAMPLE_SCRIPT_DIR}"
    COMMENT "Compiling Sample TypeScript scripts"
    VERBATIM
)

function(hazel_deploy_scripting_runtime target_name)
    add_dependencies(${target_name} HazelTypeScriptBuild)
endfunction()
