/*
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 * Copyright (C) 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with this program.  If not, see <https://gnu.org>.
 */

#include <somi/config.h>
#include <somi/ipc.h>
#include <somi/ipcevent.h>
#include <somi/ipcclient.h>

#include <uuid/uuid.h>

#ifdef __cplusplus
extern "C"
{
#endif

#include "EXTERN.h"
#include "perl.h"
#include "XSUB.h"

#include "ppport.h"
#ifdef __cplusplus
}
#endif

MODULE = SOMI::IPC  PACKAGE = SOMI::IPC

# IPC CLIENT
MODULE = SOMI::IPC PACKAGE = SOMI::IPC::Client PREFIX = somi_ipc_cl_

# constructor
SomiIPCClient *
SomiIPCClient::new(name)
std::string name
PREINIT:
    SomiIPCClient *ptr = NULL;
CODE:
    ptr = new SomiIPCClient(name);

    if (!ptr)
    {
        XSRETURN_UNDEF;
    }
    ptr->use_unix_socket(DEIPC_TIMEOUT_CONNECT, IPCADDRESS);
    RETVAL = ptr;
OUTPUT:
    RETVAL

# destructor
void
SomiIPCClient::DESTROY()

bool
SomiIPCClient::connected()
OUTPUT:
    RETVAL

void
SomiIPCClient::disconnect()

bool
SomiIPCClient::connectTCPort(timeout, hostname, port)
unsigned int timeout
std::string hostname
unsigned int port
CODE:
    RETVAL = THIS->connect(timeout * 1000, hostname, port);
OUTPUT:
    RETVAL

bool
SomiIPCClient::connectUnixSock(timeout, sock_file_path)
unsigned int timeout
std::string sock_file_path
CODE:
    RETVAL = THIS->connect(timeout * 1000, sock_file_path);
OUTPUT:
    RETVAL

SomiIPCEvent *
SomiIPCClient::read_event(...)
PREINIT:
    const char *CLASS = "SOMI::IPC::Event";
    SomiIPCEvent *event = NULL;
    unsigned int timeout = 5;
CODE:
    if( items > 1 ) {
      timeout = SvUV(ST(1));
    }

    THIS->get_event(timeout * 1000, event, true);

    if (!event)
    {
	if (!THIS->connected()) {
	    // prevent too fast reconnect
	    sleep(1);
	}
        XSRETURN_UNDEF;
    }
    RETVAL = event;
OUTPUT:
    RETVAL

SV*
SomiIPCClient::read_event_packet(...)
PREINIT:
    unsigned char *packet = NULL;
    size_t packet_size = 0;
    unsigned int timeout = 5;
CODE:
    if( items > 1 ) {
      timeout = SvUV(ST(1));
    }

    if (!THIS->get_event(timeout * 1000, packet, packet_size, true))
    {
	if (!THIS->connected()) {
	    // prevent too fast reconnect
	    sleep(1);
	}
        XSRETURN_UNDEF;
    }
    RETVAL = newSVpvn((const char *) packet, packet_size);
    free(packet);
OUTPUT:
    RETVAL

bool
SomiIPCClient::send_event(event, ...)
SomiIPCEvent *event
PREINIT:
    unsigned int timeout = 5;
CODE:
    if( items > 2 ) {
      timeout = SvUV(ST(2));
    }
    (void) timeout;
    RETVAL = event ? THIS->new_event(timeout * 1000, *event, true) : false;
OUTPUT:
    RETVAL

# IPC EVENT
MODULE = SOMI::IPC PACKAGE = SOMI::IPC::Event PREFIX = somi_ipc_ev_

# constructor
SomiIPCEvent *
SomiIPCEvent::new(...)
PREINIT:
    SomiIPCEvent *ptr = NULL;
