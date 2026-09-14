package SOMI::Utils::File;

use strict;
use warnings;

# read and return content of the text file
sub get_text {
    my $path = shift;

    return undef unless -f $path;

    open( my $fh, "<:encoding(UTF-8)", $path ) or return undef;

    my $text;

    while ( my $row = <$fh> ) {
        $text .= $row;
    }
    close($fh);

    return $text;
}

# read and return content of the binary file
sub get_binary {
    my $path = shift;

    return undef unless -f $path;

    open( my $fh, '<:raw', $path ) or return undef;

    my $data;

    while (1) {
        my $bytes_read = read $fh, my $bytes, 65536;
        $data .= $bytes if defined($bytes) && $bytes_read;

        last if $bytes_read < 65536;
    }
    close($fh);

    return $data;
}

# read and return content of the text file as an reference to array of strings (chomped)
sub get_lines {
    my $path = shift;

    return undef unless -f $path;

    open( my $fh, "<:encoding(UTF-8)", $path ) or return undef;

    my @lines;

    while ( my $row = <$fh> ) {
        chomp $row;
        push @lines, $row;
    }
    close($fh);

    return \@lines;
}

1;
__END__

=head1 NAME
SOMI::Utils::File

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
