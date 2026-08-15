package SOMI::Utils::File;

use strict;
use warnings;

# read and return content of the text file
sub get_text {
    my $path = shift;

    return undef unless -f $path;

    open( my $fh, "<:encoding(UTF-8)", $path ) or return undef;

    my $text;

    while ( my $row = <$fh> ) {
        $text .= $row;
    }
    close($fh);

    return $text;
}

# read and return content of the binary file
sub get_binary {
    my $path = shift;

    return undef unless -f $path;

    open( my $fh, '<:raw', $path ) or return undef;

    my $data;

    while (1) {
        my $bytes_read = read $fh, my $bytes, 65536;
        $data .= $bytes if defined($bytes) && $bytes_read;

        last if $bytes_read < 65536;
    }
    close($fh);

    return $data;
}

# read and return content of the text file as an reference to array of strings (chomped)
sub get_lines {
    my $path = shift;

    return undef unless -f $path;

    open( my $fh, "<:encoding(UTF-8)", $path ) or return undef;

    my @lines;

    while ( my $row = <$fh> ) {
        chomp $row;
        push @lines, $row;
    }
    close($fh);

    return \@lines;
}

1;
__END__

=head1 NAME
SOMI::Utils::File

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
