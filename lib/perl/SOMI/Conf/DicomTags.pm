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

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://apache.org

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
 limitations under the License.

=cut
