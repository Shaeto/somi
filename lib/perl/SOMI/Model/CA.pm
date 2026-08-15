#
# SOMI/Model/CA.pm
#
# Certificate Authority
#
# Documentation at the __END__
#

package SOMI::Model::CA;

use strict;
use warnings;

use SOMI::Const;
use SOMI::Model::Certificate;
use SOMI::Model::PrivateKey;

use File::Find;

# constructor
sub new {
    my $class  = shift;
    my $params = shift // {};

    my $self = {
        _cert_path => SOMI::Const::PKI_CERT_PATH,
        _key_path  => SOMI::Const::PKI_PKEY_PATH
    };

    $self->{_certs} = _list_certs( $self->{_cert_path} );
    $self->{_keys}  = _list_keys( $self->{_key_path} );

    bless $self, ref($class) || $class;

    return $self;
}

# читает список доступных сертификатов, их свойства
sub _list_certs {
    my $path = shift;

    my $certs = {};

    find(
        {
            wanted => sub {
                if ( -f $_ && $_ =~ /([A-Z0-9]+)\.(crt|pem)$/ ) {
                    my $c = SOMI::Model::Certificate->load( { file => $_ } );
                    $certs->{$1} = $c if defined($c);
                }
            }
        },
        $path
    );

    return $certs;
}

# читает список приватных ключей и их свойства
sub _list_keys {
    my $path = shift;

    my $keys = {};

    find(
        {
            wanted => sub {
                if ( -f $_ && $_ =~ /([A-Z0-9]+)\.key$/ ) {
                    my $k = SOMI::Model::PrivateKey->load( { file => $_ } );
                    $keys->{$1} = $k if defined($k);
                }
            }
        },
        $path
    );

    return $keys;
}

# внутренняя функция построения деревьев
# рекурсия
sub _insert {
    my ( $level, $chains, $node ) = @_;

    # поехали :)

    # ищем потомка, это имеет смысл делать только на нулевом уровне
    if ( $level == 0 ) {
        foreach my $cid ( keys %{$chains} ) {
            if ( $chains->{$cid}->{cert}->akid eq $node->{cert}->skid ) {

                # вот и дитё, прикрепляем и переносим
                $node->{chains}->{$cid} = $chains->{$cid};
                delete $chains->{$cid};
            }
        }
    }

    # ищем родителя
    foreach my $cid ( keys %{$chains} ) {
        if ( $chains->{$cid}->{cert}->skid eq $node->{cert}->akid ) {

            # вот и папа, здрасьте
            $chains->{$cid}->{chains}->{ $node->{cert}->id } = $node;
            return 1;
        }
    }

    # так так, никого из родственников, идем глубже
    foreach my $cid ( keys %{$chains} ) {

        # где то там, в глубине, - нашлось таки родное лицо!
        if ( _insert( $level + 1, $chains->{$cid}->{chains}, $node ) ) {
            return 1;
        }
    }

    # обидно
    return 0;
}

# строит деревья из имеющихся в наличии сертификатов
sub _make_chains {
    my $self = shift;

    my $chains = {};

    foreach my $cid ( keys %{ $self->{_certs} } ) {
        my $node = { cert => $self->{_certs}->{$cid}, chains => {} };

        if ( !_insert( 0, $chains, $node ) ) {

            # никто не признал...
            # бросаем потеряшку наверху списка, вдруг еще найдется кто
            $chains->{$cid} = $node;
        }
    }

    return $chains;
}

sub cert_path {
    return shift->{_cert_path};
}

sub key_path {
    return shift->{_key_path};
}

# возвращает хэш содержащий все известные сертификаты
# или массив ключей если вызывающий так хочет
sub certificates {
    my $self = shift;

    return keys %{ $self->{_certs} } if wantarray;

    return $self->{_certs};
}

sub private_keys {
    return shift->{_keys};
}

# возвращает объект сертификата
sub cert {
    my $self = shift;
    my $cid  = shift;

    return $self->{_certs}->{$cid};
}

# возвращает объект приватного ключа
sub key {
    my $self = shift;
    my $kid  = shift;

    return $self->{_keys}->{$kid};
}

# проверяет имеет ли сертификат статус корневого
# может вернуть 1/0/undef
sub is_cert_ca {
    my $self = shift;
    my $cid  = shift;

    my $c = $self->cert($cid);

    return undef unless defined($c);

    return $c->is_ca;
}

