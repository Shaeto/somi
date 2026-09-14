package SOMI::Model::Tables;

use strict;
use warnings;

use File::Find;
use SOMI::Const;
use SOMI::Model::Table;
use Digest::SHA  qw(sha256_hex);
use Scalar::Util qw(looks_like_number);

#### Class Methods ####

sub new {

    # constructor
    my $class  = shift;
    my $params = shift;

    my $self = {
        _table_path   => SOMI::Const::TABLE_PATH,
        _table_names  => undef,
        _table_hashes => undef
    };

    if ( defined($params) && exists( $params->{table_path} ) ) {
        $self->{_table_path} = $params->{table_path};
    }

    bless $self, $class;

    $self->_load_tables;

    return $self;
}

# load list of tables
sub _load_tables {
    my $self = shift;

    if ( !( -d $self->{_table_path} ) ) {
        mkdir( $self->{_table_path} );
    }

    my $hashes = {};
    if ( -d $self->{_table_path} ) {
        find(
            {
                wanted => sub { $hashes->{ sha256_hex($1) } = $1 if (/(.+)\.csv$/); }
            },
            $self->{_table_path}
        );
    }

    $self->{_table_hashes} = $hashes;
    my @names = sort( values( %{$hashes} ) );
    $self->{_table_names} = \@names;
}

# get number of tables
sub num {
    my $self = shift;

    return 0 unless $self->{_table_names};

    return scalar( @{ $self->{_table_names} } );
}

# get name of the table by index
sub name {
    my $self  = shift;
    my $index = shift;

    return undef unless defined $index;

    return $self->{_table_names}->[$index] if looks_like_number($index) && $index >= 0 && $index < $self->num;

    return $self->{_table_hashes}->{$index};
}

# get hash of the table by name
sub hash {
    my $self = shift;
    my $name = shift;
    $name = $1 if $name =~ (/(.+)\.csv$/);

    my $res = sha256_hex($name);

    return undef unless exists $self->{_table_hashes}->{$res};

    return $res;
}

# get table class SOMI::Model::Table by name
sub table {
    my $self = shift;
    my $name = shift;
    return undef unless defined $name;

    $name = $1 if $name =~ (/(.+)\.csv$/);

    return undef unless defined($name) && length($name);

    return SOMI::Model::Table->new( $self->{_table_path} . '/' . $name . '.csv' );
}

# remove table by index
sub remove {
    my $self = shift;
    my $name = shift;
    $name = $1 if $name =~ (/(.+)\.csv$/);

    if ( defined($name) && length($name) ) {
        my $path = $self->{_table_path} . '/' . $name . '.csv';
        unlink $path if -f $path;
        $self->_load_tables();
    }
}

# create new table by name
sub create {
    my $self = shift;
    my $name = shift;
    $name = $1 if $name =~ (/(.+)\.csv$/);
    my $hash = sha256_hex($name);
    return undef if exists $self->{_table_hashes}->{$hash};

    $self->{_table_hashes}->{$hash} = $name;
    my @names = sort( values( %{ $self->{_table_hashes} } ) );
    $self->{_table_names} = \@names;

    return $name;
}

1;
__END__

=head1 NAME
SOMI::Model::Tables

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
