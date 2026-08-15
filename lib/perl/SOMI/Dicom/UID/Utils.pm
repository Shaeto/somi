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