# проверяет есть ли у нас для сертификата приватный ключ
# может вернуть 1/0/undef
sub has_private_key {
    my $self = shift;
    my $cid  = shift;

    my $c = $self->cert($cid);

    return undef unless defined($c);

    return exists( $self->private_keys->{$cid} ) ? 1 : 0;
}

# доступ до списка деревьев построенных на основе имеющихся в конфигурации СОМИ сертификатов
# внимание, деревья могут быть не полными, следует проверять статус корневых узлов
# корень дерева - { <cid> => <узел>, ... }
# форма узла дерева: { cert => SOMI::Model::Certificate, chains => { <cid> => <узел>, ... } }
sub chains {
    my $self      = shift;
    my $use_cache = shift // 0;

    return $self->_make_chains unless $use_cache;

    $self->{_chains} = $self->_make_chains unless exists( $self->{_chains} );

    return $self->{_chains};
}

# тоже что выше но только ветки в составе которых есть сертификаты с ключами
sub chains_with_key {
    my $self = shift;
}

# возвращает количество сертификатов
sub num {
    return scalar( keys %{ shift->{_certs} } );
}

# импорт сертификата и, опционально, ключа к нему
# возвращает пару (сертификат, текстовый статус операции)
sub add {
    my $self      = shift;
    my $cert_data = shift;
    my $key_data  = shift;
    my $secret    = shift;

    return ( undef, 'Wrong argument' ) unless defined($cert_data);

    my $cert = SOMI::Model::Certificate->load( { data => $cert_data } );

    return ( undef, 'Failed to load certificate' ) unless defined($cert);

    my $key;

    if ( defined($key_data) ) {
        $key = SOMI::Model::PrivateKey->load( { data => $key_data, secret => $secret // '' } );
        return ( undef, 'Failed to load private key' ) unless defined($key);
    }
    return ( undef, sprintf( 'Certificate %s is already exists', $cert->id ) ) if $self->cert( $cert->id );

    return ( undef, sprintf( 'Private key for certificate %s is already exists', $cert->id ) )
      if defined($key) && $self->key( $cert->id );

    my $cert_pem = $cert->get_PEM;

    return ( undef, 'Failed to get certificate as PEM' ) unless defined($cert_pem);

    {
        my $filepath = $self->cert_path . '/' . $cert->id . '.crt';

        open( my $fh, '>', $filepath ) or return ( undef, 'Failed to create PEM file for certificate' );
        print $fh $cert_pem;
        close $fh;
    }

    if ( defined($key) ) {
        my $key_pem = $key->get_PEM;

        return ( undef, 'Failed to get private key as PEM' ) unless defined($key_pem);

        my $filepath = $self->key_path . '/' . $cert->id . '.key';
        open( my $fh, '>', $filepath ) or return ( undef, 'Failed to create PEM file for private key' );
        print $fh $key_pem;
        close $fh;
    }

    $self->{_certs}->{ $cert->id } = $cert;
    $self->{_keys}->{ $cert->id }  = $key if defined($key);

    return ( $cert, "OK" );
}

# создает набор строк отражающий детали о атрибутах сертификата
sub details {
    my $self = shift;
    my $cid  = shift;

    my $d = [];

    my $cert = $self->cert($cid);
    my $key  = $self->key($cid);

    if ( defined($cert) ) {

        if ( $cert->is_ca ) {
            push @$d, [ 'CA', 'YES', 'pathlen', $cert->pathlen ];
        }

        {
            my $l = [];
            push @$l, ( 'SKID', $cert->skid );
            push @$l, ( 'AKID', $cert->akid ) if length( $cert->akid );

            push @$d, $l;
        }

        push @$d, [ 'Subject',    $cert->subject_text ];
        push @$d, [ 'Issuer',     $cert->issuer_text ];
        push @$d, [ 'Valid from', $cert->not_before, 'To', $cert->not_after ];

        if ( defined($key) ) {
            push @$d, [ 'Key', $key->type . ', ' . $key->bits . ' bit' ];
        }

    }

    return $d;
}

1;
__END__

=head1 NAME

SOMI::Model::CA - NS SOMI Certificate Authority object class

=back

=head1 AUTHORS

Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>

=head1 COPYRIGHT

Copyright (C) 2011-225, OOO NovoScript

=cut
