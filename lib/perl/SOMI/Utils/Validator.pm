package SOMI::Utils::Validator;
use strict;
use warnings;
use v5.10;

#use HTML::StripTags qw(strip_tags);

use Exporter;

our $VERSION   = '1.00';
our @ISA       = qw(Exporter);
our @EXPORT_OK = qw(validate_htmlinput validate_username validate_userpassword);

sub validate_htmlinput {
    my $value = shift;

    return undef unless $value;

    #    $value = strip_tags($value);

    return $value;
}

sub validate_username {
    my $name = shift;

    return undef unless $name;

    $name =~ s/[\'\"\`\!\@\#\$\%\^\&\*\(\)\/\\\[\]\|\;\:\,\?\<\>\+\=]//g;

    return $name;
}

sub validate_userpassword {
    my $password = shift;

    return undef unless $password;

    return undef
      unless $password =~ m/^[a-zA-Z0-9_\-\!\@\#\$\%\^\&\*\(\)\+\.\<\>\?\{\}\[\]\~]{3,25}$/;

    return $password;
}

1;
__END__

=head1 NAME
SOMI::Utils::Validator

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
