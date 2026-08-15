package genutils;

use strict;
use warnings;

use Scalar::Util qw(looks_like_number);

sub new {
    my $class = shift;
    my $entry = shift;

    my $self = { _entry => $entry };

    bless $self, ref($class) || $class;

    return $self;
}

# преобразование структуры данных из языка perl в js
sub perl_to_js {
    my $self = shift;
    my $v    = shift;
    return _perl_to_js($v);
}

sub _perl_to_js {
    my $v = shift;

    my $s = '';

    my $r = ref($v);

    if ( !$r || ( $r eq 'SCALAR' ) ) {
        if ( looks_like_number($v) ) {
            $s .= $v;
        }
        else {
            $s .= '"' . $v . '"';
        }
    }
    elsif ( $r eq 'HASH' ) {
        $s .= '{';
        my @a = keys %$v;
        for ( my $i = 0 ; $i < scalar(@a) ; $i++ ) {
            $s .= ',' if $i;
            $s .= '"' . $a[$i] . '":' . _perl_to_js( $v->{ $a[$i] } );
        }
        $s .= '}';
    }
    elsif ( $r eq 'ARRAY' ) {
        $s .= '[';
        for ( my $i = 0 ; $i < scalar(@$v) ; $i++ ) {
            $s .= ',' if $i;
            $s .= _perl_to_js( $v->[$i] );
        }
        $s .= ']';
    }

    return $s;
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
