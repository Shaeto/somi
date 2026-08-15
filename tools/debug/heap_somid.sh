#!/bin/sh

SCRIPT=$(readlink -f $0)
SCRIPTPATH=`dirname $SCRIPT`
APPPATH="$SCRIPTPATH/../../build/src/somid"

sudo systemctl stop somid
sudo valgrind --tool=massif --log-file=heap_somid.output $APPPATH -p /var/run/somi/somid.pid -u somi --debug --no-backtrace
