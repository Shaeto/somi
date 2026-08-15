package SOMI::Model::StorageBase;

use strict;
use warnings;
use v5.10;

use SOMI::Const;
use SOMI::Dicom;
use SOMI::Model::Study;
use SOMI::Utils::Disk;

#### Class Methods ####

sub new {

    # constructor
    my $class  = shift;
    my $path   = shift;
    my $config = shift;

    return undef unless defined($path);

    my $baseDir = $path;
    my $dcmPath = $baseDir;
    my $dsiPath = $baseDir;

    my $self = {
        _baseDir => $baseDir,
        _dcmPath => $dcmPath,
        _dsiPath => $dsiPath,
        _config  => $config
    };

    bless $self, $class;

    return $self;
}

sub basedir {
    my $self = shift;

    return $self->{_baseDir};
}

sub dcm_path {
    my $self = shift;

    return $self->{_dcmPath};
}

sub dsi_path {
    my $self = shift;

    return $self->{_dsiPath};
}

sub exists {
    my $self = shift;

    return -d $self->basedir;
}

sub name {
    my $self = shift;

    return '';
}

sub howLongKeepStudies {
    my $self = shift;

    my $c = $self->{_config};
    return 0 unless $c;

    my $n = $c->{'how-long-keep-studies'};
    return 0 unless defined $n && length $n;

    return $n;
}

sub howLongKeepOrders {
    my $self = shift;

    my $c = $self->{_config};
    return 1209600 unless $c;

    my $n = $c->{'how-long-keep-orders'};
    return 1209600 unless defined $n && length $n;

    return $n;
}

sub howLongKeepHL7 {
    my $self = shift;

    my $c = $self->{_config};
    return 1209600 unless $c;

    my $n = $c->{'how-long-keep-hl7'};
    return 1209600 unless defined $n && length $n;

    return $n;
}

sub quotaSize {
    my $self = shift;

    my $c = $self->{_config};
    return 0 unless $c;

    my $n = $c->{'quota-size'};
    return 0 unless defined $n;

    return $n;
}

sub type {
    my $self  = shift;
    my $value = shift;

    my $c = $self->{_config};
    return 'router' unless $c;

    my $n = $c->{'type'};
    return 'router' unless defined $n;

    return $n;
}

sub uid {
    my $self = shift;

    my $c = $self->{_config};
    return undef unless $c;

    my $n = $c->{uid};
    return undef unless defined $n && length $n;

    return $n;
}

sub index {
    my $self = shift;

    my $c = $self->{_config};
    return undef unless $c;

    my $n = $c->{storageIndex};
    return undef unless defined $n;

    return $n;
}

sub is_qa {
    my $self = shift;

    my $c = $self->{_config};
    return undef unless $c;

    my $n = $c->{'qa'};
    return 0 unless defined $n;

    if ( $n eq 'true' ) { return 1 }

    return 0;
}

sub study {
    my $self = shift;
    my $uid  = shift;

    my $study = SOMI::Model::Study->new( $self, $uid );

    return $study;
}

sub is_study_exists {
    return 1;
}

sub studies {
    my $self = shift;

    my $studies = [];

    return $studies;
}

# returns ref to HL7 object by message uid
sub hl7 {
    my $self = shift;
    my $uid  = shift;

    # load hl7 machinery only on request
    require SOMI::Model::HL7 unless exists $INC{'SOMI/Model/HL7.pm'};

    SOMI::Model::HL7->new( $self, $uid );
}

# get path to object meta data (.dsi file)
sub object_dsi_path {
    my $self       = shift;
    my $study_uid  = shift;
    my $object_uid = shift;

    my $dsi_path = $self->dsi_path;

    return $dsi_path unless defined $study_uid && length $study_uid;

    my $study_path = $dsi_path;

    return $study_path unless defined $object_uid && length $object_uid;
    return $study_path . '/' . SOMI::Dicom::uidToFileName($object_uid);
}

# get path to dicom object (dataset)
sub object_dcm_path {
    my $self       = shift;
    my $study_uid  = shift;
    my $object_uid = shift;

    my $dcm_path = $self->dcm_path;

    return $dcm_path unless defined $study_uid && length $study_uid;

    my $study_path = $dcm_path;

    return $study_path unless defined $object_uid && length $object_uid;
    return $study_path . '/' . SOMI::Dicom::uidToFileName($object_uid);
}

# calculates and returns path to hl7 message including file name and extension
sub hl7_path {
    my $self    = shift;
    my $hl7_uid = shift;

    my $basedir = $self->basedir;

    return $basedir unless defined $hl7_uid && length $hl7_uid;
    my $hl7_path = $basedir;

    return $hl7_path . '/' . SOMI::Dicom::uidToFileName($hl7_uid) . '.hl7';
}

# calculates and returns various information about the storage disk volume
sub dev_info {
    my $self = shift;

    my $path = $self->basedir;

    return SOMI::Utils::Disk::info($path);
}

1;
__END__

=head1 NAME
SOMI::Model::StorageBase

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
