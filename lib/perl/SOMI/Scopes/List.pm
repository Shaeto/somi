package SOMI::Scopes::List;

# Этот файл был сгенерирован [08-11-2026 17:21:48] из шаблона schemas/g/ScopesList.pm.mt
# и схемы schemas/scopes.yaml
# рекомендуется вносить изменения через редактирование исходных данных

use strict;
use warnings;

use SOMI::Scopes;

# список свойств контекстов доступа

our $List = {

  SOMI::Scopes::SOMI => {
      name => 'SOMI',
      group => 'Global',
      description => 'Provides access to all functions'
  },
  SOMI::Scopes::AUTH_TOKENS => {
      name => 'AUTH_TOKENS',
      group => 'Identity and Access',
      description => 'Access Tokens'
  },
  SOMI::Scopes::AUTOMATION => {
      name => 'AUTOMATION',
      group => 'Automation',
      description => 'Everything related to automation configuration'
  },
  SOMI::Scopes::AUTOMATION_EVENT => {
      name => 'AUTOMATION_EVENT',
      group => 'Automation',
      description => 'Automation Events'
  },
  SOMI::Scopes::AUTOMATION_PROCESS => {
      name => 'AUTOMATION_PROCESS',
      group => 'Automation',
      description => 'Automation Processes'
  },
  SOMI::Scopes::DICOM => {
      name => 'DICOM',
      group => 'DICOM',
      description => 'Everything related to DICOM configuration'
  },
  SOMI::Scopes::DICOM_ACL => {
      name => 'DICOM_ACL',
      group => 'DICOM',
      description => 'DICOM Access Control List'
  },
  SOMI::Scopes::DICOM_LOCALS => {
      name => 'DICOM_LOCALS',
      group => 'DICOM',
      description => 'DICOM Services'
  },
  SOMI::Scopes::DICOM_PRIORS => {
      name => 'DICOM_PRIORS',
      group => 'DICOM',
      description => 'DICOM Priors Rules'
  },
  SOMI::Scopes::DICOM_PROXY => {
      name => 'DICOM_PROXY',
      group => 'DICOM',
      description => 'DICOM Proxying Rules'
  },
  SOMI::Scopes::DICOM_REMOTES => {
      name => 'DICOM_REMOTES',
      group => 'DICOM',
      description => 'DICOM Remote Devices'
  },
  SOMI::Scopes::DICOM_ROUTING => {
      name => 'DICOM_ROUTING',
      group => 'DICOM',
      description => 'DICOM Routing Rules'
  },
  SOMI::Scopes::HL7 => {
      name => 'HL7',
      group => 'HL7',
      description => 'Everything related to HL7 configuration'
  },
  SOMI::Scopes::HL7_ACL => {
      name => 'HL7_ACL',
      group => 'HL7',
      description => 'HL7 Access Control List'
  },
  SOMI::Scopes::HL7_LOCALS => {
      name => 'HL7_LOCALS',
      group => 'HL7',
      description => 'HL7 Services'
  },
  SOMI::Scopes::HL7_REMOTES => {
      name => 'HL7_REMOTES',
      group => 'HL7',
      description => 'HL7 Remote Devices'
  },
  SOMI::Scopes::HL7_ROUTING => {
      name => 'HL7_ROUTING',
      group => 'HL7',
      description => 'HL7 Routing Rules'
  },
  SOMI::Scopes::IDENTITIES => {
      name => 'IDENTITIES',
      group => 'Identity and Access',
      description => 'Everything related to Identities'
  },
  SOMI::Scopes::CERTIFICATES => {
      name => 'CERTIFICATES',
      group => 'Identity and Access',
      description => 'SSL/TLS certificates'
  },
  SOMI::Scopes::CLIENTS => {
      name => 'CLIENTS',
      group => 'Identity and Access',
      description => 'Client accounts'
  },
  SOMI::Scopes::CRYPTOKEYS => {
      name => 'CRYPTOKEYS',
      group => 'Identity and Access',
      description => 'Cryptographic keys'
  },
  SOMI::Scopes::GROUPS => {
      name => 'GROUPS',
      group => 'Identity and Access',
      description => 'Group permissions'
  },
  SOMI::Scopes::USERS => {
      name => 'USERS',
      group => 'Identity and Access',
      description => 'User accounts'
  },
  SOMI::Scopes::INFO => {
      name => 'INFO',
      group => 'Product',
      description => 'Product information'
  },
  SOMI::Scopes::LOG => {
      name => 'LOG',
      group => 'Logs',
      description => 'Logs'
  },
  SOMI::Scopes::LOG_VERBOSITY => {
      name => 'LOG_VERBOSITY',
      group => 'Logs',
      description => 'Manage logs verbosity'
  },
  SOMI::Scopes::METRIC => {
      name => 'METRIC',
      group => 'Metrics',
      description => 'Metric time series'
  },
  SOMI::Scopes::STAT => {
      name => 'STAT',
      group => 'Statistics',
      description => 'Network and storages statistics'
  },
  SOMI::Scopes::STORAGES => {
      name => 'STORAGES',
      group => 'Storage',
      description => 'Storage data and configuration'
  },
  SOMI::Scopes::STORAGE_CONFIG => {
      name => 'STORAGE_CONFIG',
      group => 'Storage',
      description => 'Storage configuration'
  },
  SOMI::Scopes::HL7LIST => {
      name => 'HL7LIST',
      group => 'Storage',
      description => 'HL7 messages'
  },
  SOMI::Scopes::WORKLIST => {
      name => 'WORKLIST',
      group => 'Storage',
      description => 'Worklist'
  },
  SOMI::Scopes::STUDYLIST => {
      name => 'STUDYLIST',
      group => 'Storage',
      description => 'DICOM studies'
  },
  SOMI::Scopes::WORKER_CONFIG => {
      name => 'WORKER_CONFIG',
      group => 'Workers',
      description => 'Alerts, Reporters, Stastics etc workers'
  }
};

