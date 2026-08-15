package SOMI::Utils::DicomDate;

use strict;
use warnings;

use POSIX qw(strftime mktime);
use DateTime::Format::Strptime;

sub time_to_dateandtime {
    my $timestamp = shift;

    # not effective, rewrite it later
    my $date = POSIX::strftime( "%Y%m%d", localtime($timestamp) );
    my $time = POSIX::strftime( "%H%M%S", localtime($timestamp) );

    return ( $date, $time );
}

sub dateandtime_to_time {
    my $date = shift;
    my $time = shift;

    my $strp = DateTime::Format::Strptime->new( pattern => '%Y%m%d%H%M%S' );

    my $dt = $strp->parse_datetime("$date$time");

    return 0 unless defined($dt);

    return $dt->epoch;
}

1;
__END__

=head1 NAME
SOMI::Utils::DicomDate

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
