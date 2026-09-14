package SOMI::View::Utils;

use strict;
use warnings;

use HTML::Entities;

# render HTML selection control
sub variable_select {
    my $name     = shift;    # <select> name
    my $id       = shift;    # <select> id
    my $attrs    = shift;    # css classes, scalar
    my $variants = shift;    # ref to array of select option variants
    my $current  = shift;    # current value: if scalar select is single or multiple if ref to array
    my $names    = shift;    # reference to sub converting value to name (can be undef)

    $current = $variants->[0] unless defined($current);

    my $s = '<select';
    $s .= " name=\"$name\"" if defined($name);
    $s .= " id=\"$id\""     if defined($id);
    $s .= " $attrs"         if defined($attrs)   && length($attrs);
    $s .= ' multiple'       if defined($current) && ref($current) eq 'ARRAY';
    $s .= '>';

    my @add;

    if ( defined($current) ) {
        if ( ref($current) eq 'ARRAY' ) {
            foreach my $cval ( @{$current} ) {
                my $addit = 1;
                foreach my $val ( @{$variants} ) {
                    if ( $val eq $cval ) {
                        $addit = 0;
                        last;
                    }
                }
                push( @add, $cval ) if $addit;
            }
        }
        else {
            my $addit = 1;
            foreach my $val ( @{$variants} ) {
                if ( $val eq $current ) {
                    $addit = 0;
                    last;
                }
            }
            push( @add, $current ) if $addit;
        }
    }

    my @items;

    for ( my $index = 0 ; $index < scalar( @{$variants} ) ; $index++ ) {
        my $val = $variants->[$index];
        my ( $val_name, $val_group );

        if ( defined($names) ) {
            if ( ref($names) eq 'CODE' ) {
                $val_name = $names->($val);
                if ( ref($val_name) eq 'ARRAY' ) {
                    $val_group = $val_name->[1];
                    $val_name  = $val_name->[0];
                }
            }
            elsif ( ref($names) eq 'ARRAY' ) {
                $val_name = $names->[$index] if $index < scalar( @{$names} );
            }
        }
        $val_name = $val unless defined($val_name);

        if ( scalar(@add) ) {
            for ( my $cindex = 0 ; $cindex < scalar(@add) ; $cindex++ ) {
                my $add_now;
                my $cval = $add[$cindex];
                if ( $cindex =~ /^[-+]?[0-9]*\.?[0-9]+$/ && $val =~ /^[-+]?[0-9]*\.?[0-9]+$/ ) {
                    $add_now = 1 if $cval < $val;
                }
                else {
                    $add_now = 1 if $cval lt $val;
                }
                if ($add_now) {
                    my ( $cur_name, $cur_group );

                    if ( defined($names) && ref($names) eq 'CODE' ) {
                        $cur_name = $names->($cval);
                        if ( ref($cur_name) eq 'ARRAY' ) {
                            $cur_group = $cur_name->[1];
                            $cur_name  = $cur_name->[0];
                        }
                    }
                    $cur_name = $cval unless defined($cur_name);

                    push @items, { value => $cval, name => $cur_name, group => $cur_group, selected => 1 };
                    splice( @add, $cindex, 1 );
                    $cindex--;
                }
            }
        }

        my $selected = 0;
        if ( defined($current) ) {
            if ( ref($current) eq 'ARRAY' ) {
                foreach my $cval ( @{$current} ) {
                    if ( $cval eq $val ) {
                        $selected = 1;
                        last;
                    }
                }
            }
            else {
                $selected = $current eq $val;
            }
        }
        push @items, { value => $val, name => $val_name, group => $val_group, selected => $selected };
    }

    if ( scalar(@add) ) {
        for ( my $cindex = 0 ; $cindex < scalar(@add) ; $cindex++ ) {
            my ( $cur_name, $cur_group );
            my $cval = $add[$cindex];

            if ( defined($names) && ref($names) eq 'CODE' ) {
                $cur_name = $names->($cval);
                if ( ref($cur_name) eq 'ARRAY' ) {
                    $cur_group = $cur_name->[1];
                    $cur_name  = $cur_name->[0];
                }
            }
            $cur_name = $cval unless defined($cur_name);
            push @items, { value => $cval, name => $cur_name, group => $cur_group, selected => 1 };
        }
    }

    # sort by group
    my %gitems;
    foreach my $i (@items) {
        my $group = $i->{group} || '';
        $gitems{$group} = [] unless exists $gitems{$group};
        push @{ $gitems{$group} }, $i;
    }

    # output
    foreach my $group ( sort keys %gitems ) {
        if ( length($group) ) {
            $s .= "<optgroup label=\"" . HTML::Entities::encode($group) . "\">";
        }
        foreach my $i ( @{ $gitems{$group} } ) {
            $s .=
                '<option value="'
              . HTML::Entities::encode( $i->{value} ) . '"'
              . ( $i->{selected} ? ' selected' : '' ) . '>'
              . HTML::Entities::encode( $i->{name} )
              . '</option>';
        }
        if ( length($group) ) {
            $s .= "</optgroup>";
        }
    }
    $s .= '</select>';

    return $s;
}

# render HTML input control
sub variable_input {
    my $name    = shift;    # <input> name
    my $id      = shift;    # <input> id
    my $current = shift;    # current value
    my $size    = shift;    # <input> size, may be udefined
    my $maxlen  = shift;    # <input> max length, may be undefined
    my $attrs   = shift;    # css classes, scalar

    my $s = '<input';
    $s .= " type=\"text\"";
    $s .= " name=\"$name\""                                     if defined($name);
    $s .= " id=\"$id\""                                         if defined($id);
    $s .= " size=$size"                                         if defined($size)   && length($size);
    $s .= " maxlength=$maxlen"                                  if defined($maxlen) && length($maxlen);
    $s .= " $attrs"                                             if defined($attrs)  && length($attrs);
    $s .= " value=\"" . HTML::Entities::encode($current) . "\"" if defined($current);
    $s .= '>';

    return $s;
}

1;
__END__

=head1 NAME
SOMI::View::Utils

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