CODE:
    ptr = new SomiIPCEvent();
    if (!ptr)
    {
        XSRETURN_UNDEF;
    }
    if (items == 3) {
        // two scalar arguments - uid and name
    	STRLEN uid_len, name_len;
        const char * uid_str = (const char *)SvPV(ST(1), uid_len);
        const char * name_str = (const char *)SvPV(ST(2), name_len);
        if (!uid_str || !name_str) {
            delete ptr;
            croak_xs_usage(cv,  "(uid, name) or (ref to hash)");
            XSRETURN_UNDEF;
        }
        ptr->setUid(std::string(uid_str, uid_len));
        ptr->setName(std::string(name_str, name_len));
    } else if (items == 2) {
        if ( SvOK(ST(1)) && (SvTYPE(ST(1)) == SVt_PV || SvTYPE(ST(1)) == SVt_PVMG)) {
            STRLEN packet_size;
            unsigned char * packet = (unsigned char *) SvPV(ST(1), packet_size);
            if (!packet || !ptr->parsePacket(packet, packet_size)) {
        	delete ptr;
        	XSRETURN_UNDEF;
            }
        } else if ( SvROK(ST(1)) && SvTYPE(SvRV(ST(1))) == SVt_PVHV ) {
            // ref to hash with all required parameters

            // first argument is ref to hash
            HV *params = (HV*) SvRV( ST(1) );
            if (params) {
                std::string name;
                SV **sv = hv_fetch(params, "name", 4, FALSE);
                if (sv && *sv && SvOK(*sv)) {
                    STRLEN value_len;
                    const char * value_str = (const char *)SvPV(*sv, value_len);
                    if (value_str && value_len) {
                        ptr->setName(std::string(value_str, value_len));
                    }
                }

                sv = hv_fetch(params, "uid", 3, FALSE);
                if (sv && *sv && SvOK(*sv)) {
                    STRLEN value_len;
                    const char * value_str = (const char *)SvPV(*sv, value_len);
                    if (value_str && value_len) {
                        ptr->setUid(std::string(value_str, value_len));
                    }
                } else {
                    char str[256];
                    uuid_t u;

                    uuid_generate(u);
                    uuid_unparse(u, str);

                    ptr->setUid(str);
                }

                sv = hv_fetch(params, "body", 4, FALSE);
                if (sv && *sv && SvOK(*sv)) {
                    STRLEN value_len;
                    const char * value_str = (const char *)SvPV(*sv, value_len);
                    if (value_str && value_len) {
                        ptr->setBody(std::string(value_str, value_len));
                    }
                }

                sv = hv_fetch(params, "sender", 6, FALSE);
                if (sv && *sv && SvOK(*sv)) {
                    STRLEN value_len;
                    const char * value_str = (const char *)SvPV(*sv, value_len);
                    if (value_str && value_len) {
                        ptr->setSender(std::string(value_str, value_len));
                    }
                }

                sv = hv_fetch(params, "recipient", 9, FALSE);
                if (sv && *sv && SvOK(*sv)) {
                    STRLEN value_len;
                    const char * value_str = (const char *)SvPV(*sv, value_len);
                    if (value_str && value_len) {
                        ptr->setRecipient(std::string(value_str, value_len));
                    }
                }

                sv = hv_fetch(params, "inreply2uid", 11, FALSE);
                if (sv && *sv && SvOK(*sv)) {
                    STRLEN value_len;
                    const char * value_str = (const char *)SvPV(*sv, value_len);
                    if (value_str && value_len) {
                        ptr->setInReplyToUid(std::string(value_str, value_len));
                    }
                }
            }
        } else {
            delete ptr;
            // croak_xs_usage(cv,  "(uid, name) or (ref to hash)");
            XSRETURN_UNDEF;
        }
    }
    RETVAL = ptr;
OUTPUT:
    RETVAL

# destructor
void
SomiIPCEvent::DESTROY()

static SomiIPCEvent *
SomiIPCEvent::load(path)
std::string path
PREINIT:
    SomiIPCEvent *ptr = NULL;
CODE:
    ptr = new SomiIPCEvent();

    if (!ptr)
    {
        XSRETURN_UNDEF;
    }
    if (!ptr->read(path))
    {
        delete ptr;
        XSRETURN_UNDEF;
    }
    RETVAL = ptr;
OUTPUT:
    RETVAL

bool
SomiIPCEvent::store(path)
std::string path
CODE:
    RETVAL = THIS->store(path);
OUTPUT:
    RETVAL

bool
SomiIPCEvent::read(path)
std::string path
CODE:
    RETVAL = THIS->read(path);
OUTPUT:
    RETVAL

SV *
SomiIPCEvent::packet()
PREINIT:
    std::vector<unsigned char> packet;
CODE:
    if (!THIS->unparsePacket(packet)) {
        XSRETURN_UNDEF;
    }
    RETVAL = newSVpvn((const char *) packet.data(), packet.size());
OUTPUT:
    RETVAL

