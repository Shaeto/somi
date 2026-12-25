#!/bin/sh

SCRIPT=$(readlink -f $0)
SCRIPTPATH=`dirname $SCRIPT`
APPPATH="$SCRIPTPATH/../../build-debug/src/somid"

sudo systemctl stop somid

gdb --args $APPPATH -p /var/run/somi/somid.pid -u somi --debug --no-backtrace
