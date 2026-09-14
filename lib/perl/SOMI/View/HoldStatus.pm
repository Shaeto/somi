package SOMI::View::HoldStatus;

use strict;
use warnings;

my %fields = ( '0' => 'no', '1' => 'yes' );

sub dropdown {
    my $select = shift;
    my $name   = shift;
    my $class  = shift;

    $select = '1' if defined($select) && $select eq '2';

    my $q = "<select";
    $q .= " name='$name'"   if $name;
    $q .= " id='$name'"     if $name;
    $q .= " class='$class'" if $class;
    $q .= ">\n";
    $q .= "<option value=''>any</option>";

    foreach my $key ( sort keys %fields ) {
        my $value = $fields{$key};
        $q .= "<option value=$key";
        $q .= ' selected' if defined($select) && $key eq $select;
        $q .= ">$value</option>\n";
    }
    $q .= "</select>\n";

    return $q;
}

sub format {
    my $value = shift;

    $value = '1' if defined($value) && $value eq '2';

    return 'unknown' unless defined($value) && exists( $fields{$value} );

    return $fields{$value};
}

1;
__END__

=head1 NAME
SOMI::View::HoldStatus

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
