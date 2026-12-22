add_library(somicrypto
  error.cpp
  hashes.cpp
  digest.cpp
  hmac.cpp
  pbkdf2hmacstr.cpp
  x509.cpp
  evp.cpp
  random.cpp
)

set_source_files_properties(digest.cpp
  PROPERTIES
  COMPILE_DEFINITIONS "XXH_INLINE_ALL;$<IF:$<CONFIG:Debug>,XXH_DEBUGLEVEL=1,>"
)

target_include_directories(somicrypto
  PUBLIC include
  PRIVATE ${OPENSSL_INCLUDE_DIR}
)

target_link_libraries(somicrypto
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC somiutils
  PUBLIC ${OPENSSL_LIBRARIES}
)

add_subdirectory(t)
