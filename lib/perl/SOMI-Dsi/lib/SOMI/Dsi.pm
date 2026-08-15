package SOMI::Dsi;

use 5.010001;
use strict;
use warnings;

require Exporter;

our @ISA = qw(Exporter);

# Items to export into callers namespace by default. Note: do not export
# names by default without a very good reason. Use EXPORT_OK instead.
# Do not simply export all your public functions/methods/constants.

# This allows declaration	use SOMI::Dsi ':all';
# If you do not need this, moving things directly into @EXPORT or @EXPORT_OK
# will save memory.
our %EXPORT_TAGS = (
    'all' => [
        qw(

        )
    ]
);

our @EXPORT_OK = ( @{ $EXPORT_TAGS{'all'} } );

our @EXPORT = qw(

);

our $VERSION = '0.01';

require XSLoader;
XSLoader::load( 'SOMI::Dsi', $VERSION );

# Preloaded methods go here.
sub datas {
    my $self = shift;
    my $hash = shift;

    return 0 unless ref($hash) eq "HASH";

    foreach my $key ( keys %{$hash} ) {
        $hash->{$key} = $self->data($key);
    }
    return 1;
}

use SOMI::Dsi::Dataset;
use SOMI::Dsi::StrElement;
use SOMI::Dsi::TagElement;

1;
__END__
# Below is stub documentation for your module. You'd better edit it!

=head1 NAME

SOMI::Dsi - Perl extension for SOMI DSI proprietary format

=head1 SYNOPSIS

  use SOMI::Dsi;

  my $d = new SOMI::Dsi();

  $d->open('test.dsi');

  my $str = $d->data('(0010,0010)');

=head1 DESCRIPTION

Provides interface from perl to NovoScript proprietary DSI binary storage

=head2 EXPORT

None by default.


=head1 SEE ALSO

Mention other useful documentation such as the documentation of
related modules or operating system documentation (such as man pages
in UNIX), or any relevant external documentation such as RFCs or
standards.

If you have a mailing list set up for your module, mention it here.

If you have a web site set up for your module, mention it here.

=head1 AUTHOR

Evgeny Sabelskiy, E<lt>evgeny.sabelskiy@novoscript.ruE<gt>

=head1 COPYRIGHT AND LICENSE

Copyright (C) 2012 by OOO NovoScript

=cut
