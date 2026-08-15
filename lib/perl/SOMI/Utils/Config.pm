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
