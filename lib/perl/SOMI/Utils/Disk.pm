package SOMI::Utils::Disk;

use strict;
use warnings;

use SOMI::Utils::Execute;

# calculates and returns various information about disk volume
# {
#   'fstype' => 'xfs',
#   'avail' => 35217568,
#   'dev_id' => '253:0',
#   'dev_name' => 'dm-0',
#   'target' => '/',
#   'source' => '/dev/mapper/cl_devco8-root',
#   'used' => 28726628,
#   'size' => 63944196,
#   'blksize' => 1024,
#   'dev_type' => 'disk'
# }
#
sub info {
    my $path = shift || '/';

    return undef unless -d $path;

    my $info = {};

    my ( $child_exit_status, $stdout_output, $stderr_output ) =
      SOMI::Utils::Execute::run( [ '/usr/bin/df', '-k', '--output=source,target,fstype,size,used,avail', $path ] );

    if ( $child_exit_status == 0 ) {
        my @lines = split /\n/, $stdout_output;
        if ( scalar(@lines) >= 2 ) {
            my @vals = split /\s+/, $lines[1];
            if ( scalar(@vals) >= 6 ) {
                $info->{source}  = $vals[0];
                $info->{target}  = $vals[1];
                $info->{fstype}  = $vals[2];
                $info->{size}    = $vals[3] + 0;
                $info->{used}    = $vals[4] + 0;
                $info->{avail}   = $vals[5] + 0;
                $info->{blksize} = 1024;

                my ( $dev, $ino, $mode, $nlink, $uid, $gid, $rdev, $size, $atime, $mtime, $ctime, $blksize, $blocks ) = stat($path);

                my $major = $dev >> 8;
                my $minor = $dev & 255;

                $info->{dev_id} = "$major:$minor";
                my $sys_uevent_path = "/sys/dev/block/$major:$minor/uevent";

                if ( -f $sys_uevent_path ) {
                    if ( open( F, '<', $sys_uevent_path ) ) {
                        my $uevent = {};
                        while (<F>) {
                            chomp;
                            if ( $_ =~ /^(\w+)=([\w\-\._]+)$/ ) {
                                $uevent->{$1} = $2;
                            }
                        }
                        close(F);
                        $info->{dev_name} = $uevent->{DEVNAME} || '';
                        $info->{dev_type} = $uevent->{DEVTYPE} || '';
                    }
                }
                return $info;
            }
        }
    }
    return undef;
}

1;
__END__

=head1 NAME
SOMI::Utils::Disk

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
