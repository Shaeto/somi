package SOMI::Model::Session;

use strict;
use warnings;

use SOMI::Const;
use SOMI::Model::User;

use Scalar::Util qw(blessed);

#### Class Methods ####

sub new {

    # constructor
    my $class = shift;
    my $sid   = shift;

    my $self;
    if ( defined blessed($sid) && $sid->can('session') ) {
        $self = { _c => $sid };
    }
    else {
        require CGI::Session;

        $self = {
            _baseDir => SOMI::Const::SESSION_PATH,
            _driver  => 'driver:File;serializer:Default;id:MD5',
            _sid     => undef,
            _session => undef
        };

        my $s = CGI::Session->new( $self->{_driver}, $sid, { Directory => $self->{_baseDir} } );

        return unless $s;

        $self->{_sid}     = $s->id;
        $self->{_session} = $s;
    }

    bless $self, $class;
    return $self;
}

sub timezone {
    my $self = shift;

    my $name = $self->param("timezone");
    return $name if defined($name);

    eval {
        require DateTime::TimeZone;

        my $tz = DateTime::TimeZone->new( name => 'local' );

        if ($tz) {
            $name = $tz->name;
        }
    };

    $self->param( 'timezone', $name ) if defined($name);

    return $name;
}

sub id {
    my $self = shift;

    return undef unless $self->{_session};

    $self->{_session}->id;
}

sub load {
    my $class = shift;

    my ($sid) = @_;

    return undef unless $sid;

    require CGI::Session;

    my $self = {
        _baseDir => SOMI::Const::SESSION_PATH,
        _driver  => 'driver:File;serializer:Default;id:MD5',
        _sid     => undef,
        _session => undef
    };

    my $s = CGI::Session->load( $self->{_driver}, $sid, { Directory => $self->{_baseDir} } );

    return unless $s;

    if ( !$s->id || $sid ne $s->id || $s->is_expired ) {
        $s->delete();
        return;
    }

    $self->{_session} = $s;
    $self->{_sid}     = $sid;

    bless $self, $class;
    return $self;
}

# получить объект класса пользователь из данных сессии
sub user {
    my $self  = shift;
    my $value = shift;

    if ( defined($value) ) {
        $self->{_user} = $value;
        return $self;
    }

    return $self->{_user} if exists( $self->{_user} );

    my $user = SOMI::Model::User->load($self);
    return undef unless defined($user);

    $user->credentials->{client_addr} = $self->remote_address;
    $self->{_user} = $user;

    return $user;
}

sub param {
    my $self = shift;

    if ( exists $self->{_c} ) {
        my $name  = shift;
        my $value = shift;
        return undef                         unless defined $name;
        return $self->{_c}->session->{$name} unless defined $value;
        $self->{_c}->session->{$name} = $value;
        return $self;
    }

    return unless $self->{_session};

    $self->{_session}->param(@_);
}

sub expire {
    my $self = shift;

    if ( exists $self->{_c} ) {
        $self->{_c}->session( expires => 1 );
        return $self;
    }

    return undef unless $self->{_session};

    $self->{_session}->expire(@_);
}

sub is_expired {
    my $self = shift;

    return 0 if exists $self->{_c};

    return 1 unless $self->{_session};

    $self->{_session}->is_expired;
}

sub delete {
    my $self = shift;

    if ( exists $self->{_c} ) {
        $self->{_c}->session( expires => 1 );
        return $self;
    }

    return unless $self->{_session};

    $self->{_session}->delete;
}

sub store {
    my $self = shift;

    return 1 if exists $self->{_c};

    return unless $self->{_sid} && $self->{_session};

    $self->{_session}->flush();
}

sub flush {
    my $self = shift;

    return 1 if exists $self->{_c};

    return $self->store();
}

sub username {
    my $self = shift;
    my $def  = shift // '';

    return $self->param( 'user', @_ ) if exists($self->{_session});

    my $u = $self->user;
    return $def unless defined($u);
    return $u->name // $def;
}

sub remote_address {
    my $self = shift;

    return $self->param( 'remote_address', @_ );
}

1;
__END__

=head1 NAME
SOMI::Model::Session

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
