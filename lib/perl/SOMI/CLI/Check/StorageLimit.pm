package SOMI::CLI::Check::StorageLimit;

# check for dangerous situation when two or more storages linked to one volume and storage limit is not set

use parent 'SOMI::CLI::Check';

use strict;
use warnings;

use SOMI::Lib;

use SOMI::Model::Storages;

sub priority {
    return 8;
}

sub group {
    return 'router';
}

sub description {
    return 'dicom storage limit check';
}

sub run {
    my $self = shift;

    my $s = SOMI::Model::Storages->new();

    if ( !ref($s) ) {
        $self->warn( 'get storages', 'can not get list of storages' );
        return $self;
    }

    my %volumes;

    for ( my $i = 0 ; $i < $s->num ; $i++ ) {
        my $storage = $s->storage($i);
        if ( !ref($storage) ) {
            $self->warn( 'get storage', "failed to load storage $i" );
            next;
        }

        my $path = $storage->basedir();

        my ( $dev, $ino, $mode, $nlink, $uid, $gid, $rdev, $size, $atime, $mtime, $ctime, $blksize, $blocks ) = stat($path);

        if ( defined($dev) ) {
            $volumes{$dev} = {} unless exists( $volumes{$dev} );
            $volumes{$dev}->{ $storage->name } = { limit => $storage->quotaSize };
        }
        else {
            $self->error( 'limit check', "Can not get system volume information for path \"$path\"" );
        }
    }

    while ( my ( $key, $value ) = each %volumes ) {
        my ( @limited, @notlimited );
        foreach my $dkey ( keys %{$value} ) {
            my $limit = $value->{$dkey}->{limit};
            if ( $limit == 0 ) {
                push @notlimited, $dkey;
            }
            else {
                push @limited, $dkey;
            }
        }
        if ( ( scalar(@limited) + scalar(@notlimited) ) > 1 && scalar(@notlimited) > 0 ) {
            my ( $vol_storages, $nl_storages );

            my $n = 0;
            $vol_storages = "[ ";
            foreach my $name (@limited) {
                $vol_storages .= ", " if $n++;
                $vol_storages .= "$name";
            }
            foreach my $name (@notlimited) {
                $vol_storages .= ", " if $n++;
                $vol_storages .= "$name";
            }
            $vol_storages .= "]";

            $n           = 0;
            $nl_storages = "[ ";
            foreach my $name (@notlimited) {
                $nl_storages .= ", " if $n++;
                $nl_storages .= "$name";
            }
            $nl_storages .= "]";

            my $major = $key >> 8;
            my $minor = $key & 255;

            my $dev_name = "$major:$minor";

            # try to map device id to real disk name (should work for rh distros)
            if ( -f "/sys/dev/block/$major:$minor/uevent" ) {
                if ( open( F, "</sys/dev/block/$major:$minor/uevent" ) ) {
                    while (<F>) {
                        chomp;
                        if ( $_ =~ /^DEVNAME=(.+)$/ ) {
                            $dev_name = $1;
                            last;
                        }
                    }
                    close(F);
                }
            }

            $self->error( 'limit check',
                "storages $vol_storages placed on the same device (\"$dev_name\") BUT $nl_storages not limited by size" );
        }
    }

    return $self;
}

1;

__END__

=head1 NAME
SOMI::CLI::Check::StorageLimit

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
