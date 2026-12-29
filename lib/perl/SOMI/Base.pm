package SOMI::Base;

use strict;
use warnings;

use SOMI::Log;

# базовый класс, предоставляет доступ до механизма логирования и пр

#### Class Methods ####

sub new {
    my $class  = shift;
    my $params = $_[0] // {};

    my $log;

    $log = $params->{log} if exists( $params->{log} );

    my $self = {
        _base_ext_log   => defined($log) ? 1 : 0,
        _base_log       => $log,
        _base_log_path  => $params->{logpath},
        _base_log_level => $params->{loglevel},
        _base_log_event => $params->{logevent}
    };

    $self->{_test_env} = 1 if $params->{test_env};

    bless $self, ref $class || $class;
    return $self;
}

# проверка был ли экземпляр механизма логирования
# предоставлен через параметры конструктора
sub is_ext_log {
    return shift->{_base_ext_log};
}

# получить или установить рабочий экземпляр класса логирования
sub log {
    my $self   = shift;
    my $logger = shift;

    if ( defined($logger) ) {
        $self->{_base_log} = $logger;
        return $self;
    }

    if ( !defined( $self->{_base_log} ) ) {
        my @params;

        push @params, ( path => $self->{_base_log_path} ) if exists( $self->{_base_log_path} );
        if ( exists( $self->{_base_log_level} ) && length( $self->{_base_log_level} ) ) {
            push @params, ( level => $self->{_base_log_level} );
        }
        else {
            push @params, ( level => 'warn' );
        }
        push @params, ( event => $self->{_base_log_event} ) if exists( $self->{_base_log_event} );

        $self->{_base_log} = SOMI::Log->new(@params);
    }

    return $self->{_base_log};
}

# метод наследования бызовых параметров
# необходим для создания копии одного Base класса другим
# параметр $add_params позволяет передать внешний хэш элементы которого будут включены в результат
sub inherit_params {
    my $self       = shift;
    my $add_params = shift;

    my $params = {};

    if ( $self->is_ext_log ) {

        # если изначально класс логирования был предоставлен снаружи то испольдуем его
        $params->{log} = $self->log;
    }
    elsif ( defined( $self->{_base_log} ) ) {

        # если класс логирования уже инициализировано - испольуем его
        $params->{log} = $self->{_base_log};
    }
    else {
        $params->{logpath}  = $self->{_base_log_path}  if defined( $self->{_base_log_path} );
        $params->{loglevel} = $self->{_base_log_level} if defined( $self->{_base_log_level} );
        $params->{logevent} = $self->{_base_log_event} if defined( $self->{_base_log_event} );
    }

    if ( defined($add_params) ) {
        while ( my ( $key, $value ) = each(%$add_params) ) {
            $params->{$key} = $value;
        }
    }

    return $params;
}

# оставляет на стеке результат исполнения, либо
# пару (результат, сообщение)  зависимости от параметра $wa
# пример: return $self->(undef, 'failed', wantarray);
sub condition {
    my $self = shift;
    my $res  = shift;
    my $msg  = shift;
    my $wa   = shift // 1;

    if ( defined($res) ) {
        return ( $res, $msg ) if $wa;
        return $res;
    }

    $self->last_error($msg);

    return ( $res, $msg ) if $wa;

    return $res;
}

# получить или установить текстовое сообщение о последней зафиксированной проблеме
sub last_error {
    my $self = shift;
    my $msg  = shift;

    return ( $self->{_base_last_error} // '' ) unless defined($msg);

    $self->{_base_last_error} = $msg;

    return $self;
}

# получить или установить признак работы в тестовой среде
sub test_env {
    my $self  = shift;
    my $value = shift;

    return exists( $self->{_test_env} ) && $self->{_test_env} unless defined($value);

    $self->{_test_env} = $value;
    return $self;
}

1;
__END__

=head1 NAME
SOMI::Base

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
