add_library(somii2d i2dmagick.cpp i2dplbto.cpp i2dhlxs.cpp hlsxfile.cpp)

target_include_directories(somii2d PUBLIC include)
# target_include_directories(somii2d PUBLIC ${ImageMagick_Magick++_INCLUDE_DIRS} ${ImageMagick_MagickCore_INCLUDE_DIRS})

target_link_libraries(somii2d
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC xmlcpp somiutils
  PUBLIC ImageMagick::Magick++ ImageMagick::MagickCore
  PUBLIC -lofstd -loflog -ldcmdata -li2d -ldcmxml
)

target_compile_definitions(somii2d PRIVATE 
    IMAGEMAGICK_MAJOR_VERSION=${IMAGEMAGICK_MAJOR_VERSION}
)

add_executable(img2dcmi img2dcm.cpp)
target_link_libraries(img2dcmi somii2d)

install(TARGETS img2dcmi DESTINATION bin)
