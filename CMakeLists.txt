cmake_minimum_required(VERSION 3.8)
#cmake_policy(SET CMP0144 NEW)
#cmake_policy(SET CMP0167 NEW)
project(COMMON VERSION 0.1.1)
enable_testing()
set(Boost_USE_STATIC_LIBS ON)
set(Boost_DEBUG TRUE)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "COMMON")

#specify output binary name
set(OS_BIT 32)
if (CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(OS_BIT 64)
endif ()

set(TARGET_NAME COMMON)
set(OUTPUT_NAME ${TARGET_NAME}-${CMAKE_CXX_COMPILER_ID}-${OS_BIT})
string(TOUPPER ${OUTPUT_NAME} OUTPUT_NAME)
set(EXPORT_TARGET_NAME ${OUTPUT_NAME})

# Restrict dependency lookups strictly to CMAKE_INSTALL_PREFIX
list(PREPEND CMAKE_PREFIX_PATH "${CMAKE_INSTALL_PREFIX}")
list(PREPEND CMAKE_FIND_ROOT_PATH "${CMAKE_INSTALL_PREFIX}")

if (NOT CMAKE_SYSTEM_NAME MATCHES "Android" AND NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
    add_subdirectory(test)
endif ()

# Boost (Config mode, strictly inside CMAKE_INSTALL_PREFIX)
find_package(Boost REQUIRED CONFIG
    PATHS "${CMAKE_INSTALL_PREFIX}"
    NO_DEFAULT_PATH
    NO_CMAKE_FIND_ROOT_PATH
)
message(STATUS "Boost_INCLUDE_DIRS: ${Boost_INCLUDE_DIRS}")
message(STATUS "Boost_DIR: ${Boost_DIR}")

# OpenSSL (strictly inside CMAKE_INSTALL_PREFIX; fail instead of falling back to system libs)
set(OPENSSL_ROOT_DIR "${CMAKE_INSTALL_PREFIX}")
find_path(OPENSSL_INCLUDE_DIR
    NAMES openssl/ssl.h
    PATHS "${CMAKE_INSTALL_PREFIX}/include"
    NO_DEFAULT_PATH
    NO_CMAKE_FIND_ROOT_PATH
)
find_library(OPENSSL_CRYPTO_LIBRARY
    NAMES crypto libcrypto
    PATHS "${CMAKE_INSTALL_PREFIX}/lib" "${CMAKE_INSTALL_PREFIX}/lib64"
    NO_DEFAULT_PATH
    NO_CMAKE_FIND_ROOT_PATH
)
find_library(OPENSSL_SSL_LIBRARY
    NAMES ssl libssl
    PATHS "${CMAKE_INSTALL_PREFIX}/lib" "${CMAKE_INSTALL_PREFIX}/lib64"
    NO_DEFAULT_PATH
    NO_CMAKE_FIND_ROOT_PATH
)
if (NOT OPENSSL_INCLUDE_DIR OR NOT OPENSSL_CRYPTO_LIBRARY OR NOT OPENSSL_SSL_LIBRARY)
    message(FATAL_ERROR
        "OpenSSL not found in CMAKE_INSTALL_PREFIX (${CMAKE_INSTALL_PREFIX}).\n"
        "  OPENSSL_INCLUDE_DIR=${OPENSSL_INCLUDE_DIR}\n"
        "  OPENSSL_CRYPTO_LIBRARY=${OPENSSL_CRYPTO_LIBRARY}\n"
        "  OPENSSL_SSL_LIBRARY=${OPENSSL_SSL_LIBRARY}"
    )
endif ()

find_package(OpenSSL REQUIRED)
message(STATUS "OpenSSL version: ${OPENSSL_VERSION}")
message(STATUS "OpenSSL include dir: ${OPENSSL_INCLUDE_DIR}")
message(STATUS "OpenSSL libraries: ${OPENSSL_LIBRARIES}")

if (MSVC)
    # warning level 4 and all warnings as errors
    #add_compile_options(/W4 /WX)
else ()
    # lots of warnings and all warnings as errors
    #add_compile_options(-Wall -Wextra -pedantic -Werror)
endif ()

if (${CMAKE_SYSTEM_NAME} MATCHES "Linux")
    add_library(${TARGET_NAME} SHARED common.cpp http.cpp linux_monitor.cpp)
elseif (${CMAKE_SYSTEM_NAME} MATCHES "Darwin")
    add_library(${TARGET_NAME} STATIC common.cpp http.cpp darwin_monitor.cpp)
elseif (${CMAKE_SYSTEM_NAME} MATCHES "iOS")
    add_library(${TARGET_NAME} STATIC common.cpp http.cpp)
elseif (${CMAKE_SYSTEM_NAME} MATCHES "Android")
    add_library(${TARGET_NAME} SHARED common.cpp http.cpp)
else ()
    add_library(${TARGET_NAME} STATIC common.cpp http.cpp monitor.cpp)
endif ()
set_target_properties(${TARGET_NAME} PROPERTIES OUTPUT_NAME ${OUTPUT_NAME}-$<CONFIG:Debug>)

target_include_directories(${TARGET_NAME} PUBLIC "${Boost_INCLUDE_DIRS}"
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include/>)
target_link_libraries(${TARGET_NAME} PUBLIC OpenSSL::Crypto OpenSSL::SSL)
if (${CMAKE_SYSTEM_NAME} MATCHES "Darwin")
    target_link_libraries(${TARGET_NAME} PUBLIC "-framework CoreServices")
endif ()
install(DIRECTORY include/ DESTINATION include FILES_MATCHING REGEX "[^/]*.h$")
install(TARGETS ${TARGET_NAME} EXPORT ${EXPORT_TARGET_NAME}
    LIBRARY DESTINATION lib RENAME XX
    ARCHIVE DESTINATION lib RENAME XX
    RUNTIME DESTINATION bin RENAME XX
    INCLUDES DESTINATION include
)
set(ConfigPackageLocation lib/cmake/${TARGET_NAME})
configure_file(cmake/${TARGET_NAME}Config.cmake
    "${CMAKE_CURRENT_BINARY_DIR}/${TARGET_NAME}/${TARGET_NAME}Config.cmake"
    COPYONLY
)
message(---------------------${CMAKE_CXX_COMPILER_ID}-------${TARGET_NAME})
install(EXPORT ${EXPORT_TARGET_NAME} NAMESPACE ${TARGET_NAME}:: DESTINATION ${ConfigPackageLocation})
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/${TARGET_NAME}/${TARGET_NAME}Config.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/${TARGET_NAME}/${TARGET_NAME}ConfigVersion.cmake"
    DESTINATION ${ConfigPackageLocation})

message(STATUS ---CMAKE_BUILD_TYPE:${CMAKE_BUILD_TYPE}"$<CONFIG:Debug>"---)

include(CMakePackageConfigHelpers)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/${TARGET_NAME}/${TARGET_NAME}ConfigVersion.cmake"
    COMPATIBILITY AnyNewerVersion
)