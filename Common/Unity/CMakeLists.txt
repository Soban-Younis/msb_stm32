add_library(UnityLib STATIC unity.c)
target_include_directories(UnityLib PUBLIC ${CMAKE_CURRENT_LIST_DIR})