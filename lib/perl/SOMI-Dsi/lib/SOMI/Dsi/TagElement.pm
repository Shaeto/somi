package SOMI::Dsi::TagElement;

use SOMI::Dsi;    # bootstraps Dsi.xs
use Encode;

sub getValue {
    my $self   = shift;
    my $pos    = shift || -1;
    my $encode = shift || 0;

    my ( $v, $need_encode ) = $self->getValueRaw($pos);

    if ( $need_encode && $encode ) {
        $v = Encode::decode_utf8( $v, Encode::FB_PERLQQ );
    }

    return $v;
}

1;
__END__

=head1 NAME
SOMI::Dsi::TagElement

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
