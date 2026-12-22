antlr_target(StringTemplateLexerAndParser StringTemplate.g4 COMPILE_FLAGS -listener)

add_library(somistringtemplate string_template.cpp StringTemplateInterpreter.cpp ${ANTLR_StringTemplateLexerAndParser_CXX_OUTPUTS})

target_include_directories(somistringtemplate
  PRIVATE ${ANTLR4_INCLUDE_DIRS}
  PRIVATE ${ANTLR_StringTemplateLexerAndParser_OUTPUT_DIR}
  PUBLIC include
)

set_source_files_properties(${ANTLR_StringTemplateLexerAndParser_CXX_OUTPUTS} PROPERTIES
    SKIP_LINTING TRUE
)

target_link_libraries(somistringtemplate
#  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC somiutils somibase
  PUBLIC ${ANTLR4_LIBS}
)
