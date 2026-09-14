package SOMI::Content::Type;

use strict;
use warnings;

use overload
  "fallback" => 1,
  '""'       => sub { return shift->to_string; },
  'eq'       => sub { shift->is(shift); },
  'ne'       => sub { !shift->is(shift); };

sub new {
    my $class        = shift;
    my $content_type = shift;

    return undef unless defined($content_type);

    my $self = { _ct => $content_type };

    bless $self, $class;
    return $self;
}

sub _types {
    my $self = shift;

    return $self->{_types} if exists( $self->{_types} );

    $self->{_types} = $self->_parse_content_type( $self->{_ct} );

    return $self->{_types};
}

sub _parse_content_type {
    my $self = shift;
    my $str  = shift;

    my @content_types;

    @content_types = split( /\,/, $str );

    return $self->_parse_type(@content_types);
}

sub _parse_type {
    my $self = shift;

    my $r = [];
    return $r unless @_ && scalar @_;

    foreach my $a (@_) {
        my @v1 = split( ',', lc $a );
        foreach my $b (@v1) {
            if ( length($b) ) {
                my @v2     = split( ';', $b );
                my $v2_len = scalar @v2;
                if ($v2_len) {
                    my $rr = [];

                    my $fparam = $v2[0];
                    $fparam =~ s/^\s+|\s+$//g;
                    my $idx_type_emb = index $fparam, '=';
                    if ( $idx_type_emb > 0 ) {
                        push @{$rr}, substr( $fparam, 0, $idx_type_emb ), { type => substr( $fparam, $idx_type_emb + 1 ) };
                    }
                    else {
                        push @{$rr}, $fparam, {};
                    }
                    foreach ( my $i = 1 ; $i < $v2_len ; $i++ ) {
                        my @v3 = split( '=', $v2[$i] );
                        chomp @v3;
                        if ( scalar(@v3) == 1 ) {
                            $rr->[1]->{ $v3[0] =~ s/^\s+|\s+$//gr } = '';
                        }
                        elsif ( scalar(@v3) == 2 ) {
                            my $v3_v = $v3[1];

                            if ( $v3_v =~ /^\"(.*)\"$/ ) {
                                $v3_v = $1;
                            }
                            $rr->[1]->{ $v3[0] =~ s/^\s+|\s+$//gr } = $v3_v;
                        }
                    }
                    push @{$r}, $rr;
                }
            }
        }
    }
    return $r;
}

sub type {
    my $self = shift;

    my $types = $self->_types;

    return undef unless defined($types) && ref($types) eq 'ARRAY' && scalar( @{$types} );

    return $types->[0]->[0];
}

sub is {
    my $self      = shift;
    my $mime_type = shift;

    return $self->type eq $mime_type;
}

sub to_string {
    my $self = shift;

    my $types = $self->_types;

    return '' unless defined($types) && ref($types) eq 'ARRAY' && scalar( @{$types} );

    my $s = $types->[0]->[0];

    my @k = keys( %{ $types->[0]->[1] } );

    $s .= ';' if scalar(@k);

    for ( my $i = 0 ; $i < scalar(@k) ; $i++ ) {
        my $key   = $k[$i];
        my $value = $types->[0]->[1]->{$key};
        $s .= '; ' if $i;
        $s .= "$key=$value";
    }

    return $s;
}

1;
__END__

=head1 NAME
SOMI::Content::Type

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
