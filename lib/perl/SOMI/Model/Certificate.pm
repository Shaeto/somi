#
# SOMI/Model/Certificate.pm
#
# Certificate object
#
# Documentation at the __END__
#

package SOMI::Model::Certificate;

use strict;
use warnings;

use Net::SSLeay qw( );

BEGIN {
    Net::SSLeay::load_error_strings();
    Net::SSLeay::SSLeay_add_ssl_algorithms();
    Net::SSLeay::randomize();
}

# constructor
sub new {
    my $class  = shift;
    my $params = shift // {};

    my $self = {};

    bless $self, ref($class) || $class;

    return $self;
}

# конструктор чтения сертификата из файла или памяти
sub load {
    my $class  = shift;
    my $params = shift // {};

    my ( $hash, $x509 );

    my $digest_name = 'sha256';

    if ( exists( $params->{file} ) ) {
        my $bio = Net::SSLeay::BIO_new_file( $params->{file}, 'r' );
        return undef unless $bio;
        $x509 = Net::SSLeay::PEM_read_bio_X509($bio);
        Net::SSLeay::BIO_free($bio);
        return undef unless $x509;

        my $msg;
        ( $hash, $msg ) = _CERT_asHash( $x509, $digest_name );
    }
    elsif ( exists( $params->{data} ) ) {
        my $bio = Net::SSLeay::BIO_new(Net::SSLeay::BIO_s_mem);
        return undef unless $bio;

        return undef unless Net::SSLeay::BIO_write( $bio, $params->{data} ) == length( $params->{data} );

        $x509 = Net::SSLeay::PEM_read_bio_X509($bio);
        Net::SSLeay::BIO_free($bio);
        return undef unless $x509;

        my $msg;
        ( $hash, $msg ) = _CERT_asHash( $x509, $digest_name );
    }

    return undef unless defined($hash);

    # хорошо, загрузился, теперь нам нужно найти идентификаторы
    # которые мы будем использовать для связывания сертификатов в цепочки

    # Subject Key Identifier / Authority Key Identifier / CA:TRUE
    my ( $skid, $akid, $is_ca, $pathlen ) = ( undef, '', 0, 0 );
    {
        if ( exists( $hash->{ext} ) ) {
            foreach my $ext ( @{ $hash->{ext} } ) {
                my $nid = $ext->{nid};
                next unless defined($nid);

                if ( $nid == 82 ) {
                    $skid = $ext->{data};
                }
                elsif ( $nid == 90 ) {
                    if ( exists( $ext->{data} ) ) {
                        open my $fh, '<', \$ext->{data};
                        while (<$fh>) {
                            chomp;
                            $akid = $_;
                            if ( index( $akid, 'keyid:' ) == 0 ) {
                                $akid = substr $akid, 6;
                            }
                            last;
                        }
                        close $fh;
                    }
                }
                elsif ( $nid == 87 ) {
                    my @opts = split( ',', $ext->{data} // '' );

                    for (@opts) {
                        s/^\s+//g;
                        s/\s+$//g;
                        if ( index( $_, 'CA:TRUE' ) >= 0 ) {
                            $is_ca = 1;
                        }
                        elsif ( index( $_, 'pathlen:' ) == 0 ) {
                            $pathlen = substr( $_, 8 );
                        }
                    }
                }
            }
        }
    }

    # без Subject Key Identifier мы продолжать работу с этим сертификатом не хотим
    return undef unless defined($skid);

    my ( $pubkey_digest, $fingerprint ) = (
        uc( ( $hash->{"pubkey_digest_$digest_name"} // '' ) =~ s/://gr ),
        uc( ( $hash->{"fingerprint_$digest_name"}   // '' ) =~ s/://gr )
    );

    my $self = {
        _x509          => $x509,
        _hash          => $hash,
        _skid          => $skid,
        _akid          => $akid,
        _is_ca         => $is_ca,
        _pathlen       => $pathlen,
        _pubkey_digest => $pubkey_digest,
        _fingerprint   => $fingerprint,
        _id            => uc( $skid =~ s/://gr )
    };

    bless $self, ref($class) || $class;

    return $self;
}

# получить сертификат в формате PEM
sub get_PEM {
    my $self = shift;

    return undef unless $self->{_x509};

    return Net::SSLeay::PEM_get_string_X509( $self->{_x509} );
}

# возвращает Subject Key Identifier
# не может быть пустым
sub skid {
    return shift->{_skid};
}

# возвращает Authority Key Identifier
# МОЖЕТ быть пустым если сертификат корневой
sub akid {
    return shift->{_akid};
}

# возвращает статус корневого сертификата
sub is_ca {
    my $self = shift;

    return $self->{_is_ca};
}

# длина ограничения на цепочку от данного сертификата
# применимо только если CA:TRUE
sub pathlen {
    return shift->{_pathlen};
}

# идентификатор который можно использовать как имя файла
# особенно если прибавить к нему расширение
sub id {
    return shift->{_id};
}

# fingerprint of public key
sub pubkey_digest {
    return shift->{_pubkey_digest};
}

# fingerprint of certificate
sub fingerprint {
    return shift->{_fingerprint};
}

# массив с определениями для чего можно использовать сертификат
sub keyusage {
    return shift->{_hash}->{keyusage} // [];
}

# описание на кого выдан сертификат
sub subject_text {
    return shift->{_hash}->{subject_text} // '';
}

# описание выдавшего сертификат
sub issuer_text {
    return shift->{_hash}->{issuer_text} // '';
}

# дата окончания действия сертификата
sub not_after {
    return shift->{_hash}->{not_after} // '';
}

# дата начала действия сертификата
sub not_before {
    return shift->{_hash}->{not_before} // '';
}

# серийный номер сертификата
sub serial {
    return shift->{_hash}->{serial} // '';
}

# возвращает представление о сертификате в виде хэша
# в общем то внутренняя функция, для отладки
sub hash {
    my $self = shift;

    return $self->{_hash};
}

# адаптировано из кода модуля IO::Socket::SSL::Utils

# extract information from cert
my %gen2i = qw( OTHERNAME 0 EMAIL 1 DNS 2 X400 3 DIRNAME 4 EDIPARTY 5 URI 6 IP 7 RID 8 );
my %i2gen = reverse %gen2i;

sub _CERT_asHash {
    my $cert        = shift;
    my $digest_name = shift || 'sha256';

    my $digest = Net::SSLeay::EVP_get_digestbyname($digest_name);

    return ( undef, "Failed to load digest $digest_name" ) unless $digest;

    my %hash = (
        version       => Net::SSLeay::X509_get_version($cert),
        not_before    => Net::SSLeay::P_ASN1_TIME_get_isotime( Net::SSLeay::X509_get_notBefore($cert) ),
        not_after     => Net::SSLeay::P_ASN1_TIME_get_isotime( Net::SSLeay::X509_get_notAfter($cert) ),
        serial        => Net::SSLeay::P_ASN1_INTEGER_get_dec( Net::SSLeay::X509_get_serialNumber($cert) ),
        signature_alg => Net::SSLeay::OBJ_obj2txt( Net::SSLeay::P_X509_get_signature_alg($cert) ),
        crl_uri       => [ Net::SSLeay::P_X509_get_crl_distribution_points($cert) ],
        keyusage      => [ Net::SSLeay::P_X509_get_key_usage($cert) ],
        extkeyusage   => {
            oid => [ Net::SSLeay::P_X509_get_ext_key_usage( $cert, 0 ) ],
            nid => [ Net::SSLeay::P_X509_get_ext_key_usage( $cert, 1 ) ],
            sn  => [ Net::SSLeay::P_X509_get_ext_key_usage( $cert, 2 ) ],
            ln  => [ Net::SSLeay::P_X509_get_ext_key_usage( $cert, 3 ) ],
        },
        "pubkey_digest_$digest_name" => unpack( 'H*', Net::SSLeay::X509_pubkey_digest( $cert, $digest ) ),
        "x509_digest_$digest_name"   => unpack( 'H*', Net::SSLeay::X509_digest( $cert, $digest ) ),
        "fingerprint_$digest_name"   => Net::SSLeay::X509_get_fingerprint( $cert, $digest_name ),
    );

    for ( [ subject => Net::SSLeay::X509_get_subject_name($cert) ], [ issuer => Net::SSLeay::X509_get_issuer_name($cert) ] ) {
        my ( $what, $subj ) = @$_;
        my %subj;
        my $subj_text = '';
        for ( 0 .. Net::SSLeay::X509_NAME_entry_count($subj) - 1 ) {
            my $e     = Net::SSLeay::X509_NAME_get_entry( $subj, $_ );
            my $k_obj = Net::SSLeay::X509_NAME_ENTRY_get_object($e);
            my $k     = Net::SSLeay::OBJ_obj2txt($k_obj);
            my $k_sn  = Net::SSLeay::OBJ_nid2sn( Net::SSLeay::OBJ_obj2nid($k_obj) );
            my $v     = Net::SSLeay::P_ASN1_STRING_get( Net::SSLeay::X509_NAME_ENTRY_get_data($e), 1 );
            if ( !exists $subj{$k} ) {
                $subj{$k} = $v;
            }
            elsif ( !ref $subj{$k} ) {
                $subj{$k} = [ $subj{$k}, $v ];
            }
            else {
                push @{ $subj{$k} }, $v;
            }
            $subj_text .= ', ' if length($subj_text);
            $subj_text .= $k_sn . '=' . $v;
        }
        $hash{$what} = \%subj;
        $hash{"${what}_text"} = $subj_text;
    }

    if ( my @names = Net::SSLeay::X509_get_subjectAltNames($cert) ) {
        my $alt = $hash{subjectAltNames} = [];
        while ( my ( $t, $v ) = splice( @names, 0, 2 ) ) {
            if ( !exists( $i2gen{$t} ) ) {

                # die "unknown type $t in subjectAltName";
                next;
            }

            $t = $i2gen{$t};

            if ( $t eq 'IP' ) {
                if ( length($v) == 4 ) {
                    $v = join( '.', unpack( "CCCC", $v ) );
                }
                elsif ( length($v) == 16 ) {
                    my @v = unpack( "nnnnnnnn", $v );
                    my ( $best0, $last0 );
                    for ( my $i = 0 ; $i < @v ; $i++ ) {
                        if ( $v[$i] == 0 ) {
                            if ($last0) {
                                $last0->[1] = $i;
                                $last0->[2]++;
                                $best0 = $last0 if ++$last0->[2] > $best0->[2];
                            }
                            else {
                                $last0 = [ $i, $i, 0 ];
                                $best0 ||= $last0;
                            }
                        }
                        else {
                            $last0 = undef;
                        }
                    }
                    if ($best0) {
                        $v = '';
                        $v .= join( ':', map { sprintf( "%x", $_ ) } @v[ 0 .. $best0->[0] - 1 ] ) if $best0->[0] > 0;
                        $v .= '::';
                        $v .= join( ':', map { sprintf( "%x", $_ ) } @v[ $best0->[1] + 1 .. $#v ] ) if $best0->[1] < $#v;
                    }
                    else {
                        $v = join( ':', map { sprintf( "%x", $_ ) } @v );
                    }
                }
            }
            push @$alt, [ $t, $v ];
        }
    }

    my @ext;
    for ( 0 .. Net::SSLeay::X509_get_ext_count($cert) - 1 ) {
        my $e   = Net::SSLeay::X509_get_ext( $cert, $_ );
        my $o   = Net::SSLeay::X509_EXTENSION_get_object($e);
        my $nid = Net::SSLeay::OBJ_obj2nid($o);
        push @ext,
          {
            oid      => Net::SSLeay::OBJ_obj2txt($o),
            nid      => ( $nid > 0 ) ? $nid                          : undef,
            sn       => ( $nid > 0 ) ? Net::SSLeay::OBJ_nid2sn($nid) : undef,
            critical => Net::SSLeay::X509_EXTENSION_get_critical($e),
            data     => Net::SSLeay::X509V3_EXT_print($e),
          };
    }
    $hash{ext} = \@ext;

    if ( defined(&Net::SSLeay::P_X509_get_ocsp_uri) ) {
        $hash{ocsp_uri} = [ Net::SSLeay::P_X509_get_ocsp_uri($cert) ];
    }
    else {
        $hash{ocsp_uri} = [];
        for (@ext) {
            $_->{sn}                          or next;
            $_->{sn} eq 'authorityInfoAccess' or next;
            push @{ $hash{ocsp_uri} }, $_->{data} =~ m{\bOCSP - URI:(\S+)}g;
        }
    }

    return ( \%hash, "OK" );
}

sub DESTROY {
    my $self = shift;

    Net::SSLeay::X509_free( $self->{_x509} ) if exists( $self->{_x509} );
}

1;
__END__

=head1 NAME
SOMI::Model::Certificate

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
