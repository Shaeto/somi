package SOMI::IPC;

use strict;
use warnings;

require Exporter;
require DynaLoader;

our @ISA     = qw(Exporter DynaLoader);
our @EXPORT  = qw( );
our $VERSION = '0.01';

bootstrap SOMI::IPC;

use SOMI::IPC::Client;
use SOMI::IPC::Event;

1;
__END__
=head1 NAME

SOMI::IPC - Perl extension for SOMI Inter-process communication library

=head1 SYNOPSIS

  use SOMI::IPC::Client;

=head1 DESCRIPTION

Provides interface from perl to NovoScript Inter-process communication system

=head2 EXPORT

None by default.

=head1 SEE ALSO

http://www.novoscript.ru

=head1 AUTHOR

Evgeny Sabelskiy, E<lt>evgeny.sabelskiy@novoscript.ruE<gt>

=head1 COPYRIGHT AND LICENSE

Copyright (C) 2020 by OOO NovoScript

=cut
