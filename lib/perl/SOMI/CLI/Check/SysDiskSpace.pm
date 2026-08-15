package SOMI::CLI::Check::SysDiskSpace;

# pretty simple disk free space checking

use parent 'SOMI::CLI::Check';

use strict;
use warnings;

use SOMI::Lib;

use SOMI::Const;
use SOMI::Utils::Units;
use SOMI::Utils::Execute;

sub priority {
    return 5;
}

sub group {
    return 'system';
}

sub description {
    return 'somi related volumes free space check';
}

sub run {
    my $self = shift;

    # volume, min size
    my @a = (
        '/', 104857600, SOMI::Const::VAR_PATH, 104857600, SOMI::Const::VAR_LIB_PATH, 104857600,
        SOMI::Const::LOG_PATH, 104857600, SOMI::Const::TMP_PATH, 104857600
    );

    for ( my $i = 0 ; $i < scalar(@a) ; $i += 2 ) {
        my ( $child_exit_status, $stdout_output, $stderr_output ) =
          SOMI::Utils::Execute::run( '/usr/bin/df -k ' . $a[$i] . ' | awk \'$3 ~ /[0-9]+/ { print $4 }\'' );

        chomp $stdout_output;
        chomp $stderr_output;

        if ( $child_exit_status != 0 || $stdout_output !~ /^\d+$/ ) {
            $self->warn( 'disk free space', 'Failed to calculate ' . $a[$i] . " free space ($stderr_output)" );
        }
        else {
            $stdout_output *= 1024;
            if ( $stdout_output < $a[ $i + 1 ] ) {
                $self->warn( $a[$i],
                        SOMI::Utils::Units::formatSize($stdout_output) . ' < ' . '('
                      . SOMI::Utils::Units::formatSize( $a[ $i + 1 ] )
                      . ')' );
            }
            $self->info( $a[$i], SOMI::Utils::Units::formatSize($stdout_output) );
        }
    }

    return $self;
}

1;

__END__

=head1 NAME
SOMI::CLI::Check::SysDiskSpace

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
