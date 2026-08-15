package SOMI::Utils::Beauty;
use strict;
use warnings;

sub name {
    my $name = lc( shift || '' );

    return '' unless $name;

    $name =~ s/\^/ /g;
    $name =~ s/\s{2,}/ /g;
    $name =~ s/^\s+//;
    $name =~ s/\s+$//;

    my $upchar = 1;

    for ( my $i = 0 ; $i < length($name) ; $i++ ) {
        if ($upchar) {
            substr( $name, $i, 1 ) = uc( substr( $name, $i, 1 ) );
            $upchar = 0;
        }
        else {
            if ( substr( $name, $i, 1 ) =~ /\s+/ ) {
                $upchar = 1;
            }
        }
    }

    return $name;
}

1;
__END__

=head1 NAME
SOMI::Utils::Beauty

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
