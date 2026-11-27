# https://github.com/cpp-best-practices/cmake_template
cmake_minimum_required(VERSION 3.25)

# currently we use c++20
set(CMAKE_CXX_STANDARD 20)

# strongly encouraged to enable this globally to avoid conflicts between
# -Wpedantic being enabled and -std=c++20 and -std=gnu++20 for example
# when compiling with PCH enabled
set(CMAKE_CXX_EXTENSIONS OFF)

set(NSSOMI_RELEASEDATE 2026)
set(NSSOMI_VERSION_MAJOR 4)
set(NSSOMI_VERSION_MINOR 5)
set(NSSOMI_VERSION_PATCH 0)

project(
  somi
  VERSION "${NSSOMI_VERSION_MAJOR}.${NSSOMI_VERSION_MINOR}.${NSSOMI_VERSION_PATCH}"
  DESCRIPTION ""
  HOMEPAGE_URL "https://www.novoscript.ru"
  LANGUAGES CXX C)

include(GNUInstallDirs)

find_package(Perl REQUIRED)
find_package(PerlLibs)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# please remove it when minimal requirement for cmake will be set to 3.26
if(CMAKE_VERSION VERSION_LESS "3.26.0") 
  # this fixes problem https://gitlab.kitware.com/cmake/cmake/-/issues/22637
  list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake/fixes")
endif()

include(ProjectOptions.cmake)

nssomi_setup_options()

nssomi_global_options()
include(Dependencies.cmake)
nssomi_setup_dependencies()

nssomi_local_options()

# every declaration not explicitly marked with a visibility attribute has a hidden visibility
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

target_compile_features(nssomi_options INTERFACE cxx_std_${CMAKE_CXX_STANDARD})

string(APPEND SOMI_DATADIR ${CMAKE_INSTALL_DATAROOTDIR} "/somi")
string(APPEND SOMI_LOCALSTATEDIR ${CMAKE_INSTALL_LOCALSTATEDIR} "/lib/somi" )
set(SOMI_LOCALEDIR ${CMAKE_INSTALL_LOCALEDIR} )
string(APPEND SOMI_DOCDIR ${CMAKE_INSTALL_DATAROOTDIR} "/doc/somi" )
set(SOMI_LIBPERL_DIR "lib/somi")

# https://github.com/antlr/antlr4/blob/dev/runtime/Cpp/cmake/README.md
# add external build for antlrcpp
# include(cmake/ExternalAntlr4Cpp.cmake)

set(ANTLR_EXECUTABLE /usr/share/java/stringtemplate4.jar:/usr/share/java/antlr4.jar:/usr/share/java/antlr4-runtime.jar:/usr/share/java/antlr3-runtime.jar/:/usr/share/java/treelayout.jar)
set(ANTLR4_INCLUDE_DIRS /usr/include/antlr4-runtime)
set(ANTLR4_LIBS -lantlr4-runtime)

# add macros to generate ANTLR Cpp code from grammar
find_package(ANTLR)

if(NOT ANTLR_EXECUTABLE)
  message(FATAL_ERROR "antlr4 not found")
else()
  message("ANTLR_EXECUTABLE = ${ANTLR_EXECUTABLE}")
  message("ANTLR4_LIBS = ${ANTLR4_LIBS}")
  message("ANTLR4_INCLUDE_DIRS = ${ANTLR4_INCLUDE_DIRS}")
endif()

find_package(Boost 1.81 REQUIRED CONFIG COMPONENTS thread chrono)
find_package(Threads REQUIRED)
find_package(Lua REQUIRED)
find_package(LibXml2 REQUIRED)

find_package(ImageMagick REQUIRED COMPONENTS Magick++ MagickWand MagickCore)
find_package(ImageMagick COMPONENTS convert)
if(NOT ImageMagick_convert_EXECUTABLE)
    find_package(ImageMagick COMPONENTS magick)
endif()
if(ImageMagick_VERSION_STRING)
  if (ImageMagick_VERSION_STRING MATCHES "^([0-9]+:)?([0-9]+)")
    if(CMAKE_MATCH_2)
        set(IMAGEMAGICK_MAJOR_VERSION "${CMAKE_MATCH_2}")
    else()
        set(IMAGEMAGICK_MAJOR_VERSION "${CMAKE_MATCH_1}")
    endif()
  else()
    set(IMAGEMAGICK_MAJOR_VERSION 6)
  endif()
else()
  set(IMAGEMAGICK_MAJOR_VERSION 6)
endif()

