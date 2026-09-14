package SOMI::Model::Router;

use strict;
use warnings;

use parent 'SOMI::Base';

use POSIX qw(strftime ttyname);

use SOMI::Const;
use SOMI::Utils::File;
use SOMI::Model::User;
use SOMI::Utils::Config;
use SOMI::Utils::Interface;

# класс представляющий уровень системных процессов СОМИ
# обеспечивает доступ до конфигурации административному и техническому слою сервисов

#### Package Methods ####

sub version {
    return 'unknown' unless open( FILE, SOMI::Const::VAR_LIB_PATH . '/version' );
    my $version = <FILE>;
    chomp($version);
    close(FILE);

    return $version;
}

sub serial {
    return 'unknown' unless open( FILE, '<', SOMI::Const::VAR_LIB_PATH . '/serial' );

    my $serial = <FILE>;
    chomp($serial);
    close(FILE);

    $serial = 0 unless $serial;

    return sprintf( "%08d", $serial );
}

sub registration {
    my $regconf = SOMI::Utils::Config->load( SOMI::Const::VAR_LIB_PATH . '/registration' );

    if ( !defined($regconf) ) {
        return ( 'name' => 'unknown' ) if wantarray;
        return 'name=unknown|';
    }

    if (wantarray) {
        my @reginfo;
        while ( my ( $name, $value ) = each %{ $regconf->config } ) {
            push @reginfo, ( $name => $value );
        }

        return @reginfo;
    }

    my $reginfo = '';
    while ( my ( $name, $value ) = each %{ $regconf->config } ) {
        $reginfo .= "$name=$value|";
    }
    return $reginfo;
}

sub email {
    my $regconf = SOMI::Utils::Config->load( SOMI::Const::VAR_LIB_PATH . '/registration' );

    return undef unless defined($regconf) && exists( $regconf->config->{email} );

    return $regconf->config->{email};
}

sub name {
    my $regconf = SOMI::Utils::Config->load( SOMI::Const::VAR_LIB_PATH . '/registration' );

    return undef unless defined($regconf) && exists( $regconf->config->{name} );

    return $regconf->config->{name};
}

sub hostname {
    my $output = qx(/bin/hostname);
    chomp $output;

    return $output;
}

sub get_nic_ip {
    my $nic_name = shift;
    return undef unless defined($nic_name);

    my $interfaces = SOMI::Utils::Interface::list_network_interfaces();

    if ( $interfaces->[0] eq '200' ) {
        for my $if ( @{ $interfaces->[2] } ) {
            if ( $if->{dev} eq $nic_name ) {
                return $if->{mac};
            }
        }
    }
    return undef;
}

# return list of ip addresses for active network cards
sub get_ip_addresses {
    my $interfaces = SOMI::Utils::Interface::list_network_interfaces();

    my @r;

    if ( $interfaces->[0] eq '200' ) {
        for my $if ( @{ $interfaces->[2] } ) {
            push( @r, $if->{addr} ) if $if->{dev} ne 'lo';
        }
    }

    return wantarray ? @r : join( ',', @r );
}

sub general_info {
    my $hostname = `/bin/hostname`;
    chomp($hostname);
    my $disk_info = `/sbin/fdisk -l`;
    chomp($disk_info);
    my $uname = `/bin/uname -a`;
    chomp($uname);
    my $os_name = `/usr/bin/head -n 1 /etc/issue`;
    chomp($os_name);
    my $localtime = strftime "%a %b %e %H:%M:%S %Y %Z", gmtime;
    chomp($localtime);
    my $ifconfig = `/sbin/ifconfig -a`;

    return
"hostname:\n$hostname\n\nfdisk:\n$disk_info\n\nuname:\n$uname\n\nos name:\n$os_name\n\nlocaltime:\n$localtime\n\nifconfig:\n$ifconfig";
}

#### Class Methods ####

# constructor
# создает объект предназначенный для общения с конфигурацией СОМИ
sub new {
    my $class       = shift;
    my $credentials = shift // {};
    my $self        = $class->SUPER::new(@_);
    my $params      = shift // {};

    my $creds = {};

    # два варианта:
    # 1. предоставлен токен доступа, осуществляется стандартный запрос через авторизатор OAuth 2 СОМИ
    # 2. получаем административный токен доступа из специального файла сформированного процессом somid
    if ( exists( $credentials->{access_token} ) ) {

        # токен доступа
        $creds->{access_token} = $credentials->{access_token};

        # адрес пользователя, по умолчанию имя текущего терминала
        my $client_addr = $credentials->{'client_addr'};

        if ( !defined($client_addr) ) {
            my $ttyname = POSIX::ttyname(1);
            $client_addr = $ttyname if defined($ttyname) && length($ttyname);
        }
        $creds->{client_addr} = $client_addr // '';
    }
    else {
        # читаем токен доступа из динамически обновляемого файла
        $creds->{access_token} = SOMI::Utils::File::get_text(SOMI::Const::ADMIN_ACCESS_TOKEN_FILE) // 'unknown';

        # имя пользователя, по умолчанию имя текущего системного пользователя
        my $user_name = $credentials->{'user_name'};

        # адрес пользователя, по умолчанию имя текущего терминала
        my $client_addr = $credentials->{'client_addr'};

        # царство происхождения пользователя, по умолчанию - 'system'
        my $client_id = $credentials->{'client_id'};

        $user_name = getpwuid($<) unless defined($user_name);

        if ( !defined($client_addr) ) {
            my $ttyname = POSIX::ttyname(1);
            $client_addr = $ttyname if defined($ttyname) && length($ttyname);
        }

        $client_id = 'system' unless defined($client_id);

        $creds->{client_addr} = ( $client_addr // '' ) . '/' . $client_id . '/' . $user_name;
    }

    $self->{_credentials} = $creds;

    # базовый URL СОМИ, опционален, если отсутствует работаем с локальной системой
    $self->{_url} = $params->{url} // SOMI::Const::WEBAPI_BASE_URL;

    return $self;
}

# возвращает учетные данные текущего оператора СОМИ
sub credentials {
    my $self = shift;

    return $self->{_credentials};
}

# создает объект доступа до конфигурации СОМИ
sub config {
    my $self = shift;

    require SOMI::Config;

    my $params = $self->inherit_params;
    $params->{url} = $self->{_url};
    return SOMI::Config->new( $self->{_credentials}, $params );
}

# создает объект доступа до сервиса OAUTH
sub oauth {
    my $self = shift;

    require SOMI::OAuth;

    my $params = $self->inherit_params;
    $params->{url} = $self->{_url};
    return SOMI::OAuth->new( $self->{_credentials}, $params );
}

# попытка обменять у локального провайдера СОМИ учетные данные пользователя на токены и права доступа
# возвращает пару ({ токены }, "сообщение об ошибке если была")
sub access_token {
    my $self = shift;

    my $client_id    = shift;
    my $username     = shift;
    my $userpassword = shift;

    return ( undef, 'invalid_request' )
      unless defined($client_id) && length($client_id) && defined($username) && length($username) && defined($userpassword);

    return $self->oauth->get_access_token(
        { 'grant_type' => 'password', 'client_id' => $client_id, 'username' => $username, 'password' => $userpassword } );
}

1;
__END__

=head1 NAME
SOMI::Model::Router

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
