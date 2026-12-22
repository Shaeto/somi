add_library(somirepresentations
  writer.cpp dicomwriter.cpp dicomfilewriter.cpp imagewriter.cpp jpegwriter.cpp pngwriter.cpp
  jsonwriter.cpp jsonreader.cpp xmlwriter.cpp xmlreader.cpp dcmdumpreader.cpp dicombulkdatawriter.cpp
  dicomdoc.cpp dicombulkdatadoc.cpp dicommetadatadoc.cpp dicomthumbnaildoc.cpp mimes.cpp)

target_include_directories(somirepresentations PUBLIC include)
target_include_directories(somirepresentations PRIVATE ${LIBXML2_INCLUDE_DIR})
target_link_libraries(somirepresentations
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC jsoncpp xmlcpp somiutils somibase
  PUBLIC -ldcmjp2k -ldcmjpls -ldcmjpeg
)
