package SOMI::Utils::Flock;
use strict;
use warnings;
use v5.10;
use Carp;
use Fcntl qw(:DEFAULT :flock);

sub check_process {
    my ($file) = @_;
    my $result;

    sysopen LOCK, $file, O_RDWR | O_CREAT or croak "Cant open file $file: $!";

    if ( flock LOCK, LOCK_EX | LOCK_NB ) {
        truncate LOCK, 0 or croak "Cant truncate file $file: $!";

        my $old_fh = select LOCK;
        $| = 1;
        select $old_fh;

        print LOCK $$;
    }
    else {
        $result = <LOCK>;

        if ( defined $result ) {
            chomp $result;
        }
        else {
            carp "No pid in pid file $file";
            $result = '0 but true';
        }
    }

    return $result;
}

1;
__END__

=head1 NAME
SOMI::Utils::Flock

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
