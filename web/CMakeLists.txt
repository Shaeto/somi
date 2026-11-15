add_subdirectory(app)
add_subdirectory(widgets)

install(
  FILES login.cgi index.cgi logout.cgi widget.cgi call.cgi
  DESTINATION ${SOMI_DATADIR}/web
  PERMISSIONS OWNER_EXECUTE OWNER_WRITE OWNER_READ GROUP_EXECUTE GROUP_READ WORLD_EXECUTE WORLD_READ
)

install(
  DIRECTORY assets
  DESTINATION ${SOMI_DATADIR}/web
  FILE_PERMISSIONS OWNER_WRITE OWNER_READ GROUP_READ WORLD_READ
  FILES_MATCHING
  PATTERN "*.css"
  PATTERN "*.woff"
  PATTERN "*.woff2"
  PATTERN "*.js"
  PATTERN "*.mjs"
  PATTERN "*.json"
  PATTERN "*.svg"
  PATTERN "*.png"
  PATTERN ".htaccess"
  PATTERN "t" EXCLUDE
  REGEX "\/t\/" EXCLUDE
)

install(DIRECTORY DESTINATION ${SOMI_DATADIR}/web/public)
