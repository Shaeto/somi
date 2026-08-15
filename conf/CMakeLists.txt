install(
  FILES database.xml backup.xml loglevels.xml
        logger.cfg dicomEditorFields.xml
        tagMetaTable.xml logfactory.yml
  DESTINATION "${SOMI_LOCALSTATEDIR}/conf"
  PERMISSIONS OWNER_WRITE OWNER_READ GROUP_READ WORLD_READ
)

install(
  FILES hl7templates/ADT0 hl7templates/ADT1 hl7templates/ADT2 hl7templates/ORM0
        hl7templates/ORM1 hl7templates/ORM2 hl7templates/ORU
  DESTINATION "${SOMI_LOCALSTATEDIR}/conf/hl7templates"
  PERMISSIONS OWNER_WRITE OWNER_READ GROUP_READ WORLD_READ
)

install(
  FILES templates/1.dat templates/2.dat templates/3.dat templates/4.dat templates/5.dat templates/6.dat templates/7.dat templates/8.dat
  DESTINATION "${SOMI_LOCALSTATEDIR}/conf/templates"
  PERMISSIONS OWNER_WRITE OWNER_READ GROUP_READ WORLD_READ
)
