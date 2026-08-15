package SOMI::Utils::Path;

use strict;
use warnings;

use utf8;
use URI::Escape;
use Exporter ();

use vars qw($VERSION @ISA @EXPORT @EXPORT_OK);

$VERSION   = '1.00';
@ISA       = qw(Exporter);
@EXPORT    = qw();
@EXPORT_OK = qw(remove_tree encode_name decode_name);

sub remove_tree {
    my $path = shift;

    $path =~ s/\\{2,}/\\/g;
    $path =~ s/\\+$//g;

    return 0 unless length($path);

    return 1 unless -e $path;
    return unlink($path) if -f $path;

    return 0 unless -d $path;

    opendir( my $dh, $path ) || return ( 0, "Can't open $path: $!" );
    while ( readdir $dh ) {
        next if $_ eq '.' || $_ eq '..';
        SOMI::Utils::Path::remove_tree("$path/$_");
    }
    closedir $dh;
    return rmdir $path;
}

sub encode_name {
    return URI::Escape::uri_escape_utf8(@_);
}

sub decode_name {
    my $s = URI::Escape::uri_unescape(@_);
    utf8::decode($s);
    return $s;
}

1;
__END__

=head1 NAME
SOMI::Utils::Path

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
