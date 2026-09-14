package SOMI::Utils::Flock;
use strict;
use warnings;
use v5.10;
use Carp;
use Fcntl qw(:DEFAULT :flock);

sub check_process {
    my ($file) = @_;
    my $result;

    sysopen LOCK, $file, O_RDWR | O_CREAT or croak "Cant open file $file: $!";

    if ( flock LOCK, LOCK_EX | LOCK_NB ) {
        truncate LOCK, 0 or croak "Cant truncate file $file: $!";

        my $old_fh = select LOCK;
        $| = 1;
        select $old_fh;

        print LOCK $$;
    }
    else {
        $result = <LOCK>;

        if ( defined $result ) {
            chomp $result;
        }
        else {
            carp "No pid in pid file $file";
            $result = '0 but true';
        }
    }

    return $result;
}

1;
__END__

=head1 NAME
SOMI::Utils::Flock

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
