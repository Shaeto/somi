gettext_process_po_files(ru ALL PO_FILES somi.po)

install(FILES ${CMAKE_CURRENT_BINARY_DIR}/somi.gmo
  DESTINATION ${SOMI_LOCALEDIR}/ru/LC_MESSAGES/
  RENAME ${CMAKE_PROJECT_NAME}.mo
)
