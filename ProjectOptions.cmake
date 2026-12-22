#include(cmake/SystemLink.cmake)
include(CMakeDependentOption)
include(CheckCXXCompilerFlag)

macro(nssomi_supports_sanitizers)
  if((CMAKE_CXX_COMPILER_ID MATCHES ".*Clang.*" OR CMAKE_CXX_COMPILER_ID MATCHES ".*GNU.*") AND NOT WIN32)
    set(SUPPORTS_UBSAN ON)
  else()
    set(SUPPORTS_UBSAN OFF)
  endif()

  if((CMAKE_CXX_COMPILER_ID MATCHES ".*Clang.*" OR CMAKE_CXX_COMPILER_ID MATCHES ".*GNU.*") AND WIN32)
    set(SUPPORTS_ASAN OFF)
  else()
    set(SUPPORTS_ASAN ON)
  endif()
endmacro()

macro(nssomi_setup_options)
  option(NSSOMI_ENABLE_HARDENING "Enable hardening" ON)
  option(NSSOMI_ENABLE_COVERAGE "Enable coverage reporting" OFF)
  cmake_dependent_option(
    NSSOMI_ENABLE_GLOBAL_HARDENING
    "Attempt to push hardening options to built dependencies"
    ON
    NSSOMI_ENABLE_HARDENING
    OFF)

  nssomi_supports_sanitizers()

  if(NOT PROJECT_IS_TOP_LEVEL OR NSSOMI_PACKAGING_MAINTAINER_MODE)
    option(NSSOMI_ENABLE_IPO "Enable IPO/LTO" ON)
    option(NSSOMI_WARNINGS_AS_ERRORS "Treat Warnings As Errors" OFF)
    option(NSSOMI_ENABLE_USER_LINKER "Enable user-selected linker" OFF)
    option(NSSOMI_ENABLE_SANITIZER_ADDRESS "Enable address sanitizer" OFF)
    option(NSSOMI_ENABLE_SANITIZER_LEAK "Enable leak sanitizer" OFF)
    option(NSSOMI_ENABLE_SANITIZER_UNDEFINED "Enable undefined sanitizer" OFF)
    option(NSSOMI_ENABLE_SANITIZER_THREAD "Enable thread sanitizer" OFF)
    option(NSSOMI_ENABLE_SANITIZER_MEMORY "Enable memory sanitizer" OFF)
    option(NSSOMI_ENABLE_UBSAN_MINIMAL_RUNTIME "Enable minimal UBSan runtime in production" OFF)
    option(NSSOMI_ENABLE_UNITY_BUILD "Enable unity builds" OFF)
    option(NSSOMI_ENABLE_CLANG_TIDY "Enable clang-tidy" OFF)
    option(NSSOMI_ENABLE_CPPCHECK "Enable cpp-check analysis" OFF)
    option(NSSOMI_ENABLE_PCH "Enable precompiled headers" OFF)
    option(NSSOMI_ENABLE_CACHE "Enable ccache" OFF)
  else()
    option(NSSOMI_ENABLE_IPO "Enable IPO/LTO" OFF)
    option(NSSOMI_WARNINGS_AS_ERRORS "Treat Warnings As Errors" ON)
    option(NSSOMI_ENABLE_USER_LINKER "Enable user-selected linker" OFF)
    option(NSSOMI_ENABLE_SANITIZER_ADDRESS "Enable address sanitizer" ${SUPPORTS_ASAN})
    option(NSSOMI_ENABLE_SANITIZER_LEAK "Enable leak sanitizer" OFF)
    option(NSSOMI_ENABLE_SANITIZER_UNDEFINED "Enable undefined sanitizer" ${SUPPORTS_UBSAN})
    option(NSSOMI_ENABLE_SANITIZER_THREAD "Enable thread sanitizer" OFF)
    option(NSSOMI_ENABLE_SANITIZER_MEMORY "Enable memory sanitizer" OFF)
    option(NSSOMI_ENABLE_UBSAN_MINIMAL_RUNTIME "Enable minimal UBSan runtime in production" OFF)
    option(NSSOMI_ENABLE_UNITY_BUILD "Enable unity builds" OFF)
    option(NSSOMI_ENABLE_CLANG_TIDY "Enable clang-tidy" ON)
    option(NSSOMI_ENABLE_CPPCHECK "Enable cpp-check analysis" ON)
    option(NSSOMI_ENABLE_PCH "Enable precompiled headers" OFF)
    option(NSSOMI_ENABLE_CACHE "Enable ccache" ON)
  endif()

  if(NOT PROJECT_IS_TOP_LEVEL)
    mark_as_advanced(
      NSSOMI_ENABLE_IPO
      NSSOMI_WARNINGS_AS_ERRORS
      NSSOMI_ENABLE_USER_LINKER
      NSSOMI_ENABLE_SANITIZER_ADDRESS
      NSSOMI_ENABLE_SANITIZER_LEAK
      NSSOMI_ENABLE_SANITIZER_UNDEFINED
      NSSOMI_ENABLE_SANITIZER_THREAD
      NSSOMI_ENABLE_SANITIZER_MEMORY
      NSSOMI_ENABLE_UBSAN_MINIMAL_RUNTIME
      NSSOMI_ENABLE_UNITY_BUILD
      NSSOMI_ENABLE_CLANG_TIDY
      NSSOMI_ENABLE_CPPCHECK
      NSSOMI_ENABLE_COVERAGE
      NSSOMI_ENABLE_PCH
      NSSOMI_ENABLE_CACHE)
  endif()
