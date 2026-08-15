package SOMI::Stream;

use strict;
use warnings;

#### Class Methods ####

# constructor
sub new {
    my $class  = shift;
    my $path   = shift;
    my $config = shift;

    $config = {} unless defined $config && ref($config) eq 'HASH';

    my $self = {
        _path   => $path,
        _config => $config
    };

    bless $self, $class;
    return $self;
}

sub _close {
    my $self = shift;

    if ( exists( $self->{_fh} ) ) {
        close( $self->{_fh} );

        delete $self->{_fh};
    }

    return 1;
}

sub url {
    return shift->{_path};
}

sub close {
    return shift->_close;
}

# open stream
sub open {
    my $self   = shift;
    my $params = shift || {};

    $self->_close;

    if ( index( $self->url, 'file:///' ) == 0 ) {

        my $file_path = substr( $self->url, 7 );
        my $encoding  = 'raw';

        $encoding = 'encoding(UTF-8)' if ( exists( $params->{'utf8'} ) );

        open( my $fh, ( ( exists( $params->{mode} ) && $params->{mode} eq 'write' ) ? '>' : '<' ) . ":$encoding", $file_path )
          or return ( undef, "Failed to open file $file_path" );

        $self->{_fh} = $fh;

        return ( 1, 'OK' );
    }
    return ( undef, 'Unsupported url ' . $self->url );
}

sub eof {
    my $self = shift;

    if ( exists( $self->{_fh} ) ) {
        return eof( $self->{_fh} );
    }

    # unknown stream is always eof
    return 1;
}

# read $len bytes from the stream
# return a reference to scalar !!! and len
sub read {
    my $self = shift;
    my $len  = shift;

    if ( exists( $self->{_fh} ) ) {
        my $data;

        my $bytes_read = read( $self->{_fh}, $data, $len );

        return ( \$data, $bytes_read );
    }

    return ( undef, 0 );
}

# read a line
sub readline {
    my $self = shift;

    if ( exists( $self->{_fh} ) ) {
        my $line = readline( $self->{_fh} );

        return $line;
    }

    return undef;
}

sub write {
    my $self = shift;
    my $data = shift;

    if ( exists( $self->{_fh} ) ) {

        my $fh = $self->{_fh};

        if ( ref($data) eq 'SCALAR' ) {
            print $fh $$data;
            return ( 1, length($$data) );
        }

        print $fh $data;
        return ( 1, length($data) );
    }

    return ( undef, 0 );
}

# (try to) remove a data object
sub unlink {
    my $self = shift;

    $self->_close;

    if ( index( $self->url, 'file:///' ) == 0 ) {

        my $file_path = substr( $self->url, 7 );

        if ( -f $file_path ) {
            if ( !unlink($file_path) ) {
                return ( 0, "Could not unlink $file_path: $!" );
            }
        }
    }
    return ( 1, 'OK' );
}

# destructor
sub DESTROY {
    shift->_close(1);

}

1;
__END__

=head1 NAME
SOMI::Stream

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
