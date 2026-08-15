#
# SOMI/Model/PrivateKey.pm
#
# Private key object
#
# Documentation at the __END__
#

package SOMI::Model::PrivateKey;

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

# конструктор чтения ключа из файла или памяти
sub load {
    my $class  = shift;
    my $params = shift // {};

    my ( $hash, $pkey );

    my ( $digest_name, $secret ) = ( 'sha256', $params->{secret} // '' );

    if ( exists( $params->{file} ) ) {
        my $bio = Net::SSLeay::BIO_new_file( $params->{file}, 'r' );
        return undef unless $bio;
        $pkey = Net::SSLeay::PEM_read_bio_PrivateKey($bio);
        Net::SSLeay::BIO_free($bio);
        return undef unless $pkey;

        my $msg;
        ( $hash, $msg ) = _PKEY_asHash( $pkey, $digest_name );
    }
    elsif ( exists( $params->{data} ) ) {
        my $bio = Net::SSLeay::BIO_new(Net::SSLeay::BIO_s_mem);
        return undef unless $bio;

        return undef unless Net::SSLeay::BIO_write( $bio, $params->{data} ) == length( $params->{data} );

        $pkey = Net::SSLeay::PEM_read_bio_PrivateKey( $bio, undef, $secret );
        Net::SSLeay::BIO_free($bio);
        return undef unless $pkey;

        my $msg;
        ( $hash, $msg ) = _PKEY_asHash( $pkey, $digest_name );
    }

    return undef unless defined($hash);

    my $self = {
        _hash => $hash,
        _pkey => $pkey
    };

    bless $self, ref($class) || $class;

    return $self;
}

# получить приватный ключ в формате PEM
sub get_PEM {
    my $self    = shift;
    my $secret  = shift;    # optional
    my $enc_alg = shift;    # optional

    return undef unless defined( $self->{_pkey} );

    return Net::SSLeay::PEM_get_string_PrivateKey( $self->{_pkey}, $secret, Net::SSLeay::EVP_get_cipherbyname($enc_alg) )
      if defined($secret) && defined($enc_alg);

    return Net::SSLeay::PEM_get_string_PrivateKey( $self->{_pkey}, $secret ) if defined($secret);

    return Net::SSLeay::PEM_get_string_PrivateKey( $self->{_pkey} );
}

# key size in bits
sub bits {
    return shift->{_hash}->{bits};
}

# key size in bits
sub size {
    return shift->{_hash}->{size};
}

# key type
sub type {
    return shift->{_hash}->{type};
}

# возвращает представление о приватном ключе в виде хэша
# в общем то внутренняя функция, для отладки
sub hash {
    my $self = shift;

    return $self->{_hash};
}

# внутренняя функция получения информации о приватном ключе
sub _PKEY_asHash {
    my $pkey        = shift;
    my $digest_name = shift || 'sha256';

    my $digest = Net::SSLeay::EVP_get_digestbyname($digest_name);

    return ( undef, "Failed to load digest $digest_name" ) unless defined($digest);

    my %hash = (
        bits => Net::SSLeay::EVP_PKEY_bits($pkey),
        type => Net::SSLeay::OBJ_nid2sn( Net::SSLeay::EVP_PKEY_id($pkey) ),
        size => Net::SSLeay::EVP_PKEY_size($pkey),
    );

    return ( \%hash, "OK" );
}

sub DESTROY {
    my $self = shift;

    Net::SSLeay::EVP_PKEY_free( $self->{_pkey} ) if defined( $self->{_pkey} );
}

1;
__END__

=head1 NAME

SOMI::Model::PrivateKey - NS SOMI private key object class

=back

=head1 AUTHORS

Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>

=head1 COPYRIGHT

Copyright (C) 2011-225, OOO NovoScript

=cut
