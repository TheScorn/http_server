#cmake min version
cmake_minimum_required(VERSION 3.13)

#project name and version
project(http_server VERSION 1.11)

configure_file(http_server_header.h.in ${PROJECT_SOURCE_DIR}/http_server_header.h)

add_executable(http_server.out http_server.c)



#lib with function http_handler
add_library(http_handler http_handler.c)
set_target_properties(http_handler PROPERTIES PUBLIC_HEADER http_server_header)

#lib with function http_logout_hander
add_library(http_logout http_logout.c)
set_target_properties(http_logout PROPERTIES PUBLIC_HEADER http_server_header)

#lib with function http_login_handler
add_library(http_login http_login.c)
set_target_properties(http_login PROPERTIES PUBLIC_HEADER http_server_header)

#lib with function http_get_handler
add_library(http_get http_get.c)
set_target_properties(http_get PROPERTIES PUBLIC_HEADER http_server_header)

add_library(http_recv_parse http_recv_parse.c)
set_target_properties(http_recv_parse PROPERTIES PUBLIC_HEADER http_server_header)

#lib with function http_NAS
add_library(http_NAS STATIC http_NAS.c)
set_target_properties(http_NAS PROPERTIES PUBLIC_HEADER external_http_NAS)
set_target_properties(http_NAS PROPERTIES LINKER_LANGUAGE C) 



#lib with basic http protocol functionalities
add_library(http_functions http_functions.c)
set_target_properties(http_functions PROPERTIES PUBLIC_HEADER http_server_header)

add_library(external_handler external_handler.c)
set_target_properties(external_handler PROPERTIES PUBLIC_HEADER http_server_header)
target_link_libraries(external_handler PUBLIC http_NAS)

#lib_with_function handle_arguments
add_library(argument_handler argument_handler.c)
set_target_properties(argument_handler PROPERTIES PUBLIC_HEADER http_server_header)


#lib with function build_http_response
add_library(http_build_response http_build_response.c)
set_target_properties(http_build_response PROPERTIES PUBLIC_HEADER http_server_header)

#lib with helper functions
add_library(helper_functions helper_functions.c)
set_target_properties(helper_functions PROPERTIES PUBLIC_HEADER http_server_header)

#lib for interacting with data base
add_library(db_interface db_interface.c)
set_target_properties(db_interface PROPERTIES PUBLIC_HEADER http_server_header)

add_library(sqlite STATIC sqlite3.c)
set_target_properties(sqlite PROPERTIES PUBLIC_HEADER sqlite3)
set_target_properties(sqlite PROPERTIES LINKER_LANGUAGE C)

add_library(PPHP STATIC PPHP.c)
set_target_properties(PPHP PROPERTIES PUBLIC_HEADER PPHP)
set_target_properties(PPHP PROPERTIES LINKER_LANGUAGE C)

add_library(NAS_API STATIC NAS_API.c)
set_target_properties(NAS_API PROPERTIES PUBLIC_HEADER NAS_API)
set_target_properties(NAS_API PROPERTIES LINKER_LANGUAGE C)

#lib for base64 decode
add_library(base64 base64.c)
set_target_properties(base64 PROPERTIES PUBLIC_HEADER http_server_header)

target_include_directories(http_server.out PUBLIC ${PROJECT_BINARY_DIR})

target_link_libraries(http_server.out PUBLIC http_handler http_get http_logout http_login http_NAS http_functions argument_handler http_build_response helper_functions db_interface base64 sqlite PPHP NAS_API external_handler http_recv_parse)

option(ENABLE_DEBUG "Enable DEBUG mode" OFF)

if(ENABLE_DEBUG)
    target_compile_definitions(http_handler PRIVATE DEBUG)
    target_compile_definitions(NAS_API PRIVATE DEBUG)
    target_compile_definitions(http_build_response PRIVATE DEBUG)
    target_compile_definitions(http_get PRIVATE DEBUG)
    target_compile_definitions(http_NAS PRIVATE DEBUG)
endif()
