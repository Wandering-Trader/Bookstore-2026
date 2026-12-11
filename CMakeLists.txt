
cmake_minimum_required(VERSION 3.17)

project(BookStore LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 头文件目录
include_directories(${PROJECT_SOURCE_DIR}/include)

# 收集 src 下所有 cpp 文件
file(GLOB SOURCES CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/src/*.cpp"
)

# 生成可执行文件
add_executable(code ${SOURCES})

# 设置可执行文件输出路径
set_target_properties(code PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}"
)
