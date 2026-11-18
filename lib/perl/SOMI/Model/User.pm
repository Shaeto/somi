package SOMI::Model::User;

use strict;
use warnings;

use Scalar::Util qw(blessed);

use SOMI::Const;
use SOMI::Scopes;
use SOMI::Utils;

use parent 'SOMI::Model::UserProfile';

#### Class Methods ####

# constructor
sub new {
    my $class       = shift;
    my $profile     = shift // {};
    my $roles       = shift // [];
    my $credentials = shift // {};

    my $self = $class->SUPER::new( $profile, $roles );

    $self->{_credentials} = $credentials;

    return $self;
}

sub load {
    my $class   = shift;
    my $storage = shift;

    return undef unless defined($storage);

    my $self = $class->SUPER::load($storage);
    return undef unless defined($self);

    my $credentials;
    if ( defined blessed($storage) && $storage->can('param') ) {
        $credentials = $storage->param('credentials');
    }
    else {
        $credentials = $storage->{credentials};
    }
    return undef unless defined($credentials) && exists( $credentials->{access_token} );

    $self->{_credentials} = $credentials;

    return $self;
}

sub store {
    my $self    = shift;
    my $storage = shift;

    return 0 unless defined($storage);

    return 0 unless $self->SUPER::store($storage);

    if ( defined blessed($storage) && $storage->can('param') ) {
        $storage->param( 'credentials', $self->credentials );
    }
    else {
        $storage->{credentials} = $self->credentials;
    }

    return 1;
}

sub credentials {
    return shift->{_credentials};
}

sub access_token {
    return shift->{_credentials}->{access_token};
}

sub refresh_token {
    return shift->{_credentials}->{refresh_token};
}

1;
__END__

=head1 NAME
SOMI::Model::User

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
