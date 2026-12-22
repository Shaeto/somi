antlr_target(ActionLexer actionLexer.g4
  LEXER
)

antlr_target(ActionParser actionParser.g4
  PARSER
  LISTENER
  DEPENDS_ANTLR ActionLexer
  COMPILE_FLAGS -lib ${ANTLR_ActionLexer_OUTPUT_DIR}
)

set_source_files_properties(${ANTLR_ActionLexer_CXX_OUTPUTS} PROPERTIES
    SKIP_LINTING ON
# опции подавления предупреждений компилятора для сгенерированных ANTLR файлов, специфично для версии antlr 4.9.x
    COMPILE_OPTIONS "-Wno-unused-parameter;-Wno-shadow;-Wno-overloaded-virtual;-Wno-attributes;-Wno-unknown-warning-option;-Wno-useless-cast"
)

set_source_files_properties(${ANTLR_ActionParser_CXX_OUTPUTS} PROPERTIES
    SKIP_LINTING ON
# опции подавления предупреждений компилятора для сгенерированных ANTLR файлов, специфично для версии antlr 4.9.x
    COMPILE_OPTIONS "-Wno-unused-parameter;-Wno-shadow;-Wno-overloaded-virtual;-Wno-attributes;-Wno-unknown-warning-option;-Wno-useless-cast"
)

add_library(somiaction interpreter.cpp error.cpp context.cpp
  ${ANTLR_ActionLexer_CXX_OUTPUTS}
  ${ANTLR_ActionParser_CXX_OUTPUTS}
)

target_include_directories(somiaction
  PRIVATE ${ANTLR4_INCLUDE_DIRS}
  PRIVATE ${ANTLR_ActionLexer_OUTPUT_DIR}
  PRIVATE ${ANTLR_ActionParser_OUTPUT_DIR}
  PRIVATE somidocuments
  PUBLIC include
)

target_link_libraries(somiaction
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC somibase
  PUBLIC somiutils
  PUBLIC somidata
  PUBLIC somihl7
  PUBLIC somiscripting_core
  PUBLIC ${ANTLR4_LIBS}
)

add_executable(somi_run_action run.cpp)
target_link_libraries(somi_run_action
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE somibase somiutils somilogger somiscripting_core somiaction somidocuments
  PRIVATE oflog
)
install(TARGETS somi_run_action DESTINATION bin)

add_subdirectory(t)
