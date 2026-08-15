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
