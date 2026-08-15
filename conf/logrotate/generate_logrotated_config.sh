#!/bin/sh

# this script generates logrotate config for /var/log/somi folder

# 1 - use prerotate script
# 2 - use duplicates to override file config
CONFIG_VERSION=1

# this array contains list of files which we want to exclude from the "system" log rotation
SOMI_LOGS_TO_SKIP="acl \
ae_manager \
data_processor \
dcmnet \
somid \
deid \
destinations \
dicom_access \
dicom_handler \
dicom_monitor \
dicom_mon_manager \
dicom_scp \
dicom_scu \
filters \
hl7_access \
hl7_handler \
hl7net \
hl7_scp \
local_ae \
priors \
proxies \
queue \
routes \
rules \
storages \
studies_recv \
studies_sent \
vna \
webapi \
automan \
lua_.*"

if [ $CONFIG_VERSION -eq 1 ] ; then
  # version with prerotate script

  cat <<EOF > somilog
# version 1

/var/log/somi/*.log {
    rotate 10
    nosharedscripts
prerotate
    if
EOF

  for f in $SOMI_LOGS_TO_SKIP; do
    echo "        [[ ! \$1 =~ \/$f(\\.log|-[0-9]+-[0-9]+\\.log)\$ ]] &&" >> somilog
  done

  cat <<EOF >> somilog
        true ;
    then
        # return success to allow file rotation
        exit 0
    else
        # return false to skip this file rotation
        exit 1
    fi
endscript
    compress
    copytruncate
    missingok
    dateformat -%Y%m%d%H%M%S
    size 110M
}
EOF

else
  # version with config override

  cat <<EOF > somilog
# version 2

# enable in logrotate 3.21+
# ignoreduplicates

# base configuration for any log file file in /var/log/somi
/var/log/somi/*.log {
    rotate 10
    compress
    copytruncate
    missingok
    dateformat -%Y%m%d%H%M%S
    size 110M
}
EOF

  for f in $SOMI_LOGS_TO_SKIP; do
    echo "" >> somilog
    echo "# exclude $f.log from the system configuration" >> somilog
    echo "/var/log/somi/$f.log {" >> somilog

    cat <<EOF >> somilog
    weekly
    copytruncate
    rotate 0
    nocompress
    nocreate
    missingok
    minsize 1000G
}
EOF
  done
fi