find_package(PostgreSQL REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(ZLIB REQUIRED)
find_package(CURL REQUIRED)
find_package(msgpack-cxx REQUIRED)

find_library(ZIP_LIBRARY NAMES zip)
find_library(SYSTEMD_LIBRARY NAMES systemd)

find_package(PkgConfig)
pkg_check_modules(YAMLCPP REQUIRED yaml-cpp)
pkg_check_modules(SOMIPQXX REQUIRED somi-libpqxx)

find_package(Gettext REQUIRED)

include(CheckIncludeFile)
include(CheckIncludeFileCXX)
include(CheckFunctionExists)
include(CheckCXXSymbolExists)
include(CheckTypeSize)

check_type_size(char16_t CHAR16_T LANGUAGE CXX)
check_function_exists(cuserid HAVE_CUSERID)
check_include_file(fcntl.h HAVE_FCNTL_H)
check_include_file(features.h HAVE_FEATURES_H)
check_function_exists(flock HAVE_FLOCK)
check_include_file(gusi.h HAVE_GUSI_H)
check_include_file(inttypes.h HAVE_INTTYPES_H)
check_include_file(io.h HAVE_IO_H)
check_function_exists(itoa HAVE_ITOA)
check_include_file(libiberty/libiberty.h HAVE_LIBIBERTY_LIBIBERTY_H)
check_include_file(systemd/sd-journal.h HAVE_LIBSYSTEMD)
check_include_file(malloc.h HAVE_MALLOC_H)
check_function_exists(memrchr HAVE_MEMRCHR)
check_include_file_cxx(optional HAVE_OPTIONAL)
check_include_file_cxx(experimental/optional HAVE_EXP_OPTIONAL)
check_cxx_symbol_exists(std::vsnprintf cstdio HAVE_PROTOTYPE_STD__VSNPRINTF)
check_function_exists(strcasecmp HAVE_PROTOTYPE_STRCASECMP)
check_function_exists(strncasecmp HAVE_PROTOTYPE_STRNCASECMP)
check_function_exists(setsid HAVE_SETSID)
check_include_file(stat.h HAVE_STAT_H)
check_include_file_cxx(string HAVE_STL_STRING)
check_include_file(sys/capability.h HAVE_SYS_CAPABILITY_H)
check_include_file(sys/file.h HAVE_SYS_FILE_H)
check_include_file(sys/syslog.h HAVE_SYSLOG)
check_include_file(sys/socket.h HAVE_SYS_SOCKET_H)
check_include_file(poll.h HAVE_POLL_H)
check_include_file(sys/stat.h HAVE_SYS_STAT_H)
check_include_file(sys/statvfs.h HAVE_SYS_STATVFS_H)
check_include_file(sys/time.h HAVE_SYS_TIME_H)
check_include_file(sys/types.h HAVE_SYS_TYPES_H)
check_include_file(sys/utsname.h HAVE_SYS_UTSNAME_H)
check_include_file(sys/wait.h HAVE_SYS_WAIT_H)
check_function_exists(uname HAVE_UNAME)
check_include_file(unistd.h HAVE_UNISTD_H)
check_function_exists(usleep HAVE_USLEEP)
check_function_exists(vsnprintf HAVE_VSNPRINTF)
check_include_file(windows.h HAVE_WINDOWS_H)
check_include_file(winsock.h HAVE_WINSOCK_H)

configure_file("include/somi/config.h.in" "${CMAKE_BINARY_DIR}/include/somi/config.h" ESCAPE_QUOTES)

include_directories( "${CMAKE_BINARY_DIR}/include" )
include_directories( "${CMAKE_SOURCE_DIR}/include" )

enable_testing()
set(MEMORYCHECK_TYPE "Valgrind")
set(MEMORYCHECK_COMMAND_OPTIONS "--leak-check=full --error-exitcode=1 --track-origins=yes")
include (CTest)

# required for testing
set(CMAKE_SOMI_TESTS_ROOT_DIRECTORY "${CMAKE_BINARY_DIR}/tests.root")
set(CMAKE_SOMI_TESTS_WIDGETS_PATHS "${CMAKE_SOURCE_DIR}/web/widgets:${CMAKE_BINARY_DIR}/web/widgets")
file(MAKE_DIRECTORY "${CMAKE_SOMI_TESTS_ROOT_DIRECTORY}/var/${PROJECT_NAME}")
file(MAKE_DIRECTORY "${CMAKE_SOMI_TESTS_ROOT_DIRECTORY}/var/run/${PROJECT_NAME}/session")
file(MAKE_DIRECTORY "${CMAKE_SOMI_TESTS_ROOT_DIRECTORY}/var/lib/${PROJECT_NAME}")
file(MAKE_DIRECTORY "${CMAKE_SOMI_TESTS_ROOT_DIRECTORY}/var/log/${PROJECT_NAME}")
file(MAKE_DIRECTORY "${CMAKE_SOMI_TESTS_ROOT_DIRECTORY}/usr/share/${PROJECT_NAME}/web")

# разделяемый между проектами список таблиц свойств СОМИ
set(SOMI_PROPERTIES_TABLE_LIST
  aeLocalTable aeRemoteTable aeACLTable hl7ServiceTable hl7RemoteTable hl7ACLTable storageTable
  automationTable priorTable proxyTable vnaStudyRetentionTable vnaStudyCompressionTable
  userAccountTable groupAccessTable routeTable statKeyTable hl7RouteTable oauthAccessTable
  clientAccountTable workerTable certificateTable cryptoKeyTable incomingCallTable
  metricCatalogTable metricValuesTable
)

add_subdirectory(bin)
add_subdirectory(conf)
add_subdirectory(database)
add_subdirectory(dict)
add_subdirectory(doc)
add_subdirectory(locale)
add_subdirectory(lib)
add_subdirectory(patches)
add_subdirectory(pki)
add_subdirectory(src)
add_subdirectory(tools)
add_subdirectory(web)
add_subdirectory(schemas)
add_subdirectory(openapi)
add_subdirectory(t)

install(FILES CHANGELOG.md DESTINATION ${SOMI_DOCDIR})
