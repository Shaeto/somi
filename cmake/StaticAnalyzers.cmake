macro(nssomi_enable_cppcheck WARNINGS_AS_ERRORS CPPCHECK_OPTIONS)
  find_program(CPPCHECK cppcheck)
  find_program(HTMLREPORT_PATH cppcheck-htmlreport)
  if(CPPCHECK)

    if(CMAKE_GENERATOR MATCHES ".*Visual Studio.*")
      set(CPPCHECK_TEMPLATE "vs")
    else()
      set(CPPCHECK_TEMPLATE "gcc")
    endif()

    # Define the cppcheck cache directory
    set(CPPCHECK_CACHE_DIR "${CMAKE_BINARY_DIR}/cppcheck-cache")
    set(HTMLREPORT_DIR "${CMAKE_BINARY_DIR}/cppcheck-html-report")

    # Create directories for cppcheck cache and html report
    file(MAKE_DIRECTORY "${CPPCHECK_CACHE_DIR}")
    file(MAKE_DIRECTORY "${HTMLREPORT_DIR}")

    if("${CPPCHECK_OPTIONS}" STREQUAL "")
      # Enable all warnings that are actionable by the user of this toolset
      # style should enable the other 3, but we'll be explicit just in case
      set(SUPPRESS_DIR "*:${CMAKE_CURRENT_BINARY_DIR}/_deps/*.h")
      message(STATUS "CPPCHECK_OPTIONS suppress: ${SUPPRESS_DIR}")
      set(SOMI_CXX_CPPCHECK
          ${CPPCHECK}
          --template=${CPPCHECK_TEMPLATE}
          --enable=style,performance,warning,portability
          --check-level=exhaustive
          --inline-suppr
          --cppcheck-build-dir=${CPPCHECK_CACHE_DIR}
          # We cannot act on a bug/missing feature of cppcheck
          --suppress=cppcheckError
          --suppress=internalAstError
          # if a file does not have an internalAstError, we get an unmatchedSuppression error
          --suppress=unmatchedSuppression
          # noisy and incorrect sometimes
          --suppress=passedByValue
          # not required for now
          --suppress=functionStatic
          --suppress=noExplicitConstructor
          --suppress=constParameter
          # ignores code that cppcheck thinks is invalid C++
          --suppress=syntaxError
          --suppress=preprocessorErrorDirective
          --inconclusive
          --suppress=${SUPPRESS_DIR}
          --suppress=*:*/antlr4-runtime/*
          --suppress=*:*/antlr4cpp_generated_src/*)
    else()
      # if the user provides a CPPCHECK_OPTIONS with a template specified, it will override this template
      set(SOMI_CXX_CPPCHECK
          ${CPPCHECK}
          --template=${CPPCHECK_TEMPLATE}
          --cppcheck-build-dir=${CPPCHECK_CACHE_DIR}
          ${CPPCHECK_OPTIONS})
    endif()

    if(NOT
       "${CMAKE_CXX_STANDARD}"
       STREQUAL
       "")
      set(SOMI_CXX_CPPCHECK ${SOMI_CXX_CPPCHECK} --std=c++${CMAKE_CXX_STANDARD})
    endif()
    if(${WARNINGS_AS_ERRORS})
      list(APPEND SOMI_CXX_CPPCHECK --error-exitcode=2)
    endif()
    # Get physical cores (actual hardware cores)
    cmake_host_system_information(RESULT cppcheck_num_processes QUERY NUMBER_OF_PHYSICAL_CORES)
    add_custom_target(run_cppcheck
      COMMAND ${SOMI_CXX_CPPCHECK}
        --project=${CMAKE_BINARY_DIR}/compile_commands.json
        -j ${cppcheck_num_processes}
        --xml
        --output-file=${CMAKE_BINARY_DIR}/cppcheck.xml
      BYPRODUCTS ${CMAKE_BINARY_DIR}/cppcheck.xml
      WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
      DEPENDS somid # зависимость от основного модуля для которого происходит генерация исходных текстов
      COMMENT "Running Cppcheck static analysis..."
      VERBATIM
    )
    add_custom_target(cppcheck_htmlreport
      COMMAND ${HTMLREPORT_PATH} --file=${CMAKE_BINARY_DIR}/cppcheck.xml --report-dir=${HTMLREPORT_DIR} --source-dir=${CMAKE_SOURCE_DIR}
      WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
      COMMENT "Generating Cppcheck HTML report..."
      VERBATIM
    )
  else()
    message(${WARNING_MESSAGE} "cppcheck requested but executable not found")
  endif()
endmacro()

macro(nssomi_enable_clang_tidy target WARNINGS_AS_ERRORS)

  find_program(CLANGTIDY clang-tidy)
  if(CLANGTIDY)
    if(NOT
       CMAKE_CXX_COMPILER_ID
       MATCHES
       ".*Clang")

      get_target_property(TARGET_PCH ${target} INTERFACE_PRECOMPILE_HEADERS)

      if("${TARGET_PCH}" STREQUAL "TARGET_PCH-NOTFOUND")
        get_target_property(TARGET_PCH ${target} PRECOMPILE_HEADERS)
      endif()

      if(NOT ("${TARGET_PCH}" STREQUAL "TARGET_PCH-NOTFOUND"))
        message(
          SEND_ERROR
            "clang-tidy cannot be enabled with non-clang compiler and PCH, clang-tidy fails to handle gcc's PCH file")
      endif()
    endif()

    # construct the clang-tidy command line
    set(CLANG_TIDY_OPTIONS
        ${CLANGTIDY}
        -checks=-*,clang-analyzer-*
        -extra-arg=-Wno-unknown-warning-option
        -extra-arg=-Wno-ignored-optimization-argument
        -extra-arg=-Wno-unused-command-line-argument
        -p)
    # set standard
    if(NOT
       "${CMAKE_CXX_STANDARD}"
       STREQUAL
       "")
      if("${CLANG_TIDY_OPTIONS_DRIVER_MODE}" STREQUAL "cl")
        set(CLANG_TIDY_OPTIONS ${CLANG_TIDY_OPTIONS} -extra-arg=/std:c++${CMAKE_CXX_STANDARD})
      else()
        set(CLANG_TIDY_OPTIONS ${CLANG_TIDY_OPTIONS} -extra-arg=-std=c++${CMAKE_CXX_STANDARD})
      endif()
    endif()

    # set warnings as errors
    if(${WARNINGS_AS_ERRORS})
      list(APPEND CLANG_TIDY_OPTIONS -warnings-as-errors=*)
    endif()

    message("Also setting clang-tidy globally")
    set(CMAKE_CXX_CLANG_TIDY ${CLANG_TIDY_OPTIONS})
  else()
    message(${WARNING_MESSAGE} "clang-tidy requested but executable not found")
  endif()
endmacro()

macro(nssomi_enable_include_what_you_use)
  find_program(INCLUDE_WHAT_YOU_USE include-what-you-use)
  if(INCLUDE_WHAT_YOU_USE)
    set(CMAKE_CXX_INCLUDE_WHAT_YOU_USE ${INCLUDE_WHAT_YOU_USE})
  else()
    message(${WARNING_MESSAGE} "include-what-you-use requested but executable not found")
  endif()
endmacro()
