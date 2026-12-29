cmake_minimum_required(VERSION 3.16)
project(RunningForLife LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(RunningForLife main.cpp)

if(WIN32)
  target_link_libraries(RunningForLife PRIVATE ws2_32 shell32)
else()
  find_package(Threads REQUIRED)
  target_link_libraries(RunningForLife PRIVATE Threads::Threads)
endif()

add_custom_command(TARGET RunningForLife POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_SOURCE_DIR}/index.html"
          "$<TARGET_FILE_DIR:RunningForLife>/index.html"
)
