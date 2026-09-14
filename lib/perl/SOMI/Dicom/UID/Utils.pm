package SOMI::Dicom::UID::Utils;

# всякое полезное для работы с UID

use strict;
use warnings;

# функция численного покомпонентного сравнения двух UID
sub compare {
  my @aa = split(/\./, $_[0]);
  my @bb = split(/\./, $_[1]);

  my $size_aa = scalar(@aa);
  my $size_bb = scalar(@bb);
  my $size = ($size_aa < $size_bb) ? $size_aa : $size_bb;

  for (my $i = 0; $i < $size; $i++) {
    my $c = $aa[$i] <=> $bb[$i];
    return $c unless $c == 0;
  }
  return $size_aa <=> $size_bb;
}

1;
__END__

=head1 NAME
SOMI::Dicom::UID::Utils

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
