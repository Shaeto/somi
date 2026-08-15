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
use constant QIDO_HOST    => $SOMI::SysConst::ROOT . '/var/run/' . SOMI::SysConst::VENDOR_PATH . '/qido.sock';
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

use constant WEBAPI_BASE_URL => 'http+unix://%2Frun%2F' . SOMI::SysConst::VENDOR_PATH . '%2Fwebapi.sock';

use constant WEBAPI_OAUTH_TOKEN_URI => '/auth/token';
use constant WEBAPI_OAUTH_TOKEN_URL => 'http+unix://%2Frun%2F' . SOMI::SysConst::VENDOR_PATH . '%2Fwebapi.sock' . WEBAPI_OAUTH_TOKEN_URI;

use constant WEBAPI_OPENID_USERINFO_URI => '/auth/userinfo';
use constant WEBAPI_OPENID_USERINFO_URL => 'http+unix://%2Frun%2F' . SOMI::SysConst::VENDOR_PATH . '%2Fwebapi.sock' . WEBAPI_OPENID_USERINFO_URI;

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

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://apache.org

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
 limitations under the License.

=cut
