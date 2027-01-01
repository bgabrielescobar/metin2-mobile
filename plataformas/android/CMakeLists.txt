set(M2_PROTOTYPE_ROOT "${M2_GAME_ROOT}/port-android/prototipo")
set(M2_GLUE "${CMAKE_ANDROID_NDK}/sources/android/native_app_glue")
if(NOT M2_PYTHON_ANDROID_ROOT)
    set(M2_PYTHON_ANDROID_ROOT "${M2_GAME_ROOT}/proyecto-multiplataforma/dependencias/python-android")
    if(NOT EXISTS "${M2_PYTHON_ANDROID_ROOT}/aarch64/prefix/include/python3.14/Python.h")
        set(M2_PYTHON_ANDROID_ROOT "${M2_GAME_ROOT}/port-android/trabajo/python-android")
    endif()
endif()
if(ANDROID_ABI STREQUAL "arm64-v8a")
    set(M2_PYTHON_ARCH aarch64)
elseif(ANDROID_ABI STREQUAL "x86_64")
    set(M2_PYTHON_ARCH x86_64)
else()
    message(FATAL_ERROR "CPython runtime is available for ARM64 and x86_64")
endif()
set(M2_PYTHON_PREFIX "${M2_PYTHON_ANDROID_ROOT}/${M2_PYTHON_ARCH}/prefix")
if(NOT EXISTS "${M2_PYTHON_PREFIX}/lib/libpython3.14.so")
    message(FATAL_ERROR "CPython Android not found; configure M2_PYTHON_ANDROID_ROOT")
endif()
add_library(m2_python SHARED IMPORTED)
set_target_properties(m2_python PROPERTIES
    IMPORTED_LOCATION "${M2_PYTHON_PREFIX}/lib/libpython3.14.so"
    INTERFACE_INCLUDE_DIRECTORIES "${M2_PYTHON_PREFIX}/include/python3.14")
add_library(m2_native_glue STATIC "${M2_GLUE}/android_native_app_glue.c")
target_include_directories(m2_native_glue PUBLIC "${M2_GLUE}")

# Reuse the existing rendering experiment without making a second engine fork.
# Its activity entry is renamed so our bootstrap can validate the shared ABI first.
set_source_files_properties("${M2_PROTOTYPE_ROOT}/src/main.cpp" PROPERTIES
    COMPILE_DEFINITIONS "android_main=m2_graphics_demo_main")
add_library(m2portable SHARED
    Bootstrap.cpp
    PythonRuntime.cpp
    TextInput.cpp
    TerrainView.cpp
    SkyView.cpp
    ObjectView.cpp
    TreeView.cpp
    WaterView.cpp
    DynamicShadowView.cpp
    CharacterView.cpp
    EffectView.cpp
    ActorView.cpp
    GameResources.cpp
    "${M2_PROTOTYPE_ROOT}/src/main.cpp"
    "${M2_PROTOTYPE_ROOT}/src/d3d9lite.cpp"
    "${M2_PROTOTYPE_ROOT}/src/caps_probe.cpp")
target_compile_options(m2portable PRIVATE -Wall -Wextra -Wno-unused-parameter)
target_compile_definitions(m2portable PRIVATE M2_ORIGINAL_ASSETS=1)
target_include_directories(m2portable PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${M2_PROTOTYPE_ROOT}/src" "${M2_GAME_ROOT}/client-src/extern/include")
target_link_options(m2portable PRIVATE "-uANativeActivity_onCreate")
target_link_libraries(m2portable PRIVATE M2::Core M2::DynamicShadow M2::TerrainShadow M2::ActorShadow M2::WaterGeometry M2::TreeGeometry M2::TreeWind M2::WorldCollision M2::WorldObjects M2::ObjectOcclusion M2::FogEnvironment M2::SkyEnvironment M2::Effects M2::PackReader M2::TextureDecoder M2::MapTerrain M2::NavigationRuntime M2::TerrainScene M2::ActorPicking M2::WorldCamera M2::TouchControls M2::ModelRuntime M2::AuthClient M2::GameClient m2_python sodium freetype m2_native_glue android EGL GLESv3 log dl)
