# Include from the legacy desktop root after PackLib and EterLib are defined.
# This executable uses their real objects, including the production buffer pool.
if(TARGET PackLib AND TARGET EterLib AND NOT CMAKE_CROSSCOMPILING)
    add_executable(m2_legacy_pack_adapter EXCLUDE_FROM_ALL
        "${CMAKE_CURRENT_LIST_DIR}/tests/legacy_pack_adapter.cpp")
    target_link_libraries(m2_legacy_pack_adapter PRIVATE PackLib EterLib M2::PackReader)
    target_compile_features(m2_legacy_pack_adapter PRIVATE cxx_std_17)
    set_target_properties(m2_legacy_pack_adapter PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

    if(BUILD_TESTING AND EXISTS "${M2_GAME_ROOT}/client/pack/root.pck")
        add_test(NAME m2_legacy_pack_adapter_root COMMAND m2_legacy_pack_adapter
            "${M2_GAME_ROOT}/client/pack/root.pck" "game.py"
            "${M2_GAME_ROOT}/client/assets/root/game.py")
    endif()
endif()
