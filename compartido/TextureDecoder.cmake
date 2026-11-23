# Included by the shared-core build; no Direct3D, filesystem or Android API dependency.
add_library(m2_texture_decoder STATIC
    "${CMAKE_CURRENT_LIST_DIR}/src/TextureDecoder.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/src/SubImage.cpp")
add_library(M2::TextureDecoder ALIAS m2_texture_decoder)
target_compile_features(m2_texture_decoder PUBLIC cxx_std_17)
target_include_directories(m2_texture_decoder PUBLIC "${CMAKE_CURRENT_LIST_DIR}/include")
target_include_directories(m2_texture_decoder PRIVATE "${CMAKE_CURRENT_LIST_DIR}/../../client-src/extern/include")
set_target_properties(m2_texture_decoder PROPERTIES POSITION_INDEPENDENT_CODE ON)

if(M2_CORE_BUILD_TESTS AND BUILD_TESTING)
    add_executable(m2_texture_decoder_test "${CMAKE_CURRENT_LIST_DIR}/tests/texture_decoder_test.cpp")
    target_link_libraries(m2_texture_decoder_test PRIVATE M2::TextureDecoder)
    if(NOT CMAKE_CROSSCOMPILING)
        add_test(NAME m2_texture_decoder_test COMMAND m2_texture_decoder_test)
        set(M2_TEXTURE_FIXTURES "" CACHE STRING "Semicolon-separated original client texture files checked by host CTest")
        if(M2_TEXTURE_FIXTURES)
            add_test(NAME m2_original_textures COMMAND m2_texture_decoder_test ${M2_TEXTURE_FIXTURES})
        endif()
    endif()
endif()
