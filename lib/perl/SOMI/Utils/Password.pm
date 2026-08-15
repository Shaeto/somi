package SOMI::Utils::Password;

use strict;
use warnings;

sub generate {
    my $len = shift || 12;

    my $pwd;
    my @characters = ( ( 'A' .. 'Z' ), ( 'a' .. 'z' ), ( '!', '@', '%', '^', '_', '-', '#', '$' ), ( 0 .. 9 ) );
    my $size       = $#characters + 1;
    for ( my $i = 0 ; $i < $len ; $i++ ) {
        $pwd .= $characters[ int( rand($size) ) ];
    }
    return $pwd;
}

1;
__END__

=head1 NAME
SOMI::Utils::Password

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
