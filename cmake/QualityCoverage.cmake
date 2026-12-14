# Explicit current-configuration scope for changed-header analysis. This does not
# remove files from the quality corpus or infer exceptions from absent commands.
function(opendesigner_quality_quote output value)
    string(REPLACE "\\" "\\\\" value "${value}")
    string(REPLACE "\"" "\\\"" value "${value}")
    string(REPLACE "\n" "\\n" value "${value}")
    set(${output} "\"${value}\"" PARENT_SCOPE)
endfunction()

function(opendesigner_quality_coverage)
    if(OPENDESIGNER_REQUIRE_QUALITY_CONTEXTS)
        if(NOT OPENDESIGNER_BUILD_TESTS OR NOT OPENDESIGNER_ENABLE_BOX_SHADOW
                OR NOT CMAKE_EXPORT_COMPILE_COMMANDS)
            message(FATAL_ERROR "Quality contexts require tests, Box Shadow and compile-command export ON")
        endif()
        if(NOT EXISTS "${OPENDESIGNER_EXPERIMENT_BOOST_INCLUDE_DIR}/boost/multiprecision/cpp_int.hpp")
            message(FATAL_ERROR "Quality contexts require Boost.Multiprecision headers: install libboost-dev or rebuild the reference quality image")
        endif()
    endif()
    if(NOT CMAKE_EXPORT_COMPILE_COMMANDS)
        return()
    endif()
    set(inactive "[]")
    if(OPENDESIGNER_QUALITY_CROSS_SCREEN_INACTIVE)
        set(record "{}")
        foreach(pair IN ITEMS
                "path|tests/CommandPanelCrossScreenTest.cpp"
                "condition|qt-widgets-minimum"
                "minimum|6.11"
                "observed|${Qt6Widgets_VERSION}"
                "reason|Qt Widgets ${Qt6Widgets_VERSION} is below 6.11 (cross-screen target intentionally inactive)")
            string(REPLACE "|" ";" fields "${pair}")
            list(GET fields 0 key)
            list(GET fields 1 value)
            opendesigner_quality_quote(value "${value}")
            string(JSON record SET "${record}" "${key}" "${value}")
        endforeach()
        string(JSON inactive SET "${inactive}" 0 "${record}")
    endif()
    set(descriptor "{\"schema\": 1}")
    foreach(key IN ITEMS root compile_database)
        if(key STREQUAL root)
            set(value "${CMAKE_SOURCE_DIR}")
        else()
            set(value "${CMAKE_BINARY_DIR}/compile_commands.json")
        endif()
        opendesigner_quality_quote(value "${value}")
        string(JSON descriptor SET "${descriptor}" "${key}" "${value}")
    endforeach()
    string(JSON descriptor SET "${descriptor}" inactive_units "${inactive}")
    set(inputs "[]")
    set(index 0)
    foreach(path IN ITEMS "${CMAKE_SOURCE_DIR}/CMakeLists.txt"
            "${CMAKE_CURRENT_FUNCTION_LIST_FILE}"
            "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/WriteQualityCoverage.cmake"
            "${CMAKE_BINARY_DIR}/CMakeCache.txt"
            "${Qt6Widgets_DIR}/Qt6WidgetsConfig.cmake"
            "${Qt6Widgets_DIR}/Qt6WidgetsConfigVersion.cmake")
        opendesigner_quality_quote(value "${path}")
        string(JSON inputs SET "${inputs}" ${index} "${value}")
        math(EXPR index "${index}+1")
    endforeach()
    string(JSON descriptor SET "${descriptor}" inputs "${inputs}")
    set(config "${CMAKE_BINARY_DIR}/quality-coverage-config.json")
    file(WRITE "${config}" "${descriptor}\n")
    add_custom_target(OpenDesignerQualityCoverage ALL
        COMMAND "${CMAKE_COMMAND}" "-DQUALITY_DESCRIPTOR=${config}"
            -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/WriteQualityCoverage.cmake"
        COMMENT "Attesting configured quality coverage" VERBATIM)
endfunction()
