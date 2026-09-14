package SOMI::Role;

use strict;
use warnings;

use SOMI::Scope;

use feature 'isa';

# класс работы с ролью
# role это scope.permission

#### Package Methods ####

#### Class Methods ####

sub new {
    my $class = shift;
    my $path  = shift;
    my $perm  = shift;    # optional

    return undef unless defined($path);

    my ( $scope, $permission );

    # возможно стоит делать полное клонирование данных
    # но пока вопрос остро не стоит

    if ( $path isa SOMI::Scope ) {
        $scope = $path;
    } elsif ( $path isa SOMI::Role ) {
        $scope = $path->scope;
        $permission = $path->permission;
    }
    else {
        my @a = split( /\./, $path );
        $scope = SOMI::Scope->new( $a[0] );

        $permission = $a[1] if ( scalar(@a) == 2 && length( $a[1] ) );
    }

    $permission = $perm if defined($perm) && length($perm);

    return undef unless defined($scope);

    my $self = { _scope => $scope, _permission => $permission };

    bless $self, $class;
    return $self;
}

sub scope {
    my $self = shift;

    return $self->{_scope};
}

sub permission {
    my $self = shift;

    return $self->{_permission} // '';
}

# проверяет разрешает ли данная роль проверяемую
sub allows {
    my $self = shift;
    my $role = shift;    # SOMI::Role

    $role = SOMI::Role->new( $role ) unless $role isa SOMI::Role;
    return undef unless defined($role);

    return 0 unless $self->scope->contains( $role->scope );

    my $permission = $role->permission;

    my $p = $self->permission;

    if ( $permission eq 'read' ) {
        return $p eq 'read' || $p eq 'write';
    }

    if ( $permission eq 'write' ) {
        return $p eq 'write';
    }

    return 0;
}

sub stringify {
    my $self = shift;

    return $self->scope->stringify . '.' . $self->permission if defined($self->{_permission});

    return $self->scope->stringify;
}

1;
__END__

=head1 NAME
SOMI::Role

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
