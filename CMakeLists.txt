cmake_minimum_required(VERSION 3.13)

project(codecrafters-http-server)

set(CMAKE_C_STANDARD 23)

set(SOURCES
  src/args.c
  src/compression/compression.c
  src/handlers/echo.c
  src/handlers/files.c
  src/handlers/router.c
  src/handlers/user_agent.c
  src/http/request.c
  src/http/response.c
  src/main.c
  src/server/client_pool.c
  src/server/socket.c
  src/util/fs.c
)

find_package(ZLIB REQUIRED)

add_executable(http-server ${SOURCES})

target_include_directories(http-server PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_link_libraries(http-server PRIVATE ZLIB::ZLIB)
