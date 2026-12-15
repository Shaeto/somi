package genutils;

use strict;
use warnings;

sub new {
    my $class = shift;
    my $entry = shift;

    my $self = { _entry => $entry };

    bless $self, ref($class) || $class;

    return $self;
}

sub get_property_type {
    my $self = shift;
    my $prop = shift;

    my $class  = $prop->{class}  // '';
    my $format = $prop->{format} // '';
    my $type   = $prop->{type}   // '';

    if (ref($type) eq 'ARRAY') {
        foreach (@$type) {
            if ($_ ne 'null') {
                $type = $_;
                last;
            }
        }
    }

    if ( $type eq 'string' ) {
        if ( exists( $prop->{enum} ) ) {
            return ( 'scalar', 'string', 'enum', $class );
        }

        if ( defined($format) && $format eq 'uint64' ) {
            return ( 'scalar', 'string', 'uint64', $class );
        }

        if ( defined($format) && $format eq 'int64' ) {
            return ( 'scalar', 'string', 'int64', $class );
        }

        if ( defined($format) && $format eq 'date-time' ) {
            return ( 'scalar', 'string', 'datetime', $class );
        }
        return ( 'scalar', 'string', $class, $class );
    }
    elsif ( $type eq 'integer' ) {
        my ( $min, $min_ex, $max, $max_ex ) =
          ( $prop->{minimum}, $prop->{exclusiveMinimum}, $prop->{maximum}, $prop->{exclusiveMaximum} );

        if ( defined($format) && $format eq 'uint64' ) {
            return ( 'scalar', 'integer', 'uint64', $class );
        }

        if ( defined($format) && $format eq 'time-stamp' ) {
            return ( 'scalar', 'integer', 'timestamp', $class );
        }

        if ( defined($format) && $format eq 'int64' ) {
            return ( 'scalar', 'integer', 'int64', $class );
        }

        if ( ( defined($min) && $min >= 0 ) || ( defined($min_ex) && $min_ex >= 0 ) ) {
            return ( 'scalar', 'integer', 'unsigned', $class );
        }

        return ( 'scalar', 'integer', $class, $class );
    }
    elsif ( $type eq 'number' ) {
        return ( 'scalar', 'number', '', $class );
    }
    elsif ( $type eq 'boolean' ) {
        return ( 'scalar', 'boolean', '', $class );
    }
    elsif ( $type eq 'array' ) {
        my ( $form_, $type_, $subtype_, $class_ ) = $self->get_property_type( $prop->{items} );
        return ( 'array', $type_, $subtype_, $class_ );
    }
    elsif ( $type eq 'object' ) {
        return ( 'map', 'string',  'string-array', $class ) if ( $class eq 'map-of-string-array' );
        return ( 'map', 'string',  'string-set',   $class ) if ( $class eq 'map-of-string-set' );
        return ( 'map', 'integer', 'string-set',   $class ) if ( $class eq 'map-of-integer-string-set' );

        return ( 'map', $class, '', $class ) if length $class;

        return ( 'map', 'string', '', $class );
    }

    return ( undef, undef, undef, undef );
}

