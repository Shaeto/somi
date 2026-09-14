package SOMI::Test;

use strict;
use warnings;

use Exporter 'import';

our @EXPORT_OK = qw(ok warning info emw);

my $warning_message = "";
my $info_message    = "";

sub ok {
    my $value  = shift;
    my $msg    = shift;
    my $status = shift;

    return if $value;

    if ( defined($status) && $status > 0 ) {
        print STDERR $msg if defined($msg);
    }
    else {
        print $msg if defined($msg);
    }
    exit($status) if defined($status);
}

sub warning {
    my $value = shift || '';
    my $delim = shift || "\n";

    $warning_message .= $delim if length($warning_message);

    $warning_message .= $value;
}

sub info {
    my $value = shift || '';
    my $delim = shift || "\n";

    $info_message .= $delim if length($info_message);

    $info_message .= $value;
}

# exit with 0 or 1 if warning message is not null
sub emw {
    if ( length($info_message) > 0 ) {
        print $info_message;
    }

    if ( length($warning_message) > 0 ) {
        print STDERR $warning_message;
        exit(1);
    }

    exit(3) if length($info_message) > 0;

    exit(0);
}

1;
__END__

=head1 NAME
SOMI::Test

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
