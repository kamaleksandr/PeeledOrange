include_directories(${CMAKE_SOURCE_DIR}/engine/include)
add_executable(echo_server echo_server.cpp)
target_link_libraries(echo_server PRIVATE peeled_orange)

if(ENABLE_DATABASE)
    add_executable(demo_server demo_db.cpp)
    target_link_libraries(demo_server PRIVATE peeled_orange)
    target_compile_definitions(demo_server PRIVATE DATABASE_CLIENT)
endif()