sub get_property_cpp_type {
    my $self    = shift;
    my $pn      = shift;
    my $form    = shift;
    my $type    = shift;
    my $subtype = shift;
    my $class   = shift;

    if ( $form eq 'scalar' ) {

        # если явно указан класс
        return $class if defined($class) && length($class);

        if ( $type eq 'string' ) {
            if ( $subtype eq 'enum' ) {
                $type = ( $self->{_entry} ? $self->{_entry} . '::' : '' ) . $self->get_property_enum_type_name($pn);
            }
            elsif ( $subtype eq 'datetime' ) {
                $type = 'std::time_t';
            }
            elsif ( $subtype eq 'uint64' ) {
                $type = 'uint64_t';
            }
            elsif ( $subtype eq 'int64' ) {
                $type = 'int64_t';
            }
            elsif ( length($subtype) ) {
                $type = $subtype;
            }
            else {
                $type = 'std::string';
            }
        }
        elsif ( $type eq 'integer' ) {
            if ( $subtype eq 'unsigned' ) {
                $type = 'uint32_t';
            }
            elsif ( $subtype eq 'uint64' ) {
                $type = 'uint64_t';
            }
            elsif ( $subtype eq 'int64' ) {
                $type = 'int64_t';
            }
            elsif ( $subtype eq 'timestamp' ) {
                $type = 'std::time_t';
            }
            elsif ( length($subtype) ) {
                $type = $subtype;
            }
            else {
                $type = 'int32_t';
            }
        }
        elsif ( $type eq 'boolean' ) {
            $type = 'bool';
        }
        elsif ( $type eq 'number' ) {
            $type = 'double';
        }
    }
    elsif ( $form eq 'array' ) {
        my $type_ = $self->get_property_cpp_type( $pn, 'scalar', $type, $subtype );
        $type = 'std::vector<' . $type_ . '>';
    }
    elsif ( $form eq 'map' ) {
        if ( $type eq 'string' ) {
            my $key_type = 'std::string';

            if ( $subtype eq 'string' ) {
                $type = 'std::unordered_map<' . $key_type . ', std::string>';
            }
            elsif ( $subtype eq 'string-array' ) {
                $type = 'std::unordered_map<' . $key_type . ', std::vector<std::string>>';
            }
            elsif ( $subtype eq 'string-set' ) {
                $type = 'std::unordered_map<' . $key_type . ', std::set<std::string>>';
            }
            else {
                $type = 'std::unordered_map<' . $key_type . ', int32_t>';
            }
        }
        elsif ( $type eq 'integer' ) {
            my $key_type = 'int32_t';

            if ( $subtype eq 'string' ) {
                $type = 'std::unordered_map<' . $key_type . ', std::string>';
            }
            elsif ( $subtype eq 'string-array' ) {
                $type = 'std::unordered_map<' . $key_type . ', std::vector<std::string>>';
            }
            elsif ( $subtype eq 'string-set' ) {
                $type = 'std::unordered_map<' . $key_type . ', std::set<std::string>>';
            }
            else {
                $type = 'std::unordered_map<' . $key_type . ', int32_t>';
            }
        }
        else {
            # return $type as is
        }
    }
    return $type;
}

sub build_conds_ {
    my $self    = shift;
    my $prop    = shift;
    my $pn      = shift;
    my $form    = shift;
    my $type    = shift;
    my $subtype = shift;
    my $varname = shift;

    my $cond = '';

    $varname = $self->get_property_name($pn) unless defined($varname) && length($varname);

    if ( $form eq 'scalar' ) {
        if ( $type eq 'string' ) {

            my ( $const, $minLength, $maxLength ) = ( $prop->{const}, $prop->{minLength}, $prop->{maxLength} );
            my @conds;
            if ( defined($const) ) {
                push @conds, "$varname != \"$const\"";
            }
            if ( defined($minLength) || defined($maxLength) ) {
                my $cc = '';
                if ($minLength) {
                    $cc .= "($varname.length() < $minLength)";
                }
                if ($maxLength) {
                    $cc .= ' || ' if length($cc);
                    $cc .= "($varname.length() > $maxLength)";
                }
                push @conds, "$cc";
            }
            foreach my $c (@conds) {
                $cond .= ' || ' if length($cond);
                $cond .= $c;
            }
        }
        elsif ( $type eq 'integer' || $type eq 'number' ) {
            my ( $const, $minimum, $minimum_ex, $maximum, $maximum_ex ) =
              ( $prop->{const}, $prop->{minimum}, $prop->{exclusiveMinimum}, $prop->{maximum}, $prop->{exclusiveMaximum} );
            my $is_large    = index( $subtype, '64' ) >= 0;
            my $is_unsigned = index( $subtype, 'u' ) == 0;
            my @conds;
            if ( defined($const) ) {
                push @conds, "$varname != $const";
            }
            if ( defined($minimum) || defined($minimum_ex) || defined($maximum) || defined($maximum_ex) ) {
                my $cc = '';
                if ( defined($minimum) ) {
                    if ( $minimum > 0 || !$is_unsigned ) {
                        $cc .= "($varname < $minimum" . ( $is_large ? 'LL' : '' ) . ")";
                    }
                }
                elsif ( defined($minimum_ex) ) {
                    if ( $minimum_ex > -1 || !$is_unsigned ) {
                        $cc .= "($varname <= $minimum_ex" . ( $is_large ? 'LL' : '' ) . ")";
                    }
                }
                if ( defined($maximum) ) {
                    $cc .= ' || ' if length($cc);
                    $cc .= "($varname > $maximum" . ( $is_large ? 'LL' : '' ) . ")";
                }
                elsif ( defined($maximum_ex) ) {
                    $cc .= ' || ' if length($cc);
                    $cc .= "($varname >= $maximum_ex" . ( $is_large ? 'LL' : '' ) . ")";
                }
                push( @conds, "$cc" ) if length($cc);
            }
            foreach my $c (@conds) {
                $cond .= ' || ' if length($cond);
                $cond .= $c;
            }
        }
    }
    elsif ( $form eq 'array' ) {
        my ( $minItems, $maxItems ) = ( $prop->{minItems}, $prop->{maxItems} );
        my @conds;

        push @conds, "$varname.size() < $minItems" if defined($minItems) && length($minItems);
        push @conds, "$varname.size() > $maxItems" if defined($maxItems) && length($maxItems);

        foreach my $c (@conds) {
            $cond .= ' || ' if length($cond);
            $cond .= $c;
        }
    }
    elsif ( $form eq 'map' ) {
    }

    return $cond;
}

