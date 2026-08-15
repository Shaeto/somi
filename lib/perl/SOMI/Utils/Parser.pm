package SOMI::Utils::Parser;

use strict;
use warnings;

use vars qw(@ISA @EXPORT);

BEGIN {
    require Exporter;
    @ISA    = qw(Exporter);
    @EXPORT = qw(alist_to_hash);
}

# parse name1=value1|name2=value2|name3=value3|....
# where | is delimiter 1, = is delimiter 2
# return ref to hash

sub alist_to_hash {
    my $s  = shift;
    my $d1 = shift || '\|';
    my $d2 = shift || '\=';

    my $h = {};

    return $h unless $s;

    my @a = split( $d1, $s );

    foreach (@a) {
        my @b = split( $d2, $_ );
        next unless scalar(@b);

        my $n = scalar(@b);
        if ( $n == 1 ) {
            $h->{''} = $b[0];
        }
        else {
            $h->{ $b[0] } = $b[1];
        }
    }

    return $h;
}

1;
__END__

=head1 NAME
SOMI::Utils::Parser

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
