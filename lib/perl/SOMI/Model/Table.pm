package SOMI::Model::Table;

use strict;
use warnings;

use Text::CSV;

#### Class Methods ####

sub new {

    # constructor
    my $class = shift;
    my $path  = shift;

    my $self = {
        _table_path => $path,
        _table_data => undef
    };
    bless $self, ref($class) || $class;

    return $self;
}

sub _load {
    my $self = shift;
    my $path = $self->{_table_path};
    return undef unless defined $path && length $path && -f $path;

    my @rows;

    my $csv = Text::CSV->new( { binary => 1 } );

    open my $fh, "<:encoding(utf8)", $path or return undef;

    while ( my $row = $csv->getline($fh) ) {
        push @rows, $row;
    }

    $self->{_table_data} = \@rows;

    return $self;
}

sub save_stream {
    my $self  = shift;
    my $bytes = shift;

    my $rows;

    my $csv = Text::CSV->new( { binary => 1 } );

    open my $fh, "<:encoding(utf8)", \$bytes or return undef;

    while ( my $row = $csv->getline($fh) ) {
        push @{$rows}, $row;
    }

    return $self->save($rows);
}

sub save {
    my $self = shift;
    my $data = shift;

    my $path = $self->{_table_path};
    return undef unless defined $path && length $path;

    open my $fh, '>:encoding(utf8)', $path or return undef;
    if ( ref($data) eq 'ARRAY' ) {
        my $csv = Text::CSV->new( { binary => 1, eol => $/ } ) or return undef;
        foreach ( @{$data} ) {
            $csv->print( $fh, $_ );
        }
    }
    else {
        print $fh $data;
    }
    $self->{_table_data} = undef;
    return $self;
}

# return number of rows
sub num {
    my $self = shift;
    $self->_load() unless defined $self->{_table_data};
    return scalar @{ $self->{_table_data} };
}

# get CSV as string
sub csv {
    my $self   = shift;
    my $params = shift;

    my $r = $self->rows($params);

    return undef unless $r;

    my $res = '';
    open my $fh, '>', \$res or return undef;
    my $csv = Text::CSV->new( { binary => 1, eol => $/ } ) or return undef;
    foreach ( @{$r} ) {
        $csv->print( $fh, $_ );
    }

    return $res;
}

# get array of rows
sub rows {
    my $self = shift;

    $self->_load() unless $self->{_table_data};

    my $params = shift;

    my $start = 0;
    my $limit = -1;
    my $text  = undef;

    if ( defined($params) && exists( $params->{start} ) ) {
        $start = $params->{start};
    }
    if ( defined($params) && exists( $params->{limit} ) ) {
        $limit = $params->{limit};
    }
    if ( defined($params) && exists( $params->{text} ) ) {
        $text = $params->{text};
    }

    if ( $start > 0 || defined($text) || $limit >= 0 ) {
        my @r    = @{ $self->{_table_data} };
        my $rows = [];
        my $last = scalar @r;
        if ( $limit >= 0 && $last - $start > $limit ) {
            $last = $start + $limit;
        }
        for ( my $n = $start ; $n < $last ; $n++ ) {
            if ( defined $text ) {
                foreach ( @{ $r[$n] } ) {
                    if ( index( lc($_), lc($text) ) != -1 ) {
                        push @{$rows}, $r[$n];
                        last;
                    }
                }
            }
            else {
                push @{$rows}, $r[$n];
            }
        }
        return $rows;
    }

    return $self->{_table_data};
}

1;

__END__

=head1 NAME
SOMI::Model::Table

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
