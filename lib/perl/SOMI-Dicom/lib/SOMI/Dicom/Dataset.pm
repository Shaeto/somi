package SOMI::Dicom::Dataset;
use SOMI::Dicom;    # bootstraps Dicom.xs

sub dataset {
    my $self = shift;

    $self;
}

sub getValueDef {
    my $self = shift;
    my $def  = shift;

    my $e = $self->get(@_);

    return $def unless $e;

    my $v = $e->getValue;

    return $def unless $v;

    return $v;
}

sub copy {
    my $self        = shift;
    my $src_name    = shift;
    my $src_dataset = shift;
    my $dst_path    = shift || '';

    return 0 unless defined $src_dataset;

    my $e = $src_dataset->find($src_name);

    return 0 unless defined $e;

    $dst_path .= "." if length($dst_path) && substr( $dst_path, -1 ) ne '.';
    if ( $e->isLeaf ) {
        $self->set( "$dst_path$src_name", $e->getValue );
    }
    else {
        for ( my $i = 0 ; $i < $e->card ; $i++ ) {
            my $item = $e->get($i);
            next unless defined $item;

            for ( my $j = 0 ; $j < $item->card ; $j++ ) {
                my $e2 = $item->get($j);
                $self->copy( sprintf( "$src_name\[$i\].(%04X,%04X)", $e2->group, $e2->element ), $src_dataset, "$dst_path" );
            }
        }
    }

    1;
}

1;
__END__

=head1 NAME
SOMI::Dicom::Dataset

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
