cmake_minimum_required(VERSION 3.15 FATAL_ERROR)
#------------------------------------------------------------------------------------------
# Determine if Logger is built as a standalone project or included by other projects
set(LOGGER_STANDALONE_PROJECT OFF)
if (CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    set(LOGGER_STANDALONE_PROJECT ON)
endif()
#------------------------------------------------------------------------------------------
# Get the name of the folder and use it as the project name
get_filename_component(PARENT_DIR_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)
string(REPLACE " " "_" PARENT_DIR_NAME ${PARENT_DIR_NAME})
project(${PARENT_DIR_NAME} VERSION 2.3.0 DESCRIPTION "A Logger function library" LANGUAGES CXX)
#------------------------------------------------------------------------------------------
# Formatting backend
option(LOGGER_FORCE_FMT "Use fmt even when std::format is available." ON)
option(LOGGER_USE_STD_FORMAT_STRING "Use std::format_string/std::format for Logger APIs (disables runtime format strings)." ON)
#------------------------------------------------------------------------------------------
# Detect C++23 library features (std::format / std::print)
include(CheckCXXSourceCompiles)

function(logger_try_compile_cxx23 _result_var _source)
    if(DEFINED ${_result_var})
        return()
    endif()

    set(_logger_try_dir "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/CMakeTmp/${_result_var}")
    file(MAKE_DIRECTORY "${_logger_try_dir}")
    file(WRITE "${_logger_try_dir}/main.cpp" "${_source}\n")

    message(CHECK_START "Performing Test ${_result_var}")
    try_compile(_logger_try_ok
        "${_logger_try_dir}/build"
        SOURCES "${_logger_try_dir}/main.cpp"
        CMAKE_FLAGS
            "-DCMAKE_CXX_STANDARD=23"
            "-DCMAKE_CXX_STANDARD_REQUIRED=ON"
            "-DCMAKE_CXX_EXTENSIONS=OFF"
    )
    if(_logger_try_ok)
        message(CHECK_PASS "Success")
        set(${_result_var} 1 CACHE INTERNAL "Test ${_result_var}")
    else()
        message(CHECK_FAIL "Failed")
        set(${_result_var} 0 CACHE INTERNAL "Test ${_result_var}")
    endif()
endfunction()
#------------------------------------------------------------------------------------------
# The standard path needs both <format> and <print>; one check serves both cases below.
function(logger_check_std_path _ok_var _missing_var)
    set(${_ok_var} 1 PARENT_SCOPE)
    set(${_missing_var} "" PARENT_SCOPE)
    logger_try_compile_cxx23(LOGGER_STD_FORMAT_COMPILES [==[
        #include <format>
        #include <string>

        int main() {
            auto s = std::format("{}", 42);
            return static_cast<int>(s.size() == 0);
        }
    ]==])
    if(NOT LOGGER_STD_FORMAT_COMPILES)
        set(${_ok_var} 0 PARENT_SCOPE)
        set(${_missing_var} "<format>" PARENT_SCOPE)
        return()
    endif()
    logger_try_compile_cxx23(LOGGER_STD_PRINT_COMPILES [==[
        #include <print>

        int main() {
            std::print("{}", 42);
            return 0;
        }
    ]==])
    if(NOT LOGGER_STD_PRINT_COMPILES)
        set(${_ok_var} 0 PARENT_SCOPE)
        set(${_missing_var} "<print>" PARENT_SCOPE)
    endif()
endfunction()
#------------------------------------------------------------------------------------------
# Choose the formatting path: fmt when asked for and found, else the standard library's.
set(LOGGER_USE_FMT OFF)
if(LOGGER_FORCE_FMT)
    find_package(fmt QUIET)
    if(fmt_FOUND)
        set(LOGGER_USE_FMT ON)
    else()
        message(WARNING "Logger: fmt was asked for (LOGGER_FORCE_FMT is ON, the default) but the fmt package was "
                        "not found. Using the standard library's std::format and std::print instead.")
    endif()
endif()
if(LOGGER_USE_FMT)
    set(LOGGER_HAS_STD_FORMAT 0)
else()
    logger_check_std_path(_logger_std_ok _logger_std_missing)
    if(NOT _logger_std_ok)
        if(LOGGER_FORCE_FMT)
            message(FATAL_ERROR "Logger: neither formatting path works. The fmt package was not found, and this "
                                "toolchain has no ${_logger_std_missing}. Install fmt, or use a toolchain with "
                                "<format> and <print>.")
        else()
            message(FATAL_ERROR "Logger: LOGGER_FORCE_FMT is OFF but this toolchain has no ${_logger_std_missing}. "
                                "Configure with -DLOGGER_FORCE_FMT=ON to use fmt.")
        endif()
    endif()
    set(LOGGER_HAS_STD_FORMAT 1)
endif()
#---------------------------------------------
# LogSession's bookkeeping answers with std::expected, which is C++23, whether the text formatting is
# the standard library's or fmt's.
set(CMAKE_CXX_STANDARD 23)
#---------------------------------------------
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
#------------------------------------------------------------------------------------------
message(STATUS "LOGGER_FORCE_FMT: ${LOGGER_FORCE_FMT}")
message(STATUS "LOGGER_USE_STD_FORMAT_STRING: ${LOGGER_USE_STD_FORMAT_STRING}")
message(STATUS "LOGGER_HAS_STD_FORMAT: ${LOGGER_HAS_STD_FORMAT}")
if(LOGGER_USE_FMT)
    message(STATUS "Logger formatting path in use: fmt")
else()
    message(STATUS "Logger formatting path in use: std::format and std::print")
endif()
message(STATUS "CMAKE_CXX_STANDARD: ${CMAKE_CXX_STANDARD}")
#------------------------------------------------------------------------------------------
# Print out the build type
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
#------------------------------------------------------------------------------------------
if(LOGGER_STANDALONE_PROJECT)
    if(MSVC)
        # MSVC specific warning flags
        add_library(common_options INTERFACE)
        target_compile_options(common_options INTERFACE /W4)  # Equivalent to -Wall in GCC/Clang
    else()
        # GCC/Clang specific warning flags (only add what the compiler supports)
        include(CheckCXXCompilerFlag)
        add_library(common_options INTERFACE)
        set(_LOGGER_COMMON_OPTIONS
            -Wall
            -Wextra
            -Wpedantic
            -pedantic-errors
            -Werror=format-security
            -fasynchronous-unwind-tables
            -Wshadow
            -Werror
            -Wformat
            -Wconversion
            -Wsign-conversion
            -Wcast-qual
            -Wcast-align
            -Wnull-dereference
            -Wdouble-promotion
            -Wimplicit-fallthrough
            -Woverloaded-virtual
            -fstack-protector-strong
            -Werror=return-type
            -Wundef
            -fvisibility=hidden
            -fvisibility-inlines-hidden
            -ffile-prefix-map=${CMAKE_SOURCE_DIR}=.
            -fmacro-prefix-map=${CMAKE_SOURCE_DIR}=.
        )

        foreach(_flag IN LISTS _LOGGER_COMMON_OPTIONS)
            string(MD5 _flag_hash "${_flag}")
            set(_flag_var "LOGGER_HAS_FLAG_${_flag_hash}")
            if(_flag STREQUAL "-Werror=format-security")
                # GCC rejects this flag unless -Wformat is enabled too.
                unset(${_flag_var} CACHE)
                unset(${_flag_var})
                set(_LOGGER_REQUIRED_DEFINITIONS_SAVE "${CMAKE_REQUIRED_DEFINITIONS}")
                set(CMAKE_REQUIRED_DEFINITIONS "-Wformat" "${_flag}")
                check_cxx_source_compiles("int main(){return 0;}" ${_flag_var})
                set(CMAKE_REQUIRED_DEFINITIONS "${_LOGGER_REQUIRED_DEFINITIONS_SAVE}")
                unset(_LOGGER_REQUIRED_DEFINITIONS_SAVE)
            else()
                check_cxx_compiler_flag("${_flag}" ${_flag_var})
            endif()
            if(${_flag_var})
                target_compile_options(common_options INTERFACE "${_flag}")
            endif()
        endforeach()
        unset(_LOGGER_COMMON_OPTIONS)
    endif()
endif()
#------------------------------------------------------------------------------------------
# Set the runtime output directory only if this is a standalone project
if(LOGGER_STANDALONE_PROJECT)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
    # message(STATUS "Library output directory: ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}")
    # Optionally, to set these directories only for specific build configurations (Debug, Release, etc.),
    # you can use the following approach:
    # set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_DEBUG ${CMAKE_BINARY_DIR}/bin)
    # set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE ${CMAKE_BINARY_DIR}/bin)
    # set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_DEBUG ${CMAKE_BINARY_DIR}/lib)
    # set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_RELEASE ${CMAKE_BINARY_DIR}/lib)
    # set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_DEBUG ${CMAKE_BINARY_DIR}/lib)
    # set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_RELEASE ${CMAKE_BINARY_DIR}/lib)
    # message(STATUS "Library output directory: ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}")
    # Diagnostic output
    message(STATUS "ARCHIVE_OUTPUT_DIRECTORY: ${CMAKE_ARCHIVE_OUTPUT_DIRECTORY}")
    message(STATUS "LIBRARY_OUTPUT_DIRECTORY: ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}")
    message(STATUS "RUNTIME_OUTPUT_DIRECTORY: ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
endif()
#------------------------------------------------------------------------------------------
# Offer switches for the type of the library and optional builds
option(BUILD_LOGGER_SHARED_LIBS "Build using shared libraries" ON)
message(STATUS "BUILD_LOGGER_SHARED_LIBS: ${BUILD_LOGGER_SHARED_LIBS}")
#---------------------------------------
option(BUILD_LOGGER_EXAMPLE "Build Logger example" ${LOGGER_STANDALONE_PROJECT})
option(BUILD_LOGGER_BENCHMARKS "Build Logger benchmarks" ${LOGGER_STANDALONE_PROJECT})
option(BUILD_LOGGER_TESTS "Build Logger unit tests" ${LOGGER_STANDALONE_PROJECT})
#---------------------------------------
option(LOGGER_DEBUG "Enable Logger debug messages" OFF)
# Automatically enable LOGGER_DEBUG if the build type is Debug
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(LOGGER_DEBUG ON CACHE BOOL "Enable Logger debug messages" FORCE)
endif()
message(STATUS "LOGGER_DEBUG: ${LOGGER_DEBUG}")
#---------------------------------------
option(BUILD_LOGGER_SQL "Store messages in SQLite." ON)
message(STATUS "BUILD_LOGGER_SQL: ${BUILD_LOGGER_SQL}")
#------------------------------------------------------------------------------------------
# Force colored output
option(FORCE_COLORED_OUTPUT "Always produce ANSI-colored output (GNU/Clang only)." OFF)
if(FORCE_COLORED_OUTPUT)
    if ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU")
        add_compile_options(-fdiagnostics-color=always)
    elseif ("${CMAKE_CXX_COMPILER_ID}" MATCHES "Clang")
        add_compile_options(-fcolor-diagnostics)
    else()
        message(FATAL_ERROR "Logger: FORCE_COLORED_OUTPUT is ON but ${CMAKE_CXX_COMPILER_ID} has no such switch. "
                            "Configure with -DFORCE_COLORED_OUTPUT=OFF.")
    endif()
endif()
#------------------------------------------------------------------------------------------
# Find SQLite3 (only when it is asked for)
if(BUILD_LOGGER_SQL)
    find_package(SQLite3 QUIET)
    if(NOT SQLite3_FOUND)
        message(FATAL_ERROR "Logger: BUILD_LOGGER_SQL is ON (the default) but SQLite3 was not found. "
                            "Install SQLite3, or configure with -DBUILD_LOGGER_SQL=OFF.")
    endif()
    # RETURNING (whether THIS call changed a row) came with SQLite 3.35.
    if(SQLite3_VERSION AND SQLite3_VERSION VERSION_LESS 3.35)
        message(FATAL_ERROR "Logger: SQLite3 ${SQLite3_VERSION} is too old, 3.35 or newer is needed. "
                            "Update SQLite3, or configure with -DBUILD_LOGGER_SQL=OFF.")
    endif()
    if(NOT TARGET SQLite3::SQLite3)
        add_library(SQLite3::SQLite3 ALIAS SQLite::SQLite3)
    endif()
    set(HAS_LOGGER_SQL 1)
else()
    set(HAS_LOGGER_SQL 0)
endif()
# add_compile_definitions(HAS_LOGGER_SQL)
message(STATUS "HAS_LOGGER_SQL: ${HAS_LOGGER_SQL}")
#---------------------------------------
# How long a statement waits for another writer of the same database. The one place the number is
# written; a project that embeds the library may set the cache entry before adding it.
set(LOGGER_BUSY_WAIT_MILLISECONDS 3000 CACHE STRING
    "How long a database statement waits for another writer, in milliseconds (a whole number above zero).")
string(LENGTH "${LOGGER_BUSY_WAIT_MILLISECONDS}" LOGGER_BUSY_WAIT_DIGITS)
if((NOT LOGGER_BUSY_WAIT_MILLISECONDS MATCHES "^[1-9][0-9]*$") OR (LOGGER_BUSY_WAIT_DIGITS GREATER 9))
    message(FATAL_ERROR "LOGGER_BUSY_WAIT_MILLISECONDS is \"${LOGGER_BUSY_WAIT_MILLISECONDS}\": it must be "
                        "a whole number of milliseconds, greater than zero and below a billion")
endif()
message(STATUS "LOGGER_BUSY_WAIT_MILLISECONDS: ${LOGGER_BUSY_WAIT_MILLISECONDS}")
# Add HAS_LOGGER_SQL to compiler definitions
#------------------------------------------------------------------------------------------
# Define the source and include directories
set(LOGGER_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/include)
set(LOGGER_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src)
set(LOGGER_SCHEMA_DIR ${CMAKE_CURRENT_SOURCE_DIR}/schema)
set(LOGGER_CMAKE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
#------------------------------------------------------------------------------------------
# Define the source files
set(LOGGER_SOURCES
    ${LOGGER_SOURCE_DIR}/Logger.cpp
    ${LOGGER_SOURCE_DIR}/LogRecord.cpp
    ${LOGGER_SOURCE_DIR}/LoggerTypes.cpp
    ${LOGGER_SOURCE_DIR}/Session/LogSession.cpp
    ${LOGGER_SOURCE_DIR}/Session/LogRun.cpp
    ${LOGGER_SOURCE_DIR}/Session/UnfinishedRuns.cpp
    ${LOGGER_SOURCE_DIR}/Session/LogStore.cpp
    ${LOGGER_SOURCE_DIR}/TimeStamp.cpp
)
#------------------------------------------------------------------------------------------
# Add SQLogger.cpp only if BUILD_LOGGER_SQL is enabled
if(BUILD_LOGGER_SQL)
    list(APPEND LOGGER_SOURCES ${LOGGER_SOURCE_DIR}/SQLogger.cpp)
endif()
#------------------------------------------------------------------------------------------
# The generated header of the SQLite build: schema/logs.sql, embedded and applied by the library
# when a session opens, and the busy wait. The schema is carried in a raw string, so it may not hold
# )SQL" or an @.
if(BUILD_LOGGER_SQL)
    set(LOGGER_SCHEMA_FILE ${LOGGER_SCHEMA_DIR}/logs.sql)
    # file(READ) tracks nothing, so name the schema to reconfigure when it changes.
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${LOGGER_SCHEMA_FILE})
    file(READ ${LOGGER_SCHEMA_FILE} LOGGER_SCHEMA_TEXT)
    string(FIND "${LOGGER_SCHEMA_TEXT}" ")SQL\"" LOGGER_SCHEMA_CLOSING)
    string(FIND "${LOGGER_SCHEMA_TEXT}" "@" LOGGER_SCHEMA_AT)
    if((NOT LOGGER_SCHEMA_CLOSING EQUAL -1) OR (NOT LOGGER_SCHEMA_AT EQUAL -1))
        message(FATAL_ERROR "${LOGGER_SCHEMA_FILE} holds )SQL\" or an @, which the generated raw "
                            "string literal cannot carry")
    endif()
    configure_file(${LOGGER_CMAKE_DIR}/LoggerBuild.hpp.in
                   ${CMAKE_CURRENT_BINARY_DIR}/generated/LoggerBuild.hpp @ONLY)
endif()
#------------------------------------------------------------------------------------------
# Define the Logger library target
set(LOGGER_LIBRARY_NAME "${LOGGER_PROJECT_NAME}_lib")
# Check if the library should be built as a shared library
if(BUILD_LOGGER_SHARED_LIBS)
    add_library(${PROJECT_NAME} SHARED ${LOGGER_SOURCES})
    # If needed, set properties specific to shared libraries here
else()
    add_library(${PROJECT_NAME} STATIC ${LOGGER_SOURCES})
    # If needed, set properties specific to static libraries here
endif()
#------------------------------------------------------------------------------------------
if(BUILD_LOGGER_SHARED_LIBS)
    target_compile_definitions(${PROJECT_NAME} PRIVATE LOGGER_BUILDING_LIBRARY)
else()
    target_compile_definitions(${PROJECT_NAME} PUBLIC LOGGER_STATIC)
endif()

target_compile_definitions(${PROJECT_NAME} PUBLIC
    LOGGER_HAS_STD_FORMAT=${LOGGER_HAS_STD_FORMAT}
    LOGGER_USE_STD_FORMAT_STRING=$<BOOL:${LOGGER_USE_STD_FORMAT_STRING}>
)

target_compile_definitions(${PROJECT_NAME} PRIVATE HAS_LOGGER_SQL=${HAS_LOGGER_SQL})
target_include_directories(${PROJECT_NAME} PUBLIC 
    $<BUILD_INTERFACE:${LOGGER_INCLUDE_DIR}>
    $<BUILD_INTERFACE:${LOGGER_INCLUDE_DIR}/Session>
    $<INSTALL_INTERFACE:include>
    $<INSTALL_INTERFACE:include/Session>
)
if(BUILD_LOGGER_SQL)
    target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
endif()
if(LOGGER_STANDALONE_PROJECT AND TARGET common_options)
    target_compile_options(${PROJECT_NAME} PRIVATE
        $<TARGET_PROPERTY:common_options,INTERFACE_COMPILE_OPTIONS>
    )
endif()
if(BUILD_LOGGER_SQL)
    target_link_libraries(${PROJECT_NAME} PRIVATE SQLite3::SQLite3)
endif()
#------------------------------------------------------------------------------------------
if (NOT LOGGER_HAS_STD_FORMAT)
    target_link_libraries(${PROJECT_NAME} PUBLIC fmt::fmt)
endif()
#------------------------------------------------------------------------------------------
# Alias for Logger library
add_library(Logger::logger ALIAS ${PROJECT_NAME})
#------------------------------------------------------------------------------------------
# Set LOGGER_LIBRARIES variable
if(LOGGER_STANDALONE_PROJECT)
    set(LOGGER_LIBRARIES Logger::logger)
else()
    set(LOGGER_LIBRARIES Logger::logger PARENT_SCOPE)
endif()
message(STATUS "LOGGER_LIBRARIES: ${LOGGER_LIBRARIES}")
#------------------------------------------------------------------------------------------
# Building examples
if(BUILD_LOGGER_EXAMPLE)
    set(LOGGER_EXAMPLE_NAME "${PROJECT_NAME}_example")
    add_executable(${LOGGER_EXAMPLE_NAME} example/main.cpp)
    target_link_libraries(${LOGGER_EXAMPLE_NAME} PRIVATE ${PROJECT_NAME})
    if(LOGGER_STANDALONE_PROJECT)
        target_link_libraries(${LOGGER_EXAMPLE_NAME} PRIVATE common_options)
    endif()
endif()
#------------------------------------------------------------------------------------------
# Enable CTest at the top level so `ctest` from the build root discovers the benchmark/
# subdirectory tests (e.g. the concurrency-correctness harness).
if(LOGGER_STANDALONE_PROJECT)
    enable_testing()
endif()
#------------------------------------------------------------------------------------------
# Benchmarks
if(BUILD_LOGGER_BENCHMARKS)
    if(LOGGER_STANDALONE_PROJECT)
        add_subdirectory(benchmark)
    else()
        message(FATAL_ERROR "Logger: BUILD_LOGGER_BENCHMARKS is ON but benchmarks build only when Logger is the top project. "
                            "Configure with -DBUILD_LOGGER_BENCHMARKS=OFF.")
    endif()
endif()
#------------------------------------------------------------------------------------------
# Unit tests
if(BUILD_LOGGER_TESTS)
    if(LOGGER_STANDALONE_PROJECT)
        add_subdirectory(tests)
    else()
        message(FATAL_ERROR "Logger: BUILD_LOGGER_TESTS is ON but tests build only when Logger is the top project. "
                            "Configure with -DBUILD_LOGGER_TESTS=OFF.")
    endif()
endif()
#------------------------------------------------------------------------------------------
# Compiler-specific flags
if(MSVC)
    set(CMAKE_CXX_FLAGS_RELEASE "/O2 /MD")
    set(CMAKE_CXX_FLAGS_DEBUG "/Od /MDd")
    target_compile_options(${PROJECT_NAME} PRIVATE 
        "$<$<CONFIG:Release>:/O2>" 
        "$<$<CONFIG:Debug>:/Od>" 
        "$<$<CONFIG:Debug>:/Zi>"
    )
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        target_link_options(${PROJECT_NAME} PRIVATE /DEBUG)
    endif()

    set_target_properties(${PROJECT_NAME} PROPERTIES
        WINDOWS_EXPORT_ALL_SYMBOLS TRUE
    )
else()
    # For non-MSVC compilers
    target_compile_options(${PROJECT_NAME} PRIVATE 
        "$<$<CONFIG:Release>:-O3>"
    )
    # Conditionally include AddressSanitizer flags only if standalone and in Debug mode
    if(LOGGER_STANDALONE_PROJECT AND "${CMAKE_CXX_COMPILER_ID}" MATCHES "Clang|GNU")
        set(SANITIZE_FLAGS "$<$<CONFIG:Debug>:-fsanitize=address>")
        target_compile_options(${PROJECT_NAME} PRIVATE 
            "$<$<CONFIG:Debug>:-g>"
            "$<$<CONFIG:Debug>:-O0>"
        )
        
        target_compile_options(${PROJECT_NAME} PUBLIC ${SANITIZE_FLAGS})
        target_link_options(${PROJECT_NAME} PUBLIC ${SANITIZE_FLAGS})
    endif()
endif()
#------------------------------------------------------------------------------------------
if(LOGGER_DEBUG)
    target_compile_definitions(${PROJECT_NAME} PRIVATE LOGGER_DEBUG)
    if(BUILD_LOGGER_EXAMPLE)
        target_compile_definitions(${LOGGER_EXAMPLE_NAME} PRIVATE LOGGER_DEBUG)
    endif()
endif()
#------------------------------------------------------------------------------------------
# Doxygen (only if it's a standalone project)
if(DOXYGEN_FOUND AND LOGGER_STANDALONE_PROJECT)
    set(DOXYGEN_IN ${CMAKE_CURRENT_SOURCE_DIR}/docs/Doxyfile.in)
    set(DOXYGEN_OUT ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile)
    configure_file(${DOXYGEN_IN} ${DOXYGEN_OUT} @ONLY)
    add_custom_target(docs
        COMMAND ${DOXYGEN_EXECUTABLE} ${DOXYGEN_OUT}
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        COMMENT "Generating documentation with Doxygen"
        VERBATIM)
endif()
#------------------------------------------------------------------------------------------
# Export the library targets (only if it's a standalone project)
if(LOGGER_STANDALONE_PROJECT)
    include(GNUInstallDirs)
    install(TARGETS ${PROJECT_NAME} EXPORT LoggerTargets
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    )

    install(DIRECTORY ${LOGGER_INCLUDE_DIR}/${LOGGER_PROJECT_NAME} DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

    install(EXPORT LoggerTargets
        FILE LoggerTargets.cmake
        NAMESPACE Logger::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${LOGGER_PROJECT_NAME}
    )
endif()
#------------------------------------------------------------------------------------------