sub validate_property_ofcond {
    my $self    = shift;
    my $props   = shift;
    my $pn      = shift;
    my $form    = shift;
    my $type    = shift;
    my $subtype = shift;
    my $varname = shift;

    my $r = '';

    my $cond = '';
    my ( $anyOf, $allOf ) = ( $props->{$pn}->{anyOf}, $props->{$pn}->{allOf} );

    if ( defined($anyOf) ) {
        foreach my $of (@$anyOf) {
            my $cc = $self->build_conds_( $of, $pn, $type, $subtype, $varname );
            if ( length($cc) ) {
                $cond .= ' || ' if length($cond);
                $cond .= "($cc)";
            }
        }
    }
    elsif ( defined($allOf) ) {
        foreach my $of (@$anyOf) {
            my $cc = $self->build_conds_( $of, $pn, $type, $subtype, $varname );
            if ( length($cc) ) {
                $cond .= ' && ' if length($cond);
                $cond .= "($cc)";
            }
        }
    }
    else {
        $cond = $self->build_conds_( $props->{$pn}, $pn, $form, $type, $subtype, $varname );
    }

    if ( length($cond) ) {
        $r .= <<END;
if ($cond)
    return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "$cond");
END
    }

    return $r;
}

sub get_property_enum_type_name {
    my $self = shift;
    my $pn   = shift;

    while ( $pn =~ /-(.)/g ) {
        substr( $pn, $-[0], $+[0] - $-[0] ) = uc($1);
    }

    return ucfirst $pn;
}

sub get_property_enum_name {
    my $self = shift;
    my $en   = shift;

    if ( index( $en, 'urn:' ) == 0 ) {
        my @a = split( ':', $en );
        $en = join '', map { ucfirst } @a;
    }

    return 'k' . ( ucfirst($en) =~ s/-/_/gr );
}

sub get_property_name {
    my $self = shift;
    my $pn   = shift;

    while ( $pn =~ /-(.)/g ) {
        substr( $pn, $-[0], $+[0] - $-[0] ) = uc($1);
    }

    return lcfirst $pn;
}

sub get_method_name {
    my $self = shift;
    my $pn   = shift;

    while ( $pn =~ /[_\-](.)/g ) {
        substr( $pn, $-[0], $+[0] - $-[0] ) = uc($1);
    }

    return lcfirst $pn;
}

# returns tripple (readAllowed, writeAllowed, createAllowed)
sub getPropertyPermissions {
    my $self = shift;
    my $prop = shift;

    return ( 1, 1, 1 )
      if ( !exists( $prop->{readAllowed} ) && !exists( $prop->{writeAllowed} ) && !exists( $prop->{createAllowed} ) );
    my ( $readAllowed, $writeAllowed, $createAllowed ) = ( 0, 0, 0 );

    if ( $prop->{readAllowed} ) {
        $readAllowed = 1;
    }

    if ( $prop->{writeAllowed} ) {
        $writeAllowed = 1;
    }

    if ( $prop->{createAllowed} ) {
        $createAllowed = 1;
    }

    return ( $readAllowed, $writeAllowed, $createAllowed );
}

1;
__END__

=head1 NAME
genutils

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
