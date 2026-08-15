package SOMI::Dicom::RemoteDevice;

use strict;
use warnings;

use SOMI::Const;
use SOMI::Untaint;
use SOMI::Dicom::Address;

use parent 'SOMI::Dicom::Device';

#### Class Methods ####

# constructor
sub from_record {
    my $class = shift;

    # reference to SOMI::Config::Record
    my $record = shift;

    return undef unless $record;

    my $self = $class->SUPER::from_record;
    return undef unless defined($self);

    $self->{_record} = $record;

    my $url_ = $record->get('address') if defined($record);

    $self->{_address} = SOMI::Dicom::Address->new($url_) if defined($url_);

    return $self;
}

sub ae {
    my $self = shift;

    return $self->{_address}->ae if exists( $self->{_address} );

    return $self->{_record}->get('aeRemoteAETitle') if exists( $self->{_record} );

    return $self->SUPER::ae;
}

sub type {
    my $self = shift;

    return $self->{_address}->scheme if exists( $self->{_address} );

    return $self->{_record}->get('aeRemoteType') if exists( $self->{_record} );

    return undef;
}

sub host {
    my $self = shift;

    return $self->{_address}->host if exists( $self->{_address} );

    return $self->{_record}->get('aeRemoteHost') if exists( $self->{_record} );

    return $self->SUPER::host;
}

sub port {
    my $self = shift;

    return $self->{_address}->port if exists( $self->{_address} );

    return $self->{_record}->get('aeRemotePort') if exists( $self->{_record} );

    return $self->SUPER::port;
}

sub max_pdu {
    my $self = shift;

    return $self->{_record}->get('pdu-size') if exists( $self->{_record} );

    return $self->SUPER::max_pdu;
}

sub storage {
    my $self = shift;

    return '';
}

sub timeout {
    my $self = shift;

    if ( exists( $self->{_record} ) ) {
        my $t = $self->{_record}->get('timeout');

        if ( !defined($t) || $t eq '' || $t eq '0' ) {
            $t = 60;
        }
        return $t;
    }
    return $self->SUPER::timeout;
}

sub mode {
    my $self = shift;

    return ( $self->{_address}->secure ? 'secure' : 'nonsecure' ) if exists( $self->{_address} );

    return $self->{_record}->get('aeRemoteConnectionMode') if exists( $self->{_record} );

    return $self->SUPER::mode;
}

sub tls {
    my $self = shift;

    return "secure" eq $self->mode;
}

sub peer_auth {
    my $self = shift;

    if ( exists( $self->{_record} ) ) {
        my $s = $self->{_record}->get('cert-verification');

        if ( $s eq 'ignoreCertificate' ) {
            return 'ignore';
        }
        elsif ( $s eq 'checkCertificate' ) {
            return 'verify';
        }

        return 'require';
    }

    return $self->SUPER::peer_auth;
}

sub cert {
    my $self = shift;

    if ( exists( $self->{_record} ) ) {
        my $s = $self->{_record}->get('certificate');

        return '' unless defined($s) && length($s);

        $s = SOMI::Untaint::untaint_path( SOMI::Const::PKI_CERT_PATH . "/$s.crt", SOMI::Const::PKI_CERT_PATH, '' );

        return $s if -f $s;

        return '';
    }

    return $self->SUPER::cert;
}

sub private_key {
    my $self = shift;

    if ( exists( $self->{_record} ) ) {
        my $s = $self->{_record}->get('certificate');

        return '' unless defined($s) && length($s);

        $s = SOMI::Untaint::untaint_path( SOMI::Const::PKI_PKEY_PATH . "/$s.key", SOMI::Const::PKI_PKEY_PATH, '' );

        return $s if -f $s;

        return '';
    }

    return $self->SUPER::private_key;
}

sub certs_other {
    my $self = shift;

    my $s = SOMI::Const::PKI_CERT_PATH . '/ca-bundle.crt';

    return $s if -f $s;

    return '';
}

sub tls_profile {
    my $self = shift;

    return $self->{_record}->get('secure-transport-connection-profile') if exists( $self->{_record} );

    return $self->SUPER::cipher;
}

sub cipher {
    my $self = shift;

    return $self->{_record}->get('additional-cipher-suites') if exists( $self->{_record} );

    return $self->SUPER::cipher;
}

sub dhparam {
    my $self = shift;

    return $self->{_record}->get('dhparameters') if exists( $self->{_record} );

    return $self->SUPER::dhparam;
}

sub enabled {
    my $self = shift;

    return $self->{_record}->get('enabled') eq 'true' if exists( $self->{_record} );

    return $self->SUPER::enabled;
}

1;
__END__

=head1 NAME
SOMI::Dicom::RemoteDevice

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
