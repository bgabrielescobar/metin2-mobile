add_library(m2_fog_environment STATIC "${CMAKE_CURRENT_LIST_DIR}/src/FogEnvironment.cpp")
add_library(M2::FogEnvironment ALIAS m2_fog_environment)
target_link_libraries(m2_fog_environment PUBLIC M2::Core)
if(M2_CORE_BUILD_TESTS AND BUILD_TESTING)
    add_executable(m2_fog_environment_test "${CMAKE_CURRENT_LIST_DIR}/tests/fog_environment_test.cpp")
    target_link_libraries(m2_fog_environment_test PRIVATE M2::FogEnvironment)
    if(NOT CMAKE_CROSSCOMPILING)
        add_test(NAME m2_fog_environment_test COMMAND m2_fog_environment_test)
        if(EXISTS "${M2_GAME_ROOT}/proyecto-multiplataforma/dependencias/niebla-android/metin2_map_a1.m2fog")
            add_test(NAME m2_original_city_fog COMMAND m2_fog_environment_test
                "${M2_GAME_ROOT}/proyecto-multiplataforma/dependencias/niebla-android/metin2_map_a1.m2fog"
                "${M2_GAME_ROOT}/proyecto-multiplataforma/dependencias/niebla-android/metin2_map_b1.m2fog"
                "${M2_GAME_ROOT}/proyecto-multiplataforma/dependencias/niebla-android/metin2_map_c1.m2fog")
        endif()
    endif()
endif()
