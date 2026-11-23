add_library(m2_sky_environment STATIC "${CMAKE_CURRENT_LIST_DIR}/src/SkyEnvironment.cpp")
add_library(M2::SkyEnvironment ALIAS m2_sky_environment)
target_link_libraries(m2_sky_environment PUBLIC M2::Core)
if(M2_CORE_BUILD_TESTS AND BUILD_TESTING)
    add_executable(m2_sky_environment_test "${CMAKE_CURRENT_LIST_DIR}/tests/sky_environment_test.cpp")
    target_link_libraries(m2_sky_environment_test PRIVATE M2::SkyEnvironment)
    if(NOT CMAKE_CROSSCOMPILING)
        add_test(NAME m2_sky_environment_test COMMAND m2_sky_environment_test)
        if(EXISTS "${M2_GAME_ROOT}/proyecto-multiplataforma/dependencias/cielos-android/metin2_map_a1.m2sky")
            add_test(NAME m2_original_city_skies COMMAND m2_sky_environment_test
                "${M2_GAME_ROOT}/proyecto-multiplataforma/dependencias/cielos-android/metin2_map_a1.m2sky"
                "${M2_GAME_ROOT}/proyecto-multiplataforma/dependencias/cielos-android/metin2_map_b1.m2sky"
                "${M2_GAME_ROOT}/proyecto-multiplataforma/dependencias/cielos-android/metin2_map_c1.m2sky")
        endif()
    endif()
endif()
