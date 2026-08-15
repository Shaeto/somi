add_subdirectory(notification)

install(
  FILES widget.yaml widget.pm
    checkbox.mt
    certificates.mt
    cipher_suites.mt
    form_submit.mt
    form_view.mt
    input.mt
    select_input.mt 
    select.mt
    roles.mt
    accounts.mt
    client_secret.mt
    dicom_syntaxes.mt form_input_dicom_syntaxes.mt
    dicom_remote_address.mt
    dicom_remote_address_selector.mt
    dicom_remote_addresses_selector.mt
    dicom_remote_address_condition.mt
    dicom_local_address.mt
    dicom_local_address_selector.mt
    dicom_local_address_condition.mt
    hl7_remote_address.mt
    hl7_remote_address_selector.mt
    hl7_remote_addresses_selector.mt
    hl7_remote_address_condition.mt
    hl7_local_address.mt
    hl7_local_address_selector.mt
    hl7_local_address_condition.mt
    any_local_address_condition.mt
    any_remote_address_condition.mt
    any_target_address_condition.mt
    tags.mt
    conditions.mt
    actions.mt
    certificate_uri.mt
    cryptokey_uri.mt
  DESTINATION ${SOMI_DATADIR}/web/widgets/control
  PERMISSIONS OWNER_WRITE OWNER_READ GROUP_READ WORLD_READ
)

install(
  DIRECTORY assets
  DESTINATION ${SOMI_DATADIR}/web/widgets/control
  FILE_PERMISSIONS OWNER_WRITE OWNER_READ GROUP_READ WORLD_READ
  FILES_MATCHING
  PATTERN "*.css"
  PATTERN "*.js"
  PATTERN "*.mjs"
  PATTERN "*.json"
  PATTERN ".htaccess"
  PATTERN "t" EXCLUDE
  REGEX "\/t\/" EXCLUDE
)
