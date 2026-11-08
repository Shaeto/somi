package SOMI::Scopes;

# Этот файл был сгенерирован [08-11-2026 17:21:48] из шаблона schemas/g/Scopes.pm.mt
# и схемы schemas/scopes.yaml
# рекомендуется вносить изменения через редактирование исходных данных

use strict;
use warnings;

# контекст задается автоматически как признак необходимости смены пароля пользователем
use constant APP_CHANGE_PASSWORD  => 'somi:app:change_password';

# список имен контекстов применяемых для проверки ролей
use constant SOMI => 'somi';
use constant AUTH_TOKENS => 'somi:auth:token';
use constant AUTOMATION => 'somi:automation';
use constant AUTOMATION_EVENT => 'somi:automation:event';
use constant AUTOMATION_PROCESS => 'somi:automation:process';
use constant DICOM => 'somi:dicom';
use constant DICOM_ACL => 'somi:dicom:acl';
use constant DICOM_LOCALS => 'somi:dicom:local';
use constant DICOM_PRIORS => 'somi:dicom:priors';
use constant DICOM_PROXY => 'somi:dicom:proxy';
use constant DICOM_REMOTES => 'somi:dicom:remote';
use constant DICOM_ROUTING => 'somi:dicom:routing';
use constant HL7 => 'somi:hl7';
use constant HL7_ACL => 'somi:hl7:acl';
use constant HL7_LOCALS => 'somi:hl7:local';
use constant HL7_REMOTES => 'somi:hl7:remote';
use constant HL7_ROUTING => 'somi:hl7:routing';
use constant IDENTITIES => 'somi:identity';
use constant CERTIFICATES => 'somi:identity:certificate';
use constant CLIENTS => 'somi:identity:client';
use constant CRYPTOKEYS => 'somi:identity:cryptokey';
use constant GROUPS => 'somi:identity:group';
use constant USERS => 'somi:identity:user';
use constant INFO => 'somi:info';
use constant LOG => 'somi:log';
use constant LOG_VERBOSITY => 'somi:log:verbosity';
use constant METRIC => 'somi:metric';
use constant STAT => 'somi:stat';
use constant STORAGES => 'somi:storage';
use constant STORAGE_CONFIG => 'somi:storage:config';
use constant HL7LIST => 'somi:storage:hl7';
use constant WORKLIST => 'somi:storage:order';
use constant STUDYLIST => 'somi:storage:study';
use constant WORKER_CONFIG => 'somi:worker';


1;
__END__

=head1 NAME
SOMI::Scopes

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
