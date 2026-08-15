package SOMI::CLI::Check::SELinux;

# check selinux active status

use parent 'SOMI::CLI::Check';

use strict;
use warnings;

use SOMI::Lib;

use SOMI::Utils::File;
use SOMI::Utils::Execute;

sub priority {
    return 3;
}

sub group {
    return 'system';
}

sub description {
    return 'SE Linux status';
}

sub run {
    my $self = shift;

    if ( !-d "/sys/fs/selinux" ) {
        $self->info( 'selinux status', 'SELinux is not installed' );
    }
    else {
        if ( !-f '/usr/sbin/getenforce' ) {
            $self->error( 'selinux status', 'unable not find getenforce utility' );
        }
        else {
            my ( $child_exit_status, $stdout_output, $stderr_output ) = SOMI::Utils::Execute::run('/usr/sbin/getenforce');

            if ( $child_exit_status == 0 && $stdout_output eq 'Enforcing' ) {
                $self->error( 'selinux status', 'selinux is enforced, router currently can\'t work in this mode', 1 );
            }
        }
    }

    return $self;
}

1;

__END__

=head1 NAME
SOMI::CLI::Check::SELinux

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
