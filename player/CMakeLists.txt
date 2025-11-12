

aux_source_directory(. SRC_LIST)

# 主程序
add_executable(skan main.cpp)
target_link_libraries(skan skan-core)