package SOMI::Conf::DicomTags;

use strict;
use warnings;

use XML::Simple;
use SOMI::Const;

# load tags2ignore list

sub gettags {
    my $simple = XML::Simple->new();

    my @tagstoignore;
    if ( !( -f SOMI::Const::TAGS_CONF_FILE ) ) {
        return @tagstoignore;
    }
    my $tagdata  = $simple->XMLin( SOMI::Const::TAGS_CONF_FILE, KeyAttr => { item => 'name' }, ForceArray => ['item'] );
    my $slowtags = $tagdata->{'slowtags'}->{'field'};

    for ( my $i = 0 ; $i < @{$slowtags} ; $i++ ) {
        my $val = $slowtags->[$i]->{tag};
        substr( $val, 0,  1, '' );
        substr( $val, -1, 1, '' );
        push( @tagstoignore, $val );
    }

    return @tagstoignore;
}

1;
__END__

=head1 NAME
SOMI::Conf::DicomTags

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
