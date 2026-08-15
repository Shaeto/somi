package SOMI::IHE::XDS::Document;

use strict;
use warnings;

use Data::UUID;
use SOMI::Hash;
use SOMI::Dicom;
use SOMI::IHE::XDS::Config;

use YAML       qw(LoadFile DumpFile);
use File::Path qw(make_path);

# File::Path::remove_tree is not safe for multi-threaded application
use SOMI::Utils::Path qw(remove_tree);

sub new {
    my $class = shift;

    my $self = {
        _uid  => undef,
        _meta => {
            type                    => 'SOMI::IHE::XDS::Document',
            mimeType                => 'application/octet-stream',
            created                 => time,
            _authorPerson           => '',
            _authorInstitution      => '',
            _authorRole             => '',
            _authorSpecialty        => '',
            _eventCodeList          => [],
            _typeCodeList           => [],
            _sourcePatientId        => '',
            _sourcePatientName      => '',
            _sourcePatientBirthDate => '',
            _sourcePatientGender    => ''
        }
    };

    bless $self, $class;
    return $self;
}

sub load {
    my $class = shift;
    my $uid   = shift;

    return undef unless defined($uid);

    my $meta;
    eval { $meta = LoadFile( _path($uid) . "/meta" ); } or return undef;

    return undef unless defined($meta) && ref($meta) eq 'HASH' && exists( $meta->{type} );

    # match document class and current loading package, also prevent deep recursion
    if ( $class eq __PACKAGE__ && $meta->{type} ne $class ) {

        # try to upgrade to children class

        eval "require " . $meta->{type};
        return undef if $@;

        return $meta->{type}->load($uid);
    }

    my $self = { _uid => $uid, _meta => $meta };

    bless $self, $class;
    return $self;
}

sub uid {
    my $self   = shift;
    my $create = shift;

    if ( defined($create) ) {
        if ( $create eq '1' ) {
            $self->{_uid} = 'urn:uuid:' . lc( Data::UUID->new->create_str );
        }
        elsif ( $create eq '2' ) {
            $self->{_uid} = SOMI::Dicom::newUid;
        }
        else {
            $self->{_uid} = $create;
        }
    }

    if ( !defined( $self->{_uid} ) ) {
        $self->{_uid} = lc( Data::UUID->new->create_str );
    }

    return $self->{_uid};
}

sub _path {
    my $uid = shift;

    return SOMI::IHE::XDS::Config::XDS_BasePath . '/' . sprintf( "%03d", SuperFastHash($uid) % 512 ) . '/' . $uid;
}

sub path {
    my $self = shift;
    my $uid  = shift;

    if ( defined($uid) ) {
        return _path($uid);
    }

    return undef unless defined( $self->{_uid} );

    return _path( $self->{_uid} );
}

sub meta {
    my $self = shift;
    my $meta = shift;

    $self->{_meta} = $meta if defined($meta);

    return $self->{_meta};
}

sub create {
    my $self = shift;

    return 1;
}

# store document meta to disk
# and content if provided
sub store {
    my $self    = shift;
    my $content = shift;

    my $path = $self->path;

    return 0 unless defined($path) && !-d $path;

    return 0 unless make_path($path);

    eval { DumpFile( "$path/meta", $self->{_meta} ); } or return 0;

    defined($content) ? $self->content($content) : 1;
}

sub entry {
    my $self = shift;

    return undef;
}

sub content {
    my $self  = shift;
    my $bytes = shift;

    my $path = $self->path;
    return undef unless defined($path);
    my $body_path = $path . '/body';

    if ( !defined($bytes) ) {
        open( my $fh, '<:raw', "$body_path" ) or return undef;
        my $content_buf;
        while ( read( $fh, my $bytes, 8196 ) ) {
            $content_buf .= $bytes;
        }
        close($fh);

        return $content_buf;
    }

    open( my $fh, '>:raw', "$body_path" ) or return 0;
    print $fh $bytes;
    close($fh);

    return 1;
}

sub created {
    my $self = shift;

    return $self->meta->{created};
}

sub mimeType {
    my $self  = shift;
    my $value = shift;

    $self->meta->{mimeType} = $value if defined($value);

    return $self->meta->{mimeType};
}

sub display_name {
    my $self  = shift;
    my $value = shift;

    $self->meta->{_display_name} = $value if defined($value);

    return $self->meta->{_display_name};
}

sub authorPerson {
    my $self  = shift;
    my $value = shift;

    $self->meta->{_authorPerson} = $value if defined($value);

    return $self->meta->{_authorPerson};
}

sub authorInstitution {
    my $self  = shift;
    my $value = shift;

    $self->meta->{_authorInstitution} = $value if defined($value);

    return $self->meta->{_authorInstitution};
}

sub authorRole {
    my $self  = shift;
    my $value = shift;

    $self->meta->{_authorRole} = $value if defined($value);

    return $self->meta->{_authorRole};
}

sub authorSpecialty {
    my $self  = shift;
    my $value = shift;

    $self->meta->{_authorSpecialty} = $value if defined($value);

    return $self->meta->{_authorSpecialty};
}

sub eventCodeList {
    my $self  = shift;
    my $value = shift;

    $self->meta->{_eventCodeList} = $value if defined($value);

    return $self->meta->{_eventCodeList};
}

sub typeCodeList {
    my $self  = shift;
    my $value = shift;

    $self->meta->{_typeCodeList} = $value if defined($value);

    return $self->meta->{_typeCodeList};
}

sub sourcePatientId {
    my $self  = shift;
    my $value = shift;

    $self->meta->{_sourcePatientId} = $value if defined($value);

    return $self->meta->{_sourcePatientId};
}

sub sourcePatientName {
    my $self  = shift;
    my $value = shift;

    $self->meta->{_sourcePatientName} = $value if defined($value);

    return $self->meta->{_sourcePatientName};
}

sub sourcePatientGender {
    my $self  = shift;
    my $value = shift;

    $self->meta->{_sourcePatientGender} = $value if defined($value);

    return $self->meta->{_sourcePatientGender};
}

sub sourcePatientBirthDate {
    my $self  = shift;
    my $value = shift;

    if ( defined($value) ) {
        $self->meta->{_sourcePatientBirthDate} = $value;
    }

    return $self->meta->{_sourcePatientBirthDate};
}

sub description {
    my $self = shift;

    return "document";
}

1;
