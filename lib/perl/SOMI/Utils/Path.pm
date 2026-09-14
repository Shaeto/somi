package SOMI::Utils::Path;

use strict;
use warnings;

use utf8;
use URI::Escape;
use Exporter ();

use vars qw($VERSION @ISA @EXPORT @EXPORT_OK);

$VERSION   = '1.00';
@ISA       = qw(Exporter);
@EXPORT    = qw();
@EXPORT_OK = qw(remove_tree encode_name decode_name);

sub remove_tree {
    my $path = shift;

    $path =~ s/\\{2,}/\\/g;
    $path =~ s/\\+$//g;

    return 0 unless length($path);

    return 1 unless -e $path;
    return unlink($path) if -f $path;

    return 0 unless -d $path;

    opendir( my $dh, $path ) || return ( 0, "Can't open $path: $!" );
    while ( readdir $dh ) {
        next if $_ eq '.' || $_ eq '..';
        SOMI::Utils::Path::remove_tree("$path/$_");
    }
    closedir $dh;
    return rmdir $path;
}

sub encode_name {
    return URI::Escape::uri_escape_utf8(@_);
}

sub decode_name {
    my $s = URI::Escape::uri_unescape(@_);
    utf8::decode($s);
    return $s;
}

1;
__END__

=head1 NAME
SOMI::Utils::Path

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
