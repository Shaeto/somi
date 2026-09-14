package SOMI::CLI::Module::CA;

# это нужно для использования __SUB__
use v5.16;

use strict;
use warnings;

my $lex = [
    'certificate' => [
        'import' => {
            -handler    => \&import_certificate,
            'file-name' => { -type => 'string' },
            'key-name'  => { -type => 'string' },
            passphrase  => { -type => 'string' }
        },
        'print' => {
            -handler    => \&print_certificates,
            certificate => { -type => 'string' },
            tree        => { -type => 'boolean', default => 'no' }
        }
    ]
];

sub getlex {
    return $lex;
}

sub import_certificate {
    my $cli    = shift;
    my $params = shift || {};

    if ( !exists( $params->{'file-name'} ) || !length( $params->{'file-name'} ) ) {
        $cli->error('provide file-name parameter');
        return (0, undef);
    }

    # путь до сертификата
    my $file_name = $params->{'file-name'};

    # путь до ключа, если предоставлен
    my $key_name = $params->{'key-name'};

    if ( !-f $file_name ) {
        $cli->error( sprintf( 'file-name [%s] is invalid file path', $file_name ) );
        return (0, undef);
    }

    require SOMI::Utils::File;
    require SOMI::Model::CA;

    my $ca = SOMI::Model::CA->new;
    if ( !defined($ca) ) {
        $cli->error('failed to initialise SOMI::Model::CA');
        return (0, undef);
    }

    # если PEM то разрешаем импорт цепочки
    # временное решение для отладки, нужно рассмотреть все типы - pkcs12, pkcs7, pem, der
    if ( $file_name =~ /\.pem$/i ) {
        my $cert_lines = SOMI::Utils::File::get_lines($file_name);
        if ( !defined($cert_lines) ) {
            $cli->error( sprintf( 'failed to load certificate from [%s]', $file_name ) );
            return (0, undef);
        }

        # считаем количество сертификатов и ключей
        my ( $num_certs, $num_keys ) = ( 0, 0 );
        foreach (@$cert_lines) {
            if ( index( $_, '-----BEGIN CERTIFICATE-----' ) == 0 ) {
                $num_certs++;
            }
            elsif ( index( $_, '-----BEGIN PRIVATE KEY-----' ) == 0 ) {
                $num_keys++;
            }
        }

        if ( $num_keys > 1 ) {
            $cli->error( sprintf( 'found %d keys, provide one', $num_keys ) );
            return (0, undef);
        }

        if ( $num_keys == 1 && $num_certs != 1 ) {
            $cli->error('provide one certificate + one key');
            return (0, undef);
        }

        if ( $num_keys == 1 ) {
            my ( $cert_text, $key_text ) = ( '', '' );
            my $phase = 0;

            foreach (@$cert_lines) {
                if ( index( $_, '-----BEGIN CERTIFICATE-----' ) == 0 ) {
                    $cert_text = "$_\n";
                    $phase     = 1;
                }
                elsif ( index( $_, '-----END CERTIFICATE-----' ) == 0 ) {
                    $cert_text .= "$_\n";
                    $phase = 0;
                }
                elsif ( index( $_, '-----BEGIN PRIVATE KEY-----' ) == 0 ) {
                    $key_text = "$_\n";
                    $phase    = 2;
                }
                elsif ( index( $_, '-----END PRIVATE KEY-----' ) == 0 ) {
                    $key_text .= "$_\n";
                    $phase = 0;
                }
                else {
                    if ( $phase == 1 ) {
                        $cert_text .= "$_\n";
                    }
                    elsif ( $phase == 2 ) {
                        $key_text .= "$_\n";
                    }
                }
            }

            my $secret = $params->{'passphrase'};

            my ( $cert, $status ) = $ca->add( $cert_text, $key_text, $secret );

            if ( !defined($cert) ) {
                $cli->error( sprintf( 'CA module returned error: %s', $status // 'unknown' ) );
                return (0, undef);
            }
        }
        else {
            # импорт цепочки из формата PEM
            my $cert_text = '';
            my $phase     = 0;
            foreach (@$cert_lines) {
                if ( index( $_, '-----BEGIN CERTIFICATE-----' ) == 0 ) {
                    $cert_text = "$_\n";
                    $phase     = 1;
                }
                elsif ( index( $_, '-----END CERTIFICATE-----' ) == 0 ) {
                    $cert_text .= "$_\n";
                    $phase = 0;
                    my ( $cert, $status ) = $ca->add($cert_text);

                    if ( !defined($cert) ) {
                        print STDERR sprintf( 'CA module returned error: %s', $status // 'unknown' ) . "\n";
                    }
                }
                else {
                    $cert_text .= "$_\n" if $phase == 1;
                }
            }
        }
    }
    else {
        my $cert_data = SOMI::Utils::File::get_data($file_name);
        if ( !defined($cert_data) ) {
            $cli->error( sprintf( 'failed to load certificate from [%s]', $file_name ) );
            return (0, undef);
        }

        my ( $key_data, $secret );

        if ( defined($key_name) && length($key_name) ) {
            $key_data = SOMI::Utils::File::get_data($key_name);

            if ( !defined($key_data) ) {
                $cli->error( sprintf( 'failed to load key from [%s]', $key_name ) );
                return (0, undef);
            }
            $secret = $params->{'passphrase'};
        }

        my ( $cert, $status ) = $ca->add( $cert_data, $key_data, $secret );

        if ( !defined($cert) ) {
            $cli->error( sprintf( 'CA module returned error: %s', $status // 'unknown' ) );
            return (0, undef);
        }
    }

    return (1, '');
}

sub print_certificates {
    my $cli    = shift;
    my $params = shift || {};

    require SOMI::Model::CA;

    my $ca = SOMI::Model::CA->new;
    if ( !defined($ca) ) {
        $cli->error('failed to initialise SOMI::Model::CA');
        return (0, undef);
    }

    if ( defined( $params->{certificate} ) ) {

        # печать единственного сертификата
        my $cid = $params->{certificate};

        my $cert = $ca->cert($cid);

        if ( !defined($cert) ) {
            $cli->error( sprintf( 'failed to get certificate [%s]', $cid ) );
            return (0, undef);
        }

        my $d = $ca->details($cid);
        my $output = '';
        foreach my $l (@$d) {
            for ( my $i = 0 ; $i < scalar(@$l) ; $i += 2 ) {
                $output .= ', ' if $i;
                $output .= $l->[$i] . ': ' . $l->[ $i + 1 ];
            }
            $output .= "\n";
        }
        return (1, $output);
    }

    my $output = '';
    if ( $params->{tree} ) {
        my $chains = $ca->chains;

        if ( defined($chains) ) {
            my $show_chains = sub {
                my ( $level, $chains ) = ( shift, shift );

                my $indent = ' ' x ( 2 * $level );
                my $output = '';
                foreach my $cid ( sort { $ca->cert($a)->not_before cmp $ca->cert($b)->not_before } keys %$chains ) {
                    my $d = $ca->details($cid);

                    foreach my $l (@$d) {
                        $output .= $indent;
                        for ( my $i = 0 ; $i < scalar(@$l) ; $i += 2 ) {
                            $output .= ', ' if $i;
                            $output .= $l->[$i] . ': ' . $l->[ $i + 1 ];
                        }
                        $output .= "\n";
                    }
                    $output .= "\n";

                    $output .= __SUB__->( $level + 1, $chains->{$cid}->{chains} );
                }
                return $output;
            };

            # $filter_cert_chains->($chains);
            $output = $show_chains->( 0, $chains );
        }
    }
    else {
        foreach my $cid ( $ca->certificates ) {
            my $d = $ca->details($cid);
            foreach my $l (@$d) {
                for ( my $i = 0 ; $i < scalar(@$l) ; $i += 2 ) {
                    $output .= ', ' if $i;
                    $output .= $l->[$i] . ': ' . $l->[ $i + 1 ];
                }
                $output .= "\n";
            }
            $output .= "\n";
        }
    }
    return (1, $output);
}

1;

__END__

=head1 NAME
SOMI::CLI::Module::CA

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
