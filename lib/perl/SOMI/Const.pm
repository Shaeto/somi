package SOMI::Const;

use strict;
use warnings;

use SOMI::SysConst;

use constant VAR_PATH         => $SOMI::SysConst::ROOT . '/var/' . SOMI::SysConst::VENDOR_PATH;
use constant SHARE_PATH       => $SOMI::SysConst::ROOT . '/usr/share/' . SOMI::SysConst::VENDOR_PATH;
use constant DOC_PATH         => SHARE_PATH . '/doc';
use constant DICOM_DICT_PATH  => $SOMI::SysConst::ROOT . '/usr/share/dcmtk';
use constant VAR_LIB_PATH     => $SOMI::SysConst::ROOT . '/var/lib/' . SOMI::SysConst::VENDOR_PATH;
use constant CONF_PATH        => VAR_LIB_PATH . '/conf';
use constant STORAGES_PATH    => VAR_PATH . '/storages';
use constant EVENTS_PATH      => VAR_PATH . '/events';
use constant UG_ACCESS_PATH   => VAR_LIB_PATH . '/access';
use constant GROUPS_PATH      => UG_ACCESS_PATH . '/groups';
use constant USERS_PATH       => UG_ACCESS_PATH . '/users';
use constant STAT_PATH        => VAR_PATH . '/stat';
use constant PATCH_PATH       => SHARE_PATH . '/patches';
use constant PATCH_STATE_PATH => VAR_LIB_PATH . '/patches/state';
use constant STASH_PATH       => VAR_LIB_PATH . '/stash';
use constant TABLE_PATH       => VAR_LIB_PATH . '/tables';
use constant SCRIPT_PATH      => VAR_LIB_PATH . '/scripts';
use constant PKI_CERT_PATH    => VAR_LIB_PATH . '/pki/tls/certs';
use constant PKI_PKEY_PATH    => VAR_LIB_PATH . '/pki/tls/private';
use constant TMP_PATH         => $SOMI::SysConst::ROOT . '/var/run/' . SOMI::SysConst::VENDOR_PATH;
use constant SOCK_PATH        => $SOMI::SysConst::ROOT . '/var/run/' . SOMI::SysConst::VENDOR_PATH . '-sock';
use constant LOG_PATH         => $SOMI::SysConst::ROOT . '/var/log/' . SOMI::SysConst::VENDOR_PATH;
use constant DEID_PATH        => VAR_LIB_PATH . '/deid/profiles';
use constant SESSION_PATH     => TMP_PATH . '/session';

use constant DOCUMENTS_PATH           => VAR_LIB_PATH . '/documents';
use constant WORKFLOW_ALGORITHMS_PATH => VAR_LIB_PATH . '/workflow/algorithms';

use constant WORKFLOW_BLOCKS_PATH => SHARE_PATH . '/workflow/blocks';

use constant TEMPLATES_PATH => VAR_LIB_PATH . '/conf/templates';

use constant WEB_PATH        => SHARE_PATH . '/web';
use constant HL7MODULES_PATH => WEB_PATH . '/hl7modules';
use constant WIDGETS_PATH    => WEB_PATH . '/widgets';

use constant LOG_CONFIG => CONF_PATH . '/logger.cfg';

use constant QIDO_PORT    => 28;
use constant QIDO_HOST    => SOCK_PATH . '/qido.sock';
use constant QIDO_AETITLE => 'QIDO';

use constant AUDITD_LOG_FILE      => LOG_PATH . '/auditd.log';
use constant WORKERS_LOG_FILE     => LOG_PATH . '/workers.log';
use constant METRICS_LOG_FILE     => LOG_PATH . '/metrics.log';
use constant CLI_LOG_FILE         => LOG_PATH . '/cli.log';
use constant ADMIND_LOG_FILE      => LOG_PATH . '/admind.log';
use constant AUDIT_LOG_FILE       => LOG_PATH . '/audit.log';
use constant QR_LOG_FILE          => LOG_PATH . '/qr.log';
use constant ADMINUI_LOG_FILE     => LOG_PATH . '/adminui.log';

use constant IPCADDRESS => $SOMI::SysConst::ROOT . '/var/run/' . SOMI::SysConst::VENDOR_PATH . '/ipcman';

use constant WEBAPI_BASE_URL => 'http+unix://%2Frun%2F' . SOMI::SysConst::VENDOR_PATH . '-sock%2Fwebapi.sock';

use constant WEBAPI_OAUTH_TOKEN_URI => '/auth/token';
use constant WEBAPI_OAUTH_TOKEN_URL => 'http+unix://%2Frun%2F' . SOMI::SysConst::VENDOR_PATH . '-sock%2Fwebapi.sock' . WEBAPI_OAUTH_TOKEN_URI;

use constant WEBAPI_OPENID_USERINFO_URI => '/auth/userinfo';
use constant WEBAPI_OPENID_USERINFO_URL => 'http+unix://%2Frun%2F' . SOMI::SysConst::VENDOR_PATH . '-sock%2Fwebapi.sock' . WEBAPI_OPENID_USERINFO_URI;

use constant WEBUI_BASE_URL => 'http+unix://%2Frun%2F' . SOMI::SysConst::VENDOR_PATH . '-sock%2Fsomiui.sock';
use constant WEBUI_PID_FILE => TMP_PATH . '/somiui.pid';
use constant WEBUI_PLUGIN_PATH => SHARE_PATH . '/lib/perl/SOMI/Web/Plugin';

use constant TAGS_CONF_FILE => CONF_PATH . '/tagMetaTable.xml';

use constant ADMIN_ACCESS_TOKEN_FILE => VAR_LIB_PATH . '/access_token';

1;
__END__

=head1 NAME
SOMI::Const

=head1 AUTHOR
Evgeny Sabelskiy E<lt>evgeny.sabelskiy@yandex.ruE<gt>

=head1 COPYRIGHT AND LICENSE

Copyright 2026 Evgeny Sabelskiy.

SPDX-License-Identifier: AGPL-3.0-or-later

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU Affero General Public License as
published by the Free Software Foundation, either version 3 of the
License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
GNU Affero General Public License for more details.

You should have received a copy of the GNU Affero General Public License
along with this program. If not, see L<https://gnu.org>.

=cut
