package SOMI::Workflow::Blocks;

use strict;
use warnings;

use File::Find;

use SOMI::Const;
use SOMI::Workflow::Block;

#### Class Methods ####

sub new {

    # constructor
    my $class  = shift;
    my $params = shift || {};

    my $path = $params->{path} || SOMI::Const::WORKFLOW_BLOCKS_PATH;

    my $self = {
        _paths  => [$path],
        _blocks => {
            _array => [],
            _hash  => {}
        }
    };

    bless $self, $class;

    return undef unless $self->load_blocks( $params->{error} );

    return $self;
}

sub load_blocks {
    my $self  = shift;
    my $error = shift;

    find(
        {
            wanted => sub {
                if ( $_ ne '.' && $_ ne '..' && $_ =~ /\.block\.lua$/ && -f $_ ) {
                    my $block_file_name = $_;
                    my ( $block, $msg ) = SOMI::Workflow::Block->load( { file => $block_file_name } );
                    if ( defined($block) ) {
                        push @{ $self->{_blocks}->{_array} }, $block;
                        $self->{_blocks}->{_hash}->{ $block->id } = $block;
                    }
                    else {
                        $error->( $block_file_name, $msg ) if ( ref($error) eq 'CODE' );
                    }
                }
            }
        },
        @{ $self->{_paths} }
    );

    1;
}

# number of available blocks
sub num {
    my $self = shift;

    return scalar( @{ $self->{_blocks}->{_array} } );
}

# params is a scalar (index in array of blocks) or hash containing the block 'id'
sub block {
    my $self   = shift;
    my $params = shift;

    return undef unless defined($params);

    my $block;

    if ( ref($params) eq 'HASH' ) {
        return undef unless exist( $params->{id} ) && length( $params->{id} );
        $block = $self->{_blocks}->{_hash}->{ $params->{id} };
    }
    else {
        return undef if ( $params < 0 ) || $params >= scalar( @{ $self->{_blocks}->{_array} } );
        $block = $self->{_blocks}->{_array}->[$params];
    }

    return $block;
}

1;
__END__

=head1 NAME
SOMI::Workflow::Blocks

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
