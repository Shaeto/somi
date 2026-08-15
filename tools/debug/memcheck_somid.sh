#!/bin/sh

SCRIPT=$(readlink -f $0)
SCRIPTPATH=`dirname $SCRIPT`
APPPATH="$SCRIPTPATH/../../build/src/somid"

sudo systemctl stop somid
sudo valgrind --tool=memcheck --malloc-fill=CC --leak-check=full --show-leak-kinds=all --log-file=memcheck_somid.output $APPPATH -p /var/run/somi/somid.pid -u somi --debug --no-backtrace
