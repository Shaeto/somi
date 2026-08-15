package SOMI::CLI::Check::FilePermission;

# simplest test for wrong permissions

use parent 'SOMI::CLI::Check';

use strict;
use warnings;

use SOMI::Lib;

use SOMI::Const;
use File::Find;

sub priority {
    return 6;
}

sub group {
    return 'router';
}

sub description {
    return 'check somi files permissions';
}

sub _check {
    my $self = shift;
    my $path = shift;

    my $somi_id = getpwnam('somi');

    if ( !defined($somi_id) ) {
        $self->error( 'get user uid', 'failed to get somi user uid' );
        return;
    }

    eval {
        find(
            {
                follow      => 1,
                follow_skip => 2,
                wanted      => sub {
                    if ( -f $_ ) {
                        my $uid = ( stat $_ )[4];
                        if ( defined($uid) ) {
                            if ( $uid ne $somi_id ) {
                                my $user = ( getpwuid $uid )[0] || 'unknown';

                                $self->warn( 'file permission', $File::Find::name . " owned by $user" );
                            }
                        }
                    }
                }
            },
            $path
        );
    };
}

sub run {
    my $self = shift;

    # volumes
    my @a = ( SOMI::Const::VAR_LIB_PATH, SOMI::Const::LOG_PATH, SOMI::Const::TMP_PATH );

    for ( my $i = 0 ; $i < scalar(@a) ; $i += 1 ) {
        $self->_check( $a[$i] );
    }

    return $self;
}

1;

__END__

=head1 NAME
SOMI::CLI::Check::FilePermission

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
