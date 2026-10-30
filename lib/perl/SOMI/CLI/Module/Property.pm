package SOMI::CLI::Module::Property;

use strict;
use warnings;

use SOMI::Const;

my $lex = [
    'property' => [
    ]
];

sub getlex {
    my $mod = shift;
    my $cli = shift;

    my $names = $cli->scalars_list();

    my $props = $lex->[1];
    foreach my $name (@$names) {
        my $prop_menu = [];
        $cli->make_menu($name, $prop_menu);
        push @$props, ($name, $prop_menu);
    }

    $names = $cli->tables_list();
    foreach my $name (@$names) {
        my $prop_menu = [];
        $cli->make_menu($name, $prop_menu);
        push @$props, ($name, $prop_menu);
    }

    return $lex;
}

1;

__END__

=head1 NAME
SOMI::CLI::Module::Property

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
