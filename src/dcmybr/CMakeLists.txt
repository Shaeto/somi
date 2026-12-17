add_library(somidcmybr dcmToYBRImage.cpp)

target_include_directories(somidcmybr
  PUBLIC include
)

target_link_libraries(somidcmybr
  PRIVATE nssomi_warnings
)
