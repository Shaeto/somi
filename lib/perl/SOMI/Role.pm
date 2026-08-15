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
