package SOMI::CLI::Check::FilePermission;

# simplest test for wrong permissions

use parent 'SOMI::CLI::Check';

use strict;
use warnings;

use SOMI::Lib;

use SOMI::Const;
use File::Find;

sub priority {
    return 6;
}

sub group {
    return 'router';
}

sub description {
    return 'check somi files permissions';
}

sub _check {
    my $self = shift;
    my $path = shift;

    my $somi_id = getpwnam('somi');

    if ( !defined($somi_id) ) {
        $self->error( 'get user uid', 'failed to get somi user uid' );
        return;
    }

    eval {
        find(
            {
                follow      => 1,
                follow_skip => 2,
                wanted      => sub {
                    if ( -f $_ ) {
                        my $uid = ( stat $_ )[4];
                        if ( defined($uid) ) {
                            if ( $uid ne $somi_id ) {
                                my $user = ( getpwuid $uid )[0] || 'unknown';

                                $self->warn( 'file permission', $File::Find::name . " owned by $user" );
                            }
                        }
                    }
                }
            },
            $path
        );
    };
}

sub run {
    my $self = shift;

    # volumes
    my @a = ( SOMI::Const::VAR_LIB_PATH, SOMI::Const::LOG_PATH, SOMI::Const::TMP_PATH );

    for ( my $i = 0 ; $i < scalar(@a) ; $i += 1 ) {
        $self->_check( $a[$i] );
    }

    return $self;
}

1;

__END__

=head1 NAME
SOMI::CLI::Check::FilePermission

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
