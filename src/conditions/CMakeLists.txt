antlr_target(ConditionLexer conditionLexer.g4
  LEXER
)

antlr_target(ConditionParser conditionParser.g4
  PARSER
  LISTENER
  DEPENDS_ANTLR ConditionLexer
  COMPILE_FLAGS -lib ${ANTLR_ConditionLexer_OUTPUT_DIR}
)

set_source_files_properties(${ANTLR_ConditionLexer_CXX_OUTPUTS} PROPERTIES
    SKIP_LINTING ON
# опции подавления предупреждений компилятора для сгенерированных ANTLR файлов, специфично для версии antlr 4.9.x
    COMPILE_OPTIONS "-Wno-unused-parameter;-Wno-shadow;-Wno-overloaded-virtual;-Wno-attributes;-Wno-unknown-warning-option;-Wno-useless-cast"
)

set_source_files_properties(${ANTLR_ConditionParser_CXX_OUTPUTS} PROPERTIES
    SKIP_LINTING ON
# опции подавления предупреждений компилятора для сгенерированных ANTLR файлов, специфично для версии antlr 4.9.x
    COMPILE_OPTIONS "-Wno-unused-parameter;-Wno-shadow;-Wno-overloaded-virtual;-Wno-attributes;-Wno-unknown-warning-option;-Wno-useless-cast"
)

add_library(somiconditions context.cpp interpreter.cpp 
  ${ANTLR_ConditionLexer_CXX_OUTPUTS}
  ${ANTLR_ConditionParser_CXX_OUTPUTS}
)

target_include_directories(somiconditions
  PRIVATE ${ANTLR4_INCLUDE_DIRS}
  PRIVATE ${ANTLR_ConditionLexer_OUTPUT_DIR}
  PRIVATE ${ANTLR_ConditionParser_OUTPUT_DIR}
  PUBLIC include
)

target_link_libraries(somiconditions
#  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC somidata somidicom somihl7 somiscripting_core
  PUBLIC ${ANTLR4_LIBS}
)

add_executable(somi_run_cond run.cpp)
target_link_libraries(somi_run_cond
#  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE somibase somiutils somilogger somiscripting_core somiconditions somidocuments
  PRIVATE oflog
)
install(TARGETS somi_run_cond DESTINATION bin)

add_subdirectory(t)
