package SOMI::Metrics::Router::HL7QueueSize;

use strict;
use warnings;

# base class for all alerts
use parent 'SOMI::Metrics::Metric';

use SOMI::Const;
use SOMI::Model::Storages;
use File::Find;

# inherit class constructor
sub new { shift->SUPER::new(@_) }

# in parameters:
#       $man - ref to instance of SOMI::Metrics
sub run {
    my $self = shift;
    my $man  = shift;

    # get size of outgoing hl7 queue
    my $sizeQueueByStorage = {};
    my $queue_size         = $self->getQueueSize($sizeQueueByStorage);

    $self->metric($queue_size);

    return $self;
}

sub getQueueSize {
    my $self          = shift;
    my $sizeByStorage = shift || {};

    my $Storages = SOMI::Model::Storages->new();

    my @find_dirs;
    for ( my $i = 0 ; $i < $Storages->num ; $i++ ) {
        my $s = $Storages->storage($i);
        $sizeByStorage->{ $s->name } = 0;
        push @find_dirs, SOMI::Const::STORAGES_PATH . '/' . $s->name . '/hl7route';
        push @find_dirs, SOMI::Const::STORAGES_PATH . '/' . $s->name . '/hl7queue';
    }

    my $size = 0;

    find sub {
        my $file_name = $File::Find::name;

        if ( $file_name =~ /^(.*)\.out$/ ) {

            if ( -f "$file_name" ) {
                $size++;
                my $stpath = SOMI::Const::STORAGES_PATH;
                if ( $file_name =~ /^$stpath\/(.*?)\// ) {
                    my $st_name = $1;
                    if ( exists( $sizeByStorage->{$st_name} ) ) {
                        $sizeByStorage->{$st_name}++;
                    }
                    else {
                        $sizeByStorage->{$st_name} = 0;
                    }
                }

            }
        }
    }, (@find_dirs);

    return $size;
}

1;
__END__

=head1 NAME
SOMI::Metrics::Router::HL7QueueSize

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
