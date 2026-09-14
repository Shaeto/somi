package SOMI::Utils::Config;
use strict;
use warnings;
use v5.10;

use Fcntl qw(:flock SEEK_END);    # import LOCK_* and SEEK_END constants
use SOMI::Utils::SafeWriter;

#### Class Methods ####

sub new {

    # constructor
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

sub load {
    my $class = shift;
    my $path  = shift;
    my $input;

    my $self = {
        _path   => $path,
        _config => {}
    };

    open( $input, "<", $path ) or return;
    unless ( flock( $input, LOCK_EX ) ) {
        close($input);
        warn "Cannot lock config $path: - $!\n";
        return undef;
    }

    while (<$input>) {
        chomp;                 # no newline
        s/^\s+//;              # no leading white
        s/\s+$//;              # no trailing white
        s/^#.*//;              # no comments, check only in start line
        next unless length;    # anything left?
        my ( $var, $value ) = split( /\s*=\s*/, $_, 2 );
        $self->{_config}->{$var} = $value;
    }

    unless ( flock( $input, LOCK_UN ) ) {
        close($input);
        warn "Cannot unlock config $path: - $!\n";
        return undef;
    }

    close($input);

    bless $self, $class;
    return $self;
}

sub write {
    my $class = shift;

    if ( !defined $class->{_config} ) {
        return ( 0, "Unable to write undefined config" );
    }

    my $output = SOMI::Utils::SafeWriter->new( $class->{_path} );
    my ( $res, $msg ) = $output->create();
    if ( !$res ) {
        return ( 0, $msg );
    }

    foreach my $key ( keys %{ $class->{_config} } ) {
        ( $res, $msg ) = $output->write("$key=$class->{_config}->{$key}\n");

        return ( $res, $msg ) unless $res;
    }

    return $output->commit();
}

sub config {
    my $class = shift;
    my $name  = shift;

    # return config hash if no params passed
    return $class->{_config} unless defined $name;

    # replace config if first parameter is HASH
    if ( ref($name) eq 'HASH' ) {
        $class->{_config} = $name;
        return $class;
    }

    # return config value by passed name
    return $class->{_config}->{$name};
}

1;

__END__

=head1 NAME
SOMI::Utils::Config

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
