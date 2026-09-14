package SOMI::Workflow::Block;

use strict;
use warnings;

use YAML;

#### Class Methods ####

sub load {

    # constructor
    my $class  = shift;
    my $params = shift || {};

    my $file = $params->{file};

    return ( undef, 'Block file path is undefined' ) unless defined($file) && length($file);

    my $self = { _file => $file };

    my $yaml_schema;

    open( my $fh, '<:encoding(UTF-8)', $file ) or return ( undef, "Can't open '$file' for reading: $!" );
    while (<$fh>) {
        if ( index( $_, '--[[' ) == 0 ) {
            while (<$fh>) {
                if ( index( $_, '--]]' ) == 0 ) {
                    last;
                }
                $yaml_schema .= $_;
            }
            last;
        }
    }
    close($fh);

    my $schema = YAML::Load($yaml_schema);

    $self->{_schema} = $schema;

    bless $self, $class;

    return ( $self, undef );
}

sub id {
    my $self = shift;

    return $self->{_schema}->{id};
}

sub schema {
    my $self = shift;

    return $self->{_schema};
}

1;
__END__

=head1 NAME
SOMI::Workflow::Block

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