endmacro()

macro(nssomi_global_options)
  if(NSSOMI_ENABLE_IPO)
    include(cmake/InterproceduralOptimization.cmake)
    nssomi_enable_ipo()
  endif()

  nssomi_supports_sanitizers()

  if(NSSOMI_ENABLE_HARDENING AND NSSOMI_ENABLE_GLOBAL_HARDENING)
    include(cmake/Hardening.cmake)
    if(NSSOMI_ENABLE_UBSAN_MINIMAL_RUNTIME
       AND SUPPORTS_UBSAN
       AND NOT NSSOMI_ENABLE_SANITIZER_UNDEFINED
       AND NOT NSSOMI_ENABLE_SANITIZER_ADDRESS
       AND NOT NSSOMI_ENABLE_SANITIZER_THREAD
       AND NOT NSSOMI_ENABLE_SANITIZER_LEAK)
      set(ENABLE_UBSAN_MINIMAL_RUNTIME TRUE)
    else()
      set(ENABLE_UBSAN_MINIMAL_RUNTIME FALSE)
    endif()
    nssomi_enable_hardening(nssomi_options ON ${ENABLE_UBSAN_MINIMAL_RUNTIME})
  endif()

  if(NSSOMI_ENABLE_SANITIZER_ADDRESS OR NSSOMI_ENABLE_SANITIZER_THREAD)
    set(NSSOMI_SKIP_PERL_TESTS TRUE)
  else()
    set(NSSOMI_SKIP_PERL_TESTS FALSE)
  endif()
endmacro()

macro(nssomi_local_options)
  if(PROJECT_IS_TOP_LEVEL)
    include(cmake/StandardProjectSettings.cmake)
  endif()

  add_library(nssomi_warnings INTERFACE)
  add_library(nssomi_options INTERFACE)

  include(cmake/CompilerWarnings.cmake)
  nssomi_set_project_warnings(
    nssomi_warnings
    ${NSSOMI_WARNINGS_AS_ERRORS}
    ""
    ""
    ""
    "")

  if(NSSOMI_ENABLE_USER_LINKER)
    include(cmake/Linker.cmake)
    nssomi_configure_linker(nssomi_options)
  endif()

  include(cmake/Sanitizers.cmake)
  nssomi_enable_sanitizers(
    nssomi_options
    ${NSSOMI_ENABLE_SANITIZER_ADDRESS}
    ${NSSOMI_ENABLE_SANITIZER_LEAK}
    ${NSSOMI_ENABLE_SANITIZER_UNDEFINED}
    ${NSSOMI_ENABLE_SANITIZER_THREAD}
    ${NSSOMI_ENABLE_SANITIZER_MEMORY})

  set_target_properties(nssomi_options PROPERTIES UNITY_BUILD ${NSSOMI_ENABLE_UNITY_BUILD})

  if(NSSOMI_ENABLE_PCH)
    target_precompile_headers(
      nssomi_options
      INTERFACE
      <vector>
      <string>
      <utility>)
  endif()

  if(NSSOMI_ENABLE_CACHE)
    include(cmake/Cache.cmake)
    nssomi_enable_cache()
  endif()

  include(cmake/StaticAnalyzers.cmake)
  if(NSSOMI_ENABLE_CLANG_TIDY)
    nssomi_enable_clang_tidy(nssomi_options ${NSSOMI_WARNINGS_AS_ERRORS})
  endif()

  if(NSSOMI_ENABLE_CPPCHECK)
    nssomi_enable_cppcheck(${NSSOMI_WARNINGS_AS_ERRORS} "" # override cppcheck options
    )
  endif()

  if(NSSOMI_ENABLE_COVERAGE)
    include(cmake/Tests.cmake)
    nssomi_enable_coverage(nssomi_options)
  endif()

  if(NSSOMI_WARNINGS_AS_ERRORS)
    check_cxx_compiler_flag("-Wl,--fatal-warnings" LINKER_FATAL_WARNINGS)
    if(LINKER_FATAL_WARNINGS)
      # This is not working consistently, so disabling for now
      # target_link_options(nssomi_options INTERFACE -Wl,--fatal-warnings)
    endif()
  endif()

  if(NSSOMI_ENABLE_HARDENING AND NOT NSSOMI_ENABLE_GLOBAL_HARDENING)
    include(cmake/Hardening.cmake)
    if(NSSOMI_ENABLE_UBSAN_MINIMAL_RUNTIME
       AND SUPPORTS_UBSAN
       AND NOT NSSOMI_ENABLE_SANITIZER_UNDEFINED
       AND NOT NSSOMI_ENABLE_SANITIZER_ADDRESS
       AND NOT NSSOMI_ENABLE_SANITIZER_THREAD
       AND NOT NSSOMI_ENABLE_SANITIZER_LEAK)
      set(ENABLE_UBSAN_MINIMAL_RUNTIME TRUE)
    else()
      set(ENABLE_UBSAN_MINIMAL_RUNTIME FALSE)
    endif()
    nssomi_enable_hardening(nssomi_options OFF ${ENABLE_UBSAN_MINIMAL_RUNTIME})
  endif()

endmacro()
