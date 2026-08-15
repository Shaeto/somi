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
