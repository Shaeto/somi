add_library(jsoncpp json_reader.cpp json_value.cpp json_writer.cpp)
target_include_directories(jsoncpp PUBLIC include)
target_link_libraries(jsoncpp
#  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
)
