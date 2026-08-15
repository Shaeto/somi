package SOMI::CLI::Check::SysLogSize;

use parent 'SOMI::CLI::Check';

use strict;
use warnings;

use SOMI::Lib;

use File::Find;
use SOMI::Const;
use SOMI::Utils::Units;
use SOMI::Utils::Execute;

sub priority {
    return 5;
}

sub group {
    return 'log';
}

sub description {
    return 'system and somi log files';
}

sub run {
    my $self = shift;

    # calculate files and sizes
    my ( $log_num, $log_size, $other_num, $other_size ) = ( 0, 0, 0, 0 );
    find(
        {
            wanted => sub {
                if (/\.log$/) {
                    $log_num++;
                    $log_size += -s;
                    $self->info( SOMI::Const::LOG_PATH . '/' . $_, SOMI::Utils::Units::formatSize(-s) );
                }
                else { $other_num++; $other_size += -s }
            }
        },
        SOMI::Const::LOG_PATH
    );
    $self->info( 'other', SOMI::Utils::Units::formatSize($other_size) );
    $self->info( 'total', SOMI::Utils::Units::formatSize( $other_size + $log_size ) );

    return $self;
}

1;

__END__

=head1 NAME
SOMI::CLI::Check::SysLogSize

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
