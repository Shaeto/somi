package SOMI::Utils::SafeWriter;

use strict;
use warnings;

use File::Copy;
use File::Temp qw/ tempfile /;

use SOMI::Const;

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

sub _tempfile {
    my $self   = shift;
    my $create = shift;

    my $r = $self->{_tempfile};

    if ( defined($r) ) {
        return ( $r->[0], $r->[1] );
    }
    else {
        return ( undef, undef ) unless $create;
    }

    my ( $fh, $filename ) = tempfile( "swtempXXXXX", UNLINK => 0, DIR => SOMI::Const::TMP_PATH );
    return ( undef, undef ) unless defined($fh);

    $r = [ $fh, $filename ];
    $self->{_tempfile} = $r;

    return ( $r->[0], $r->[1] );
}

sub _close {
    my $self   = shift;
    my $remove = shift;

    my $close_msg;

    my ( $fh, $filename ) = $self->_tempfile;
    if ( defined($fh) ) {
        close($fh) or $close_msg = "Failed to close temporary file \"" . $filename . ": $!";

        if ($remove) {
            unlink($filename) if defined($filename) && -f $filename;
        }
    }
    delete $self->{_tempfile};

    return ( 0, $close_msg ) if defined($close_msg);

    return ( 1, undef );
}

sub create {
    my $self = shift;

    # destroy previous temporary file if exists
    $self->_close(1);

    my ( $fh, $filename ) = $self->_tempfile(1);

    return ( 0, "Failed to create temporary file \"$filename\": $!" ) unless defined($fh);
    binmode($fh) if ( $self->{_config}->{binary} || 0 );

    return ( 1, undef );
}

sub write {
    my $self = shift;

    my ( $fh, $filename ) = $self->_tempfile;
    return ( 0, "Call create method before write" ) unless defined($fh);

    my $r = print $fh @_;

    return ( 0, "Failed to write data to temporary file \"$filename\": $!" ) unless $r;

    return ( 1, undef );
}

sub commit {
    my $self = shift;

    my ( $fh, $filename ) = $self->_tempfile;
    return ( 0, "Call create method before write" ) unless defined($fh);

    my ( $status, $msg ) = $self->_close(0);

    return ( 0, $msg ) unless $status;

    return ( 0, "Temporary file \"$filename\" does not exist!" ) unless -f $filename;

    return ( 0, "Failed to move source file \"$filename\" to destination \"" . $self->{_path} . "\"" )
      unless move( $filename, $self->{_path} );

    return ( 1, undef );
}

# destructor
sub DESTROY {
    shift->_close(1);
}

1;
__END__

=head1 NAME
SOMI::Utils::SafeWriter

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
