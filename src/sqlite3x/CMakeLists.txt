include(FindSQLite3)

add_library(sqlite3x sqlite3x_command.cpp sqlite3x_connection.cpp
  sqlite3x_exception.cpp sqlite3x_cursor.cpp sqlite3x_transaction.cpp)

target_include_directories(sqlite3x PUBLIC include ${SQLite3_INCLUDE_DIRS})
target_link_libraries(sqlite3x
  PRIVATE nssomi_options
  PUBLIC ${SQLite3_LIBRARIES}
)
