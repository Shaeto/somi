include(CheckCXXCompilerFlag)

macro(
  nssomi_enable_hardening
  target
  global
  ubsan_minimal_runtime)

  set(NEW_COMPILE_OPTIONS "")
  set(NEW_LINK_OPTIONS "")
  set(NEW_CXX_DEFINITIONS "")

  message(STATUS "** Enabling Hardening (Target ${target}) **")

  if(MSVC)
    list(APPEND NEW_COMPILE_OPTIONS /sdl /DYNAMICBASE /guard:cf)
    message(STATUS "*** MSVC flags: /sdl /DYNAMICBASE /guard:cf /NXCOMPAT /CETCOMPAT")
    list(APPEND NEW_LINK_OPTIONS /NXCOMPAT /CETCOMPAT)

  elseif(CMAKE_CXX_COMPILER_ID MATCHES ".*Clang|GNU")
    list(APPEND NEW_CXX_DEFINITIONS _GLIBCXX_ASSERTIONS)
    message(STATUS "*** GLIBC++ Assertions (vector[], string[], ...) enabled")

    # _FORTIFY_SOURCE работает только с оптимизацией (-O1+) и конфликтует с ASan
    if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug" AND NOT NSSOMI_ENABLE_SANITIZER_ADDRESS)
      list(APPEND NEW_COMPILE_OPTIONS -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=3)
      message(STATUS "*** g++/clang _FORTIFY_SOURCE=3 enabled")
    else()
      list(APPEND NEW_COMPILE_OPTIONS -U_FORTIFY_SOURCE)
      message(STATUS "*** g++/clang _FORTIFY_SOURCE disabled (Debug build or ASan enabled)")
    endif()

    check_cxx_compiler_flag(-fstack-protector-strong STACK_PROTECTOR)
    if(STACK_PROTECTOR)
      list(APPEND NEW_COMPILE_OPTIONS -fstack-protector-strong)
      message(STATUS "*** g++/clang -fstack-protector-strong enabled")
    else()
      message(STATUS "*** g++/clang -fstack-protector-strong NOT enabled (not supported)")
    endif()

    check_cxx_compiler_flag(-fcf-protection CF_PROTECTION)
    if(CF_PROTECTION)
      list(APPEND NEW_COMPILE_OPTIONS -fcf-protection)
      message(STATUS "*** g++/clang -fcf-protection enabled")
    else()
      message(STATUS "*** g++/clang -fcf-protection NOT enabled (not supported)")
    endif()

    check_cxx_compiler_flag(-fstack-clash-protection CLASH_PROTECTION)
    if(CLASH_PROTECTION)
      if(LINUX OR CMAKE_CXX_COMPILER_ID MATCHES "GNU")
        list(APPEND NEW_COMPILE_OPTIONS -fstack-clash-protection)
        message(STATUS "*** g++/clang -fstack-clash-protection enabled")
      else()
        message(STATUS "*** g++/clang -fstack-clash-protection NOT enabled (clang on non-Linux)")
      endif()
    else()
      message(STATUS "*** g++/clang -fstack-clash-protection NOT enabled (not supported)")
    endif()
  endif()

  # ubsan_minimal_runtime несовместим с обычным UBSan и ASan
  if(${ubsan_minimal_runtime}
     AND NOT NSSOMI_ENABLE_SANITIZER_UNDEFINED_BEHAVIOR
     AND NOT NSSOMI_ENABLE_SANITIZER_ADDRESS)
    check_cxx_compiler_flag("-fsanitize=undefined -fno-sanitize-recover=undefined -fsanitize-minimal-runtime"
                            MINIMAL_RUNTIME)
    if(MINIMAL_RUNTIME)
      list(APPEND NEW_COMPILE_OPTIONS -fsanitize=undefined -fsanitize-minimal-runtime)
      list(APPEND NEW_LINK_OPTIONS -fsanitize=undefined -fsanitize-minimal-runtime)

      if(NOT ${global})
        list(APPEND NEW_COMPILE_OPTIONS -fno-sanitize-recover=undefined)
        list(APPEND NEW_LINK_OPTIONS -fno-sanitize-recover=undefined)
      else()
        message(STATUS "** not enabling -fno-sanitize-recover=undefined for global consumption")
      endif()

      message(STATUS "*** ubsan minimal runtime enabled")
    else()
      message(STATUS "*** ubsan minimal runtime NOT enabled (not supported)")
    endif()
  else()
    message(STATUS "*** ubsan minimal runtime NOT enabled (not requested or full sanitizers active)")
  endif()

  message(STATUS "** Hardening Compiler Flags: ${NEW_COMPILE_OPTIONS}")
  message(STATUS "** Hardening Linker Flags: ${NEW_LINK_OPTIONS}")
  message(STATUS "** Hardening Compiler Defines: ${NEW_CXX_DEFINITIONS}")

  if(${global})
    message(STATUS "** Setting hardening options globally for all dependencies")
    list(JOIN NEW_COMPILE_OPTIONS " " NEW_COMPILE_OPTIONS_STR)
    list(JOIN NEW_LINK_OPTIONS " " NEW_LINK_OPTIONS_STR)

    set(NEW_CXX_DEFINITIONS_STR "")
    foreach(DEF IN LISTS NEW_CXX_DEFINITIONS)
      set(NEW_CXX_DEFINITIONS_STR "${NEW_CXX_DEFINITIONS_STR} -D${DEF}")
    endforeach()

    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${NEW_COMPILE_OPTIONS_STR} ${NEW_CXX_DEFINITIONS_STR}")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} ${NEW_LINK_OPTIONS_STR}")
    set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} ${NEW_LINK_OPTIONS_STR}")
  else()
    target_compile_options(${target} INTERFACE ${NEW_COMPILE_OPTIONS})
    target_link_options(${target} INTERFACE ${NEW_LINK_OPTIONS})
    target_compile_definitions(${target} INTERFACE ${NEW_CXX_DEFINITIONS})
  endif()
endmacro()
