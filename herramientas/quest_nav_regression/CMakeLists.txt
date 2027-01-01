cmake_minimum_required(VERSION 3.16)
project(QuestNavigationRegression LANGUAGES CXX)

add_executable(quest_nav_regression quest_nav_regression.cpp)
target_compile_features(quest_nav_regression PRIVATE cxx_std_17)
target_include_directories(quest_nav_regression PRIVATE "${CMAKE_CURRENT_LIST_DIR}/../../../server-src/src/game")
