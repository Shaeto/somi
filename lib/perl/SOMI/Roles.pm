package SOMI::Roles;

use strict;
use warnings;

use feature 'isa';

use SOMI::Role;
use SOMI::Scope;

# класс проверки уровня доступа на основе заданного списка ролей
# TODO: бинарный поиск для ускорения

#### Package Methods ####

#### Class Methods ####

sub new {
    my $class = shift;
    my $roles = shift // [];

    my $self = { _roles => [] };

    bless $self, $class;

    $self->assign($roles);

    return $self;
}

# назначить роли
sub assign {
    my $self  = shift;
    my $roles = shift;

    return $self unless defined($roles);

    $roles = [ split( / /, $roles ) ] unless ref($roles) eq 'ARRAY';

    # тут нужно назначать с проверкой что уже есть, что нет и т д но пока делаем просто
    foreach my $role (@$roles) {
        my $r = SOMI::Role->new($role);
        push( @{ $self->{_roles} }, $r ) if defined($r);
    }

    return $self;
}

# проверяет есть ли указанная область полностью в списке назначенных областей интереса
sub has {
    my $self  = shift;
    my $scope = shift;

    return 0 unless defined($scope);

    foreach my $r ( @{ $self->{_roles} } ) {
        return 1 if $r->scope->has($scope);
    }

    return 0;
}

# проверяет есть ли любой уровень доступа к указанной области
sub canAny {
    my $self  = shift;
    my $scope = shift;

    return 0 unless defined($scope);

    foreach my $r ( @{ $self->{_roles} } ) {
        return 1 if $r->scope->contains($scope);
    }

    return 0;
}

# проверяет есть ли указанный уровень доступа
sub allows {
    my $self = shift;
    my $role = shift;

    return 0 unless defined($role);

    my $r = ( $role isa SOMI::Role ) ? $role : SOMI::Role->new($role);

    foreach my $s ( @{ $self->{_roles} } ) {
        return 1 if $s->allows($role);
    }

    return 0;
}

# синоним для allows
sub grants {
    return shift->allows(@_);
}

# проверяет есть ли доступ на чтение до указанной области
# параметр $scope - строка или объект класса SOMI::Scope
sub canRead {
    return shift->allows( SOMI::Role->new( shift, 'read' ) );
}

# проверяет есть ли доступ на запись
# параметр $scope - строка или объект класса SOMI::Scope
sub canWrite {
    return shift->allows( SOMI::Role->new( shift, 'write' ) );
}

# возвращает список назначенных ролей в виде ссылки на массив
sub list {
    my $self = shift;

    return $self->{_roles} // [];
}

sub stringify {
    my $self = shift;

    my $s;

    foreach my $r ( @{ $self->{_roles} } ) {
        $s .= ' ' if length($s);
        $s .= $r->stringify;
    }

    return $s;
}

1;
__END__

=head1 NAME
SOMI::Roles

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
