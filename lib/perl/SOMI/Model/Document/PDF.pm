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
