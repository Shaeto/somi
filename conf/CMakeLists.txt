install(
  FILES
    logfactory.yml
    database.xml
    loglevels.xml
    logger.cfg
    tagMetaTable.xml
  DESTINATION "${SOMI_LOCALSTATEDIR}/conf"
  PERMISSIONS OWNER_WRITE OWNER_READ GROUP_READ WORLD_READ
)
