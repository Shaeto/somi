package SOMI::Logs::Parser;

use strict;
use warnings;

require Exporter;
require DynaLoader;

our @ISA = qw(Exporter DynaLoader);

#our @EXPORT = qw( ParseTimestamp );
our @EXPORT  = qw( );
our $VERSION = '0.01';

bootstrap SOMI::Logs::Parser;

1;
__END__

=head1 NAME

SOMI::Logs::Parser - Perl extension for SOMI Log modules

=head1 SYNOPSIS

  use SOMI::Logs::Parser;

  my ($timestamp, $ts_pos, $ts_len) = SOMI::Logs::Parser::ParseTimestamp('2017-04-27 23:40:10, Level: DEBUG');
  my ($cid, $cid_pos, $cid_len) = SOMI::Logs::Parser::ParseCID('2017-04-27 23:40:10, Level: DEBUG, CID: 763476346734, Hello World!');

=head1 DESCRIPTION

Provides interface from perl to NovoScript log parsing functions

=head2 EXPORT

None by default.

=head1 SEE ALSO

http://www.novoscript.ru

=head1 AUTHOR

Evgeny Sabelskiy, <evgeny.sabelskiy@yandex.ru>

=head1 COPYRIGHT AND LICENSE

Copyright (C) 2017 by OOO NovoScript

=cut
