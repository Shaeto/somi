package SOMI::View::RouteStatus;

use strict;
use warnings;

my %fields = ( '0' => 'no', '1' => 'in prog', '2' => 'fully', '3' => 'partially', '4' => 'failed' );

sub dropdown {
    my $select = shift;
    my $name   = shift;
    my $class  = shift;

    my $q = "<select";
    $q .= " name='$name'"   if $name;
    $q .= " id='$name'"     if $name;
    $q .= " class='$class'" if $class;
    $q .= ">\n";

    $q .= "<option value='' style='background-color:#f4f4f4'>any</option>";
    foreach my $key ( sort keys %fields ) {
        my $value = $fields{$key};
        $q .= qq(<option value=$key class='routed_status_$key');
        $q .= ' selected' if $select && $key eq $select;
        $q .= ">$value</option>\n";
    }
    $q .= "</select>\n";

    return $q;
}

sub format {
    my $value = shift;

    return 'unknown' unless defined($value) && exists( $fields{$value} );

    return $fields{$value};
}

1;
__END__

=head1 NAME
SOMI::View::RouteStatus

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
