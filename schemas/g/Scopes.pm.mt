% my ($schema) = @_;
% use POSIX qw(strftime);
package SOMI::Scopes;

# Этот файл был сгенерирован [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>] из шаблона schemas/g/Scopes.pm.mt
# и схемы schemas/scopes.yaml
# рекомендуется вносить изменения через редактирование исходных данных

use strict;
use warnings;

# контекст задается автоматически как признак необходимости смены пароля пользователем
use constant APP_CHANGE_PASSWORD  => 'somi:app:change_password';

# список имен контекстов применяемых для проверки ролей
<%
  foreach my $scope (sort { $a cmp $b } keys %$schema) {
    next if $scope =~ /^\./;

    my $def = $schema->{ $scope };
    my $name = $def->{ name } // '';

    if (defined($name)) {
%>use constant <%= $name %> => '<%= $scope %>';
<%
    }
  }
%>

1;
