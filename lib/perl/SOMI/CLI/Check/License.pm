package SOMI::CLI::Check::License;

# check list of current licenses for expired

use parent 'SOMI::CLI::Check';

use strict;
use warnings;

use SOMI::Lib;

use constant MINIMUM_DAYS_WARNING => 7;

sub priority {
    return 4;
}

sub group {
    return 'license';
}

sub description {
    return 'check status of router licenses';
}

sub run {
    my $self = shift;

    # cli engine provides configuration session, so, lets reuse it
    my $config = $self->cli->config;

    if ( !defined($config) ) {
        $self->error( 'config connect', 'failed to connect to configuration using system account', 1 );
    }
    else {
        my $num_about_to_expire = 0;
        my $num_valid_licenses  = 0;

        my $min_days_left = -1;

        #
        my $min_left = MINIMUM_DAYS_WARNING;

        # get list of licenses
        my ($licenses, $cond) = $config->get_table('licenseTable');
        if ($licenses) {
            foreach my $entry (@{$licenses}) {
                my ( $index, $license ) = ($entry->{ id }, $entry->{ value });

                # test if licStatus == licValid
                if ( $license->{licStatus} == 1 ) {
                    $num_valid_licenses++;

                    # continue only for valid licenses
                    if ( $license->{licPeriod} < $min_left ) {

                        # wow wow license is about to expire

                        $num_about_to_expire++;
                        $self->warn( 'license expiration',
                            "License \"" . $license->{licProductName} . "\", " . $license->{licPeriod} . ' days left' );
                    }

                    if ( $min_days_left < 0 ) {
                        $min_days_left = $license->{licPeriod};
                    }
                    elsif ( $min_days_left > $license->{licPeriod} ) {
                        $min_days_left = $license->{licPeriod};
                    }
                }
            }
        }

        if ( $min_days_left < 0 ) {
            $self->warn( 'licensing', 'no license is installed' );
        }
        else {
            if ( !$num_about_to_expire ) {
                $self->info( 'licensing', "$min_days_left days left" );
            }
        }

    }

    return $self;
}

1;

__END__

=head1 NAME
SOMI::CLI::Check::License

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
