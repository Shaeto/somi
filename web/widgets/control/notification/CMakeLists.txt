install(
  FILES widget.yaml widget.pm template.mt
  DESTINATION ${SOMI_DATADIR}/web/widgets/page/notification
  PERMISSIONS OWNER_WRITE OWNER_READ GROUP_READ WORLD_READ
)

install(
  DIRECTORY assets
  DESTINATION ${SOMI_DATADIR}/web/widgets/page/notification
  FILE_PERMISSIONS OWNER_WRITE OWNER_READ GROUP_READ WORLD_READ
  FILES_MATCHING
  PATTERN "*.css"
  PATTERN "*.js"
  PATTERN "*.json"
  PATTERN ".htaccess"
  PATTERN "t" EXCLUDE
  REGEX "\/t\/" EXCLUDE
)
