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
