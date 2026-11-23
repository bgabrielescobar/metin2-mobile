# Include after M2::Core, sodium and libzstd_static have been defined. The
# enclosing build selects the same vendored dependencies for Windows and NDK.
add_library(m2_pack_reader STATIC "${CMAKE_CURRENT_LIST_DIR}/src/PackReader.cpp")
add_library(M2::PackReader ALIAS m2_pack_reader)
target_link_libraries(m2_pack_reader PUBLIC M2::Core PRIVATE sodium libzstd_static)
target_compile_features(m2_pack_reader PUBLIC cxx_std_17)

if(M2_CORE_BUILD_TESTS)
    add_executable(m2_asset_probe "${CMAKE_CURRENT_LIST_DIR}/tests/asset_probe.cpp")
    target_link_libraries(m2_asset_probe PRIVATE M2::PackReader M2::TextureDecoder sodium)
endif()

if(M2_CORE_BUILD_TESTS AND BUILD_TESTING)
    add_executable(m2_pack_reader_test "${CMAKE_CURRENT_LIST_DIR}/tests/pack_reader_test.cpp")
    target_link_libraries(m2_pack_reader_test PRIVATE M2::PackReader sodium libzstd_static)
    if(NOT CMAKE_CROSSCOMPILING)
        add_test(NAME m2_pack_reader_test COMMAND m2_pack_reader_test)
        if(M2_PACK_READER_ROOT_FIXTURE AND M2_PACK_READER_GAME_FIXTURE)
            add_test(NAME m2_pack_reader_current_root COMMAND m2_pack_reader_test
                "${M2_PACK_READER_ROOT_FIXTURE}" "${M2_PACK_READER_GAME_FIXTURE}")
        endif()
    endif()
endif()
