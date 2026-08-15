package SOMI::Model::Order;

use v5.10;

use strict;
use warnings;

use SOMI::Dicom::Dataset;
use SOMI::Model::Patient;

#### Class Methods ####

sub new {

    # constructor
    my $class    = shift;
    my $worklist = shift;
    my $uid      = shift || '';
    my $dataset  = shift;

    return undef unless defined $worklist;

    if ( !defined($dataset) ) {
        $dataset = SOMI::Dicom::Dataset->new;
        $dataset->create();
    }

    my $self = { uid => $uid, worklist => $worklist, dataset => $dataset };

    bless $self, $class;
    return $self;
}

sub uid {
    my $self = shift;

    return $self->{uid};
}

sub suid {
    my $self = shift;

    return $self->dataset->getValueDef( '', 0x0020, 0x000d );
}

sub accnum {
    my $self = shift;

    return $self->dataset->getValueDef( '', 0x0008, 0x0050 );
}

sub modality {
    my $self = shift;

    my $value = $self->dataset->getValueDef( '', 0x0008, 0x0050 );

    return $value if defined($value) && length($value);

    return $self->dataset->getValueDef( '', 'ScheduledProcedureStepSequence[0].Modality' );
}

sub instname {
    my $self = shift;

    return $self->dataset->getValueDef( '', 0x0008, 0x0080 );
}

sub ref_phys_name {
    my $self = shift;

    return $self->dataset->getValueDef( '', 0x0008, 0x0090 );
}

sub description {
    my $self = shift;

    return $self->dataset->getValueDef( '', 0x0008, 0x1030 );
}

sub date {
    my $self = shift;

    return $self->dataset->getValueDef( '', 0x0008, 0x0020 );
}

sub time {
    my $self = shift;

    return $self->dataset->getValueDef( '', 0x0008, 0x0030 );
}

#return ScheduledProcedureStepStartDate
sub ScheduledProcedureStepStartDate {
    my $self = shift;

    my $sq1 = $self->dataset->get('ScheduledProcedureStepSequence');

    return '' unless $sq1;

    my $ps = $sq1->get(0);

    return '' unless $ps;

    my $d = $ps->get('ScheduledProcedureStepStartDate');

    return '' unless $d && $d->getValue;

    return $d->getValue;
}

sub getValue {
    my $self = shift;
    my $tag  = shift;

    return undef unless $tag;

    my $t = $self->dataset->get($tag);

    return undef unless $t;

    my $res = $t->getValue;

    return $res;
}

sub set {
    my $self = shift;

    return $self->dataset->set(@_);
}

# get patient level object
sub patient {
    my $self = shift;

    return $self->{cache}->{patient} if exists $self->{cache}->{patient};

    my $p = SOMI::Model::Patient->new( $self->dataset );

    return undef unless $p;

    $self->{cache}->{patient} = $p;

    return $p;
}

# returns order dataset object
sub dataset {
    my $self = shift;

    return $self->{dataset};
}

sub store {
    my $self = shift;

    return 0 unless defined( $self->{worklist} );

    my ( $res, $code, $uid ) = $self->{worklist}->create_order( $self->{uid}, $self->{dataset} );

    if ($res) {
        if ( defined($uid) && length($uid) ) {
            $self->{uid} = $uid;
        }
    }

    return $res;
}

sub update {
    my $self = shift;

    return 0 unless defined( $self->{worklist} );

    my ( $res, $code, $msg ) = $self->{worklist}->update_order( $self->{uid}, $self->{dataset} );

    return $res;
}

sub delete {
    my $self = shift;

    return 0 unless defined( $self->{worklist} );

    my ( $res, $code, $msg ) = $self->{worklist}->delete_order( $self->{uid} );

    return $res;
}

1;
__END__

=head1 NAME
SOMI::Model::Order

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
