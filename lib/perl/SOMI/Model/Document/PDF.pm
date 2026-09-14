package SOMI::Model::Document::PDF;

use strict;
use warnings;

use parent 'SOMI::Model::Object';
use IPC::Open2;

sub doc {
    my $self = shift;

    return undef unless $self->is_pdf;

    my $dcm_file = $self->path . '.dcm';

    my $tmpworkfile = SOMI::Const::TMP_PATH . '/tmp_pdf.' . $$ . time . rand(32768) . '.pdf';

    my $cmd = '/usr/bin/dcm2pdf';

    $cmd .= ' "' . $dcm_file . '" "' . $tmpworkfile . '"';

    if ( system( $cmd . '>/dev/null 2>&1' ) ) {

        # get error/response code ?

        unlink($tmpworkfile) if -f $tmpworkfile;

        return undef;
    }

    open( FILE, "<", $tmpworkfile ) || return undef;

    my $data;
    my $buf;

    while ( ( read( FILE, $buf, 65536 ) ) != 0 ) {
        $data .= $buf;
    }

    close FILE;

    unlink($tmpworkfile) if -f $tmpworkfile;

    return $data;
}

# todo rendering to jpeg
sub jpeg {
    my $self = shift;

    #    my $data = $self->doc;

    #    return undef unless defined $data;

    #    my ($rh, $wh);
    #    my $pid = open2 ($rh, $wh, "/usr/bin/convert") or return undef;

    #    waitpid $pid, 0;
}

sub mime_type {
    return 'application/pdf';
}

1;
__END__

=head1 NAME
SOMI::Model::Document::PDF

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
