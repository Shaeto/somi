package SOMI::Model::Duplicate;
use strict;
use warnings;
use v5.10;

use URI::Escape;

use SOMI::Dsi::Dataset;
use SOMI::Dicom::DcmFile;
use SOMI::Utils::Parser;

#### Class Methods ####

sub new {

    # constructor
    my $class = shift;
    my $dsi   = shift;

    my $self = {
        dsi      => $dsi,
        cached_a => undef
    };

    bless $self, $class;
    return $self;
}

sub get_param {
    my $self = shift;
    my $name = shift;
    my $def  = shift;

    return $def unless $self->{dsi};

    if ( !$self->{dsi}->isLeaf() ) {
        return $self->{dsi}->getStrValueDef( $def, $name );
    }

    if ( !exists $self->{params} ) {
        my $h = alist_to_hash( $self->{dsi}->getValue() );
        if ( exists( $h->{a} ) ) {
            $h = { %{$h}, %{ alist_to_hash( uri_unescape( $h->{a} ) ) } };
        }
        $self->{params} = $h;
    }

    return $self->{params}->{$name} if exists( $self->{params}->{$name} );

    return $def;
}

sub size {
    my $self = shift;

    return $self->dicom_size;
}

# get duplicate dicom size
sub dicom_size {
    my $self = shift;

    return $self->get_param( 'size', 0 ) + 0;
}

sub src_host {
    my $self = shift;

    return $self->get_param( 'src_host', '' );
}

sub src_ae {
    my $self = shift;

    return $self->get_param( 'src_ae', '' );
}

sub dst_ae {
    my $self = shift;

    return $self->get_param( 'dst_ae', '' );
}

sub dst_port {
    my $self = shift;

    return $self->get_param( 'dst_port', 0 ) + 0;
}

sub dst_host {
    my $self = shift;

    return $self->get_param( 'dst_addr', '' );
}

sub created {
    my $self = shift;

    return $self->get_param( 'crt', 0 );
}

sub cid {
    my $self = shift;

    return $self->get_param( 'cid', 0 ) + 0;
}

sub receive_cid {
    return cid(@_);
}

sub receive_time_start {
    my $self = shift;

    return $self->get_param( 't1', 0 );
}

sub receive_time_end {
    my $self = shift;

    return $self->get_param( 't2', 0 );
}

sub receive_time_created {
    my $self = shift;

    my $t3 = $self->get_param( 't3', 0 );

    return $t3 if $t3;

    return $self->get_param( 't2', 0 );
}

sub receive_size {
    my $self = shift;

    return $self->get_param( 's1', 0 ) + 0;
}

sub arrival {
    my $self = shift;

    return $self->{cached_a} if $self->{cached_a};

    my @ar = ( $self->get_param( 't1', 0 ), $self->get_param( 't2', 0 ), $self->get_param( 's1', 0 ) );
    $self->{cached_a} = \@ar;

    return \@ar;
}

sub xfr {
    my $self   = shift;
    my $pretty = shift;

    return $pretty
      ? SOMI::Dsi::getXfrName( $self->get_param( 'xfr', '' ) )
      : $self->get_param( 'xfr', '' );
}

sub sop {
    my $self   = shift;
    my $pretty = shift;

    return $pretty
      ? SOMI::Dsi::getUidName( $self->get_param( 'sop', '' ) )
      : $self->get_param( 'sop', '' );
}

sub series_uid {
    my $self = shift;

    return $self->get_param( 'ser', '' );
}

1;
__END__

=head1 NAME
SOMI::Model::Duplicate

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
