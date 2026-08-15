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
