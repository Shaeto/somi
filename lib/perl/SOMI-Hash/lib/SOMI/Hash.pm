package SOMI::Hash;

use strict;
use warnings;

require Exporter;
require DynaLoader;

our @ISA     = qw(Exporter DynaLoader);
our @EXPORT  = qw( SuperFastHash );
our $VERSION = '0.01';

bootstrap SOMI::Hash;

1;
__END__
=head1 NAME

SOMI::Hash - Perl extension for SOMI Hash modules

=head1 SYNOPSIS

  use SOMI::Hash;

  my $h = SuperFastHash('Hello World!');

=head1 DESCRIPTION

Provides interface from perl to NovoScript hash functions

=head2 EXPORT

None by default.

=head1 SEE ALSO

http://www.novoscript.ru

=head1 AUTHOR

Evgeny Sabelskiy, E<lt>evgeny.sabelskiy@novoscript.ruE<gt>

=head1 COPYRIGHT AND LICENSE

Copyright (C) 2014 by OOO NovoScript

=cut