#define PUSH_REF_SELF(x) XSRETURN(1)

void
SomiIPCEvent::uid(...)
PREINIT:
    std::string value;
PPCODE:
    if( items > 1 ) {
        STRLEN len;
        const char *tmp = SvPV(ST(1), len);
        value.assign(tmp, len);
        THIS->setUid(value);
        PUSH_REF_SELF(ST(0));
    } else {
        value = THIS->getUid();
        mXPUSHs(newSVpv(value.c_str(), value.length()));
    }

void
SomiIPCEvent::name(...)
PREINIT:
    std::string value;
PPCODE:
    if( items > 1 ) {
        STRLEN len;
        const char *tmp = SvPV(ST(1), len);
        value.assign(tmp, len);
        THIS->setName(value);
        PUSH_REF_SELF(ST(0));
    } else {
        value = THIS->getName();
        mXPUSHs(newSVpv(value.c_str(), value.length()));
    }

void
SomiIPCEvent::sender(...)
PREINIT:
    std::string value;
PPCODE:
    if( items > 1 ) {
        STRLEN len;
        const char *tmp = SvPV(ST(1), len);
        value.assign(tmp, len);
        THIS->setSender(value);
        PUSH_REF_SELF(ST(0));
    } else {
        value = THIS->getSender();
        mXPUSHs(newSVpv(value.c_str(), value.length()));
    }

void
SomiIPCEvent::recipient(...)
PREINIT:
    std::string value;
PPCODE:
    if( items > 1 ) {
        STRLEN len;
        const char *tmp = SvPV(ST(1), len);
        value.assign(tmp, len);
        THIS->setRecipient(value);
        PUSH_REF_SELF(ST(0));
    } else {
        value = THIS->getRecipient();
        mXPUSHs(newSVpv(value.c_str(), value.length()));
    }

void
SomiIPCEvent::inreply2uid(...)
PREINIT:
    std::string value;
PPCODE:
    if( items > 1 ) {
        STRLEN len;
        const char *tmp = SvPV(ST(1), len);
        value.assign(tmp, len);
        THIS->setInReplyToUid(value);
        PUSH_REF_SELF(ST(0));
    } else {
        value = THIS->getInReplyToUid();
        mXPUSHs(newSVpv(value.c_str(), value.length()));
    }

void
SomiIPCEvent::timeout(...)
PREINIT:
    unsigned int value;
PPCODE:
    if( items > 1 ) {
        value = SvUV(ST(1));
        THIS->setTimeout(value);
        PUSH_REF_SELF(ST(0));
    } else {
        value = THIS->getTimeout();
        mXPUSHu(value);
    }

void
SomiIPCEvent::body(...)
PREINIT:
    std::string value;
PPCODE:
    if( items > 1 ) {
        STRLEN len;
        const char *tmp = SvPV(ST(1), len);
        value.assign(tmp, len);
        THIS->setBody(value);
        PUSH_REF_SELF(ST(0));
    } else {
        value = THIS->getBody();
        mXPUSHs(newSVpv(value.c_str(), value.length()));
    }

void
SomiIPCEvent::flags(...)
PREINIT:
    std::string value;
PPCODE:
    if( items > 1 ) {
        STRLEN len;
        const char *tmp = SvPV(ST(1), len);
        value.assign(tmp, len);
        THIS->setFlags(value);
        PUSH_REF_SELF(ST(0));
    } else {
        value = THIS->getFlags();
        mXPUSHs(newSVpv(value.c_str(), value.length()));
    }

void
SomiIPCEvent::other(name, ...)
std::string name
PREINIT:
    std::string value;
PPCODE:
    if( items > 2 ) {
        STRLEN len;
        const char *tmp = SvPV(ST(2), len);
        value.assign(tmp, len);
        THIS->addOther(name, value);
        PUSH_REF_SELF(ST(0));
    } else {
        value = THIS->getOther(name);
        mXPUSHs(newSVpv(value.c_str(), value.length()));
    }

std::string
SomiIPCEvent::path(file_name)
std::string file_name
CODE:
    std::string file_path;

    if (!THIS->getFilePath(file_name, file_path))
        XSRETURN_UNDEF;

    RETVAL = file_path;
OUTPUT:
    RETVAL

bool
SomiIPCEvent::unlink()
CODE:
     RETVAL = THIS->remove();
OUTPUT:
     RETVAL
