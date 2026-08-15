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
