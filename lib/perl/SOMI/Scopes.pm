package SOMI::Scopes;

# Этот файл был сгенерирован [24-09-2025 22:39:03] из шаблона schemas/g/Scopes.pm.mt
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
