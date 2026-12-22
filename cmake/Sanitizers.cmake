function(
  nssomi_enable_sanitizers
  project_name
  ENABLE_SANITIZER_ADDRESS
  ENABLE_SANITIZER_LEAK
  ENABLE_SANITIZER_UNDEFINED_BEHAVIOR
  ENABLE_SANITIZER_THREAD
  ENABLE_SANITIZER_MEMORY)

  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID MATCHES ".*Clang")
    set(SANITIZERS "")

    if(${ENABLE_SANITIZER_ADDRESS})
      list(APPEND SANITIZERS "address")
    endif()

    # На Linux LSan уже встроен в ASan; добавляем отдельно, только если ASan выключен
    if(${ENABLE_SANITIZER_LEAK} AND NOT ${ENABLE_SANITIZER_ADDRESS})
      list(APPEND SANITIZERS "leak")
    endif()

    if(${ENABLE_SANITIZER_UNDEFINED_BEHAVIOR})
      list(APPEND SANITIZERS "undefined")
    endif()

    if(${ENABLE_SANITIZER_THREAD})
      if("address" IN_LIST SANITIZERS OR "leak" IN_LIST SANITIZERS)
        message(WARNING "Thread sanitizer does not work with Address and Leak sanitizer enabled")
      else()
        list(APPEND SANITIZERS "thread")
      endif()
    endif()

    if(${ENABLE_SANITIZER_MEMORY} AND CMAKE_CXX_COMPILER_ID MATCHES ".*Clang")
      message(
        WARNING
          "Memory sanitizer requires all the code (including libc++) to be MSan-instrumented otherwise it reports false positives"
      )
      if("address" IN_LIST SANITIZERS
         OR "thread" IN_LIST SANITIZERS
         OR "leak" IN_LIST SANITIZERS)
        message(WARNING "Memory sanitizer does not work with Address, Thread or Leak sanitizer enabled")
      else()
        list(APPEND SANITIZERS "memory")
      endif()
    endif()
  elseif(MSVC)
    if(${ENABLE_SANITIZER_ADDRESS})
      list(APPEND SANITIZERS "address")
    endif()
    if(${ENABLE_SANITIZER_LEAK}
       OR ${ENABLE_SANITIZER_UNDEFINED_BEHAVIOR}
       OR ${ENABLE_SANITIZER_THREAD}
       OR ${ENABLE_SANITIZER_MEMORY})
      message(WARNING "MSVC only supports address sanitizer")
    endif()
  endif()

  list(
    JOIN
    SANITIZERS
    ","
    LIST_OF_SANITIZERS)

  if(LIST_OF_SANITIZERS AND NOT "${LIST_OF_SANITIZERS}" STREQUAL "")
    if(NOT MSVC)
      set(SAN_COMPILE_OPTIONS
        -fsanitize=${LIST_OF_SANITIZERS}
        -fno-omit-frame-pointer
        -U_FORTIFY_SOURCE
      )
      set(SAN_LINK_OPTIONS
        -fsanitize=${LIST_OF_SANITIZERS}
      )

      # Останавливать выполнение сразу при обнаружении Undefined Behavior
      if("undefined" IN_LIST SANITIZERS)
        list(APPEND SAN_COMPILE_OPTIONS -fno-sanitize-recover=undefined)
        list(APPEND SAN_LINK_OPTIONS -fno-sanitize-recover=undefined)
      endif()

      # Ускоряем работу санитайзеров в Debug-сборке без потери качества отладки
      if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        list(APPEND SAN_COMPILE_OPTIONS -O1)
      endif()

      target_compile_options(${project_name} INTERFACE ${SAN_COMPILE_OPTIONS})
      target_link_options(${project_name} INTERFACE ${SAN_LINK_OPTIONS})
    else()
      string(FIND "$ENV{PATH}" "$ENV{VSINSTALLDIR}" index_of_vs_install_dir)
      if("${index_of_vs_install_dir}" STREQUAL "-1")
        message(
          SEND_ERROR
            "Using MSVC sanitizers requires setting the MSVC environment before building the project. Please manually open the MSVC command prompt and rebuild the project."
        )
      endif()
      target_compile_options(${project_name} INTERFACE /fsanitize=${LIST_OF_SANITIZERS} /Zi /INCREMENTAL:NO)
      target_compile_definitions(${project_name} INTERFACE _DISABLE_VECTOR_ANNOTATION _DISABLE_STRING_ANNOTATION)
      target_link_options(${project_name} INTERFACE /INCREMENTAL:NO)
    endif()
  endif()

endfunction()