# рекомендованная структура отображения списка областей
our $View = [

  ['Global', SOMI::Scopes::SOMI],
  ['Statistics', SOMI::Scopes::STAT],
  ['Metrics', SOMI::Scopes::METRIC],
  ['Product', SOMI::Scopes::INFO],
  ['Storage', SOMI::Scopes::STORAGES, SOMI::Scopes::STORAGE_CONFIG, SOMI::Scopes::HL7LIST, SOMI::Scopes::WORKLIST, SOMI::Scopes::STUDYLIST],
  ['Automation', SOMI::Scopes::AUTOMATION, SOMI::Scopes::AUTOMATION_EVENT, SOMI::Scopes::AUTOMATION_PROCESS],
  ['DICOM', SOMI::Scopes::DICOM, SOMI::Scopes::DICOM_ACL, SOMI::Scopes::DICOM_LOCALS, SOMI::Scopes::DICOM_PRIORS, SOMI::Scopes::DICOM_PROXY, SOMI::Scopes::DICOM_REMOTES, SOMI::Scopes::DICOM_ROUTING],
  ['HL7', SOMI::Scopes::HL7, SOMI::Scopes::HL7_ACL, SOMI::Scopes::HL7_LOCALS, SOMI::Scopes::HL7_REMOTES, SOMI::Scopes::HL7_ROUTING],
  ['Identity and Access', SOMI::Scopes::AUTH_TOKENS, SOMI::Scopes::IDENTITIES, SOMI::Scopes::CERTIFICATES, SOMI::Scopes::CLIENTS, SOMI::Scopes::CRYPTOKEYS, SOMI::Scopes::GROUPS, SOMI::Scopes::USERS],
  ['Logs', SOMI::Scopes::LOG, SOMI::Scopes::LOG_VERBOSITY],
  ['Workers', SOMI::Scopes::WORKER_CONFIG]
];

1;
__END__

=head1 NAME
SOMI::Scopes::List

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
