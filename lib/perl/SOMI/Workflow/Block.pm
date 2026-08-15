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
