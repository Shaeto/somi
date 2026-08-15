package SOMI::Model::Session;

use strict;
use warnings;

use SOMI::Const;
use SOMI::Model::User;

use CGI::Session;

#### Class Methods ####

sub new {

    # constructor
    my $class = shift;
    my $sid   = shift;

    my $self = {
        _baseDir => SOMI::Const::SESSION_PATH,
        _driver  => 'driver:File;serializer:Default;id:MD5',
        _sid     => undef,
        _session => undef
    };

    my $s = CGI::Session->new( $self->{_driver}, $sid, { Directory => $self->{_baseDir} } );

    return unless $s;

    $self->{_sid}     = $s->id;
    $self->{_session} = $s;

    bless $self, $class;
    return $self;
}

sub timezone {
    my $self = shift;

    return undef unless $self->{_session};

    my $name = $self->{_session}->param("timezone");

    return $name if $name;

    eval {
        require DateTime::TimeZone;

        my $tz = DateTime::TimeZone->new( name => 'local' );

        if ($tz) {
            $name = $tz->name;
        }
    };

    $self->{_session}->param( "timezone", $name ) if $name;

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

    if (defined($value)) {
        $self->{ _user } = $value;
        return $self;
    }

    return $self->{ _user } if exists($self->{ _user });

    my $tokens = $self->param('tokens') // {};
    my $userinfo = $self->param('userinfo') // {};

    my $profile = {};

    $profile->{ id } = $userinfo->{ sub } if exists($userinfo->{ sub });
    $profile->{ name } = $userinfo->{ name } if exists($userinfo->{ name });
    $profile->{ family_name } = $userinfo->{ family_name } if exists($userinfo->{ family_name });
    $profile->{ given_name } = $userinfo->{ given_name } if exists($userinfo->{ given_name });
    $profile->{ email } = $userinfo->{ email } if exists($userinfo->{ email });
    $profile->{ phone_number } = $userinfo->{ phone_number } if exists($userinfo->{ phone_number });
    $profile->{ locale } = $userinfo->{ locale } if exists($userinfo->{ locale }) && length($userinfo->{ locale });

    my @roles = split(/ /, $tokens->{ 'scope' } // '');
    my $credentials = {};

    $credentials->{ access_token } = $tokens->{ access_token } if exists($tokens->{ access_token });
    $credentials->{ client_addr } = $self->hostname;

    my $user = SOMI::Model::User->new($profile, \@roles, $credentials);
    $self->{ _user } = $user;

    return $user;
}

sub param {
    my $self = shift;

    return unless $self->{_session};

    $self->{_session}->param(@_);
}

sub expire {
    my $self = shift;

    return undef unless $self->{_session};

    $self->{_session}->expire(@_);
}

sub is_expired {
    my $self = shift;

    return 1 unless $self->{_session};

    $self->{_session}->is_expired;
}

sub delete {
    my $self = shift;

    return unless $self->{_session};

    $self->{_session}->delete;
}

sub store {
    my $self = shift;

    return unless $self->{_sid} && $self->{_session};

    $self->{_session}->flush();
}

sub flush {
    my $self = shift;

    return $self->store();
}

sub username {
    my $self = shift;

    return $self->param( 'user', @_ );
}

sub hostname {
    my $self = shift;

    return $self->param( 'remoteip', @_ );
}

1;
__END__

=head1 NAME
SOMI::Model::Session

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
