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
)

set_source_files_properties(${ANTLR_ConditionParser_CXX_OUTPUTS} PROPERTIES
    SKIP_LINTING ON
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
  PUBLIC somidata somidicom somihl7 somiscripting_core
  PUBLIC ${ANTLR4_LIBS}
)

add_executable(somi_run_cond run.cpp)
target_link_libraries(somi_run_cond
  PRIVATE somibase somiutils somilogger somiscripting_core somiconditions somidocuments
  PRIVATE oflog
)
install(TARGETS somi_run_cond DESTINATION bin)

add_subdirectory(t)
