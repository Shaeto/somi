#!/bin/sh

SCRIPT=$(readlink -f $0)
SCRIPTPATH=`dirname $SCRIPT`
APPPATH="$SCRIPTPATH/../../build-asan/src/somid"

sudo systemctl stop somid

$APPPATH -p /var/run/somi/somid.pid -u somi --debug --no-backtrace
