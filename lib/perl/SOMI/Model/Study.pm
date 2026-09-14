package SOMI::Model::Study;

use strict;
use warnings;
use v5.10;

use POSIX;

use Scalar::Util qw(looks_like_number);

use SOMI::Dsi::Dataset;
use SOMI::Dicom::DcmFile;
use SOMI::Model::Patient;
use SOMI::Model::Series;
use SOMI::Model::Object;
use SOMI::Model::Routes;
use SOMI::Model::Sends;
use SOMI::Model::Graph;
use SOMI::Utils::Parser;

use File::Find;

#### Class Methods ####

sub new {

    # constructor
    my $class   = shift;
    my $storage = shift;
    my $uid     = shift;

    return undef unless defined($storage);

    my $self = { storage => $storage };

    my $dsi_path = $storage->object_dsi_path($uid);
    my $dsi      = SOMI::Dsi::Dataset->new( $dsi_path . '/index.dsi' );
    return undef unless $dsi && $dsi->is_ok;

    $self->{dsi} = $dsi;

    $uid = $dsi->getValueDef( '', 0x0020, 0x000d ) unless defined($uid);
    $self->{uid} = $uid;

    $self->{cache} = { s => {} };

    bless $self, $class;
    return $self;
}

sub uid {
    my $self = shift;

    return $self->{uid};
}

sub storage {
    my $self = shift;

    return $self->{storage};
}

sub storage_name {
    my $self = shift;

    return $self->{storage}->name;
}

# please do not call directly, subject to change !!! get list of series. returns array, internal method
sub list_series {
    my $self = shift;

    if ( exists( $self->{cache}->{series} ) && defined( $self->{cache}->{series} ) ) {

        # return cached data
        return $self->{cache}->{series};
    }

    my $images = $self->{dsi}->getStr('objects');

    return undef unless $images && $images->is_ok && !$images->isLeaf;

    my $num    = $images->cardStr();
    my $series = {};
    for ( my $i = 0 ; $i < $num ; $i++ ) {
        my $s = $images->getStr($i);
        if ($s) {
            my $v = $s->getStr('ser');
            if ( defined($v) ) {
                my $series_uid = $v->getValue // '';

                if ( defined($series_uid) ) {
                    if ( !exists( $series->{$series_uid} ) ) {
                        $series->{$series_uid} = [];
                    }
                    my $image_params = {
                        imageuid => $s->getName(),
                        xfr      => $s->getStrValueDef( '', 'xfr' ),
                        created  => $s->getStrValueDef( 0,  'crt' ),
                        sop      => $s->getStrValueDef( '', 'sop' ),
                        cid      => $s->getStrValueDef( '', 'cid' ),
                        mod      => $s->getStrValueDef( '', 'mod' ),
                        t1       => $s->getStrValueDef( 0,  't1' ),
                        t2       => $s->getStrValueDef( 0,  't2' ),
                        t3       => $s->getStrValueDef( 0,  't3' ),
                        s1       => $s->getStrValueDef( 0,  's1' )
                    };

                    my $dups = $s->getStr('dups');
                    $image_params->{dups} = $dups
                      if defined($dups) && !$dups->isLeaf();
                    push @{ $series->{$series_uid} }, $image_params;
                }
            }
        }
    }

    $self->{cache}->{series} = $series;

    return $series;
}

# please do not call directly, subject to change !!!, internal method, get list of images
sub list_images {
    my $self = shift;

    if ( exists( $self->{cache}->{image_to_series} ) && defined( $self->{cache}->{image_to_series} ) ) {

        # return cached data
        return $self->{cache}->{image_to_series};
    }

    my $images = $self->{dsi}->getStr('objects');

    return undef unless $images && $images->is_ok && !$images->isLeaf;

    my $num = $images->cardStr();
    my $res = {};
    for ( my $i = 0 ; $i < $num ; $i++ ) {
        my $s = $images->getStr($i);
        if ($s) {
            my $v = $s->getStr('ser');
            if ($v) {
                my $series_uid = $v->getValue // '';
                $res->{ $s->getName() } = $series_uid if defined $series_uid;
            }
        }
    }

    $self->{cache}->{image_to_series} = $res;

    return $res;
}

sub routes {
    my $self = shift;

    return $self->{cache}->{routes} if exists $self->{cache}->{routes};

    my $r = SOMI::Model::Routes->new( $self, $self->{dsi}->getStr('route_paths') );

    $self->{cache}->{routes} = $r;

    return $r;
}

sub sends {
    my $self = shift;

    return $self->{cache}->{sends} if exists $self->{cache}->{sends};

    my $s = SOMI::Model::Sends->new( $self, $self->{dsi}->getStr('send_paths') );

    $self->{cache}->{sends} = $s;

    return $s;
}

# get number of study series
sub num {
    my $self = shift;

    my $series = $self->list_series;

    return 0 unless $series;

    return scalar( keys %{$series} );
}

# get series object
sub series {
    my $self = shift;
    my $idx  = shift || 0;

    my $series_uid;

    # force to load/or cache list of series
    my $aseries = $self->list_series;

    if ( !exists( $aseries->{$idx} ) && looks_like_number($idx) ) {
        return undef unless $idx >= 0 && $idx < $self->num;

        $series_uid = ( keys %{$aseries} )[$idx];
    }
    else {
        $series_uid = $idx;
    }

    return undef unless defined $series_uid;

    return $self->{cache}->{s}->{$series_uid}
      if exists $self->{cache}->{s}->{$series_uid};

    return undef unless exists( $aseries->{$series_uid} );

    my $series = SOMI::Model::Series->new( $self->storage, $self->{uid}, $series_uid, $aseries->{$series_uid} );

    return undef if !$series;

    $self->{cache}->{s}->{$series_uid} = $series;

    return $series;
}

sub object {
    my $self = shift;
    my $uid  = shift;

    my $images = $self->list_images;

    my $series_uid;

    $series_uid = $images->{$uid} if $images;
    return undef unless defined $series_uid;

    my $s = $self->series($series_uid);
    return undef unless $s;

    return $s->object($uid);
}

# internal method
sub _objects_array {
    my $self = shift;

    my $objects;

    if ( exists( $self->{cache}->{images} ) && defined( $self->{cache}->{images} ) ) {

        $objects = $self->{cache}->{images};
    }
    else {
        my @a = sort keys %{ $self->list_images };
        $objects = \@a;
        $self->{cache}->{images} = $objects;
    }
    return $objects;
}

sub object_by_idx {
    my $self = shift;
    my $idx  = shift || 0;

    my $objects = $self->_objects_array;

    return undef unless $idx >= 0 && $idx < scalar( @{$objects} );

    return $self->object( $objects->[$idx] );
}

# return unix time of last commit request sent for this study to remote device (commitment try) or 0
sub commitreq {
    my $self = shift;

    return $self->dsi->getStrValueDef( 0, 'commitreq' );
}

# study accession number
sub accnum {
    my $self = shift;

    return $self->dsi->getValueDef( '', 0x0008, 0x0050 );
}

# study id
sub id {
    my $self = shift;

    return $self->dsi->getValueDef( '', 0x0020, 0x0010 );
}

sub load_study_info {
    my $self = shift;

    my $modalities   = [];
    my $institutions = [];
    my $num_objects  = 0;

    my %h  = ();
    my %in = ();

    for ( my $i = 0 ; $i < $self->num ; $i++ ) {
        my $serie = $self->series($i);

        if ($serie) {
            my $m    = $serie->modality;
            my $inst = $serie->institution;
            $num_objects += $serie->num;

            $h{$m}     = 1 unless exists $h{$m};
            $in{$inst} = 1 unless exists $in{$inst};
        }
    }

    foreach my $mod ( keys %h ) {
        push @{$modalities}, $mod;
    }

    foreach my $inst ( keys %in ) {
        push @{$institutions}, $inst;
    }

    $self->{modalities}    = $modalities;
    $self->{institutions}  = $institutions;
    $self->{num_instances} = $num_objects;

    return $self;
}

# return total number of study related instances (objects)
sub num_objects {
    my $self = shift;

    return scalar( @{ $self->_objects_array() } );
}

# return ref to array of pairs (<object instance uid>, <object sop class uid>) or undef if something went wrong
# can be useful if you need to get list of objects (images) w/o accessing slow machinery
sub objects {
    my $self = shift;

    return $self->{cache}->{objects} if exists $self->{cache}->{objects};

    my @a      = ();
    my $series = $self->list_series;

    return undef unless $series;

    while ( my ( $key, $value ) = each %{$series} ) {
        for my $el ( @{$value} ) {
            push @a, [ $el->{imageuid}, $el->{sop}, $key ];
        }
    }

    $self->{cache}->{objects} = \@a;

    return \@a;
}

# return list (ref array) of study object transfer syntaxes
sub xfrs {
    my $self = shift;

    return $self->{cache}->{xfrs} if exists $self->{cache}->{xfrs};

    my $a      = {};
    my $series = $self->list_series;

    return undef unless $series;

    while ( my ( $key, $value ) = each %{$series} ) {
        for my $el ( @{$value} ) {
            $a->{ $el->{xfr} } = 1;
        }
    }

    my @b = keys %{$a};
    $self->{cache}->{xfrs} = \@b;

    return $self->{cache}->{xfrs};
}

# return list (ref array) of modalities
sub modalities {
    my $self = shift;

    return $self->{modalities} if exists $self->{modalities};

    return $self->load_study_info->{modalities};
}

# return list (ref array) of institutions
sub institutions {
    my $self = shift;

    return $self->{institutions} if exists $self->{institutions};

    return $self->load_study_info->{institutions};
}

# get "study" institution name (but this Series level attribute!)
sub institution {
    my $self = shift;

    return $self->dsi->getValueDef( '', 0x0008, 0x0080 ) || '';
}

# get "study" station name (but this Series level attribute!)
sub station {
    my $self = shift;

    return $self->dsi->getValueDef( '', 0x0008, 0x1010 ) || '';
}

# get "study" modality name (but this Series level attribute!)
sub modality {
    my $self = shift;

    return $self->dsi->getValueDef( '', 0x0008, 0x0060 ) || '';
}

sub description {
    my $self = shift;

    return $self->dsi->getValueDef( '', 0x0008, 0x1030 );
}

sub date {
    my $self = shift;

    return $self->dsi->getValueDef( '', 0x0008, 0x0020 );
}

sub time {
    my $self = shift;

    return $self->dsi->getValueDef( '', 0x0008, 0x0030 );
}

sub ref_phys_name {
    my $self = shift;

    return $self->dsi->getValueDef( '', 0x0008, 0x0090 );
}

sub src_host {
    my $self = shift;

    return $self->dsi->getStrValueDef( '', 'src_host' );
}

sub src_ae {
    my $self = shift;

    return $self->dsi->getStrValueDef( '', 'src_ae' );
}

sub dst_ae {
    my $self = shift;

    return $self->dsi->getStrValueDef( '', 'dst_ae' );
}

sub dst_port {
    my $self = shift;

    return $self->dsi->getStrValueDef( '', 'dst_port' );
}

sub dst_host {
    my $self = shift;

    return $self->dsi->getStrValueDef( '', 'dst_addr' );
}

sub created {
    my $self = shift;

    return $self->dsi->getStrValueDef( 0, 'created' );
}

sub modified {
    my $self = shift;

    return $self->dsi->getStrValueDef( 0, 'modified' );
}

# iterate all study series and get first non empty value
# in parameters: (group, element) or ("tag name") or ( [group, element], "tag name", ..... )
# see t/find_field.t
# returns first found value (in order of tags priority defined by parameters) or empty string ("") if can't find required field(s)
sub find_field_value {
    my $self = shift;

    my @fields;

    while ( my $f = shift ) {
        if ( ref($f) eq 'ARRAY' ) {
            push @fields, $f;
        }
        else {
            if ( $f =~ /^\d+$/ ) {
                my $fn = shift;
                return '' unless defined($fn) && $fn =~ /\d+/;

                push @fields, [ $f, $fn ];
            }
            else {
                push @fields, $f;
            }
        }
    }

    # first look in the nearest place
    my $sdsi = $self->dsi;

    if ( defined($sdsi) ) {
        foreach my $field (@fields) {
            my $e;

            if ( ref($field) eq 'ARRAY' ) {
                $e = $sdsi->get( @{$field} );
            }
            else {
                if ( index( $field, '(' ) >= 0 || index( $field, '.' ) >= 0 ) {
                    $e = $sdsi->find($field);
                }
                else {
                    $e = $sdsi->get($field);
                }
            }
            if ( defined($e) ) {
                my $v = $e->getValue( -1, 1 );
                return $v if defined($v) && length($v);
            }
        }
    }

    # well... use expensive data scan, optimize it by series
    my ( $num_series, $cur_obj_num ) = ( $self->num, 0 );

    my $has_dset;
    do {
        $has_dset = 0;

        for ( my $idx = 0 ; $idx < $num_series ; $idx++ ) {
            my $series = $self->series($idx);
            if ( defined($series) ) {
                if ( $cur_obj_num < $series->num ) {
                    my $object = $series->object($cur_obj_num);
                    if ( defined($object) ) {
                        my $odsi = $object->dsi;
                        if ( defined($odsi) ) {
                            $has_dset++;

                            foreach my $field (@fields) {
                                my $e;

                                if ( ref($field) eq 'ARRAY' ) {
                                    $e = $odsi->get( @{$field} );
                                }
                                else {
                                    if ( index( $field, '(' ) >= 0 || index( $field, '.' ) >= 0 ) {
                                        $e = $odsi->find($field);
                                    }
                                    else {
                                        $e = $odsi->get($field);
                                    }
                                }
                                if ( defined($e) ) {
                                    my $v = $e->getValue( -1, 1 );
                                    return $v if defined($v) && length($v);
                                }
                            }
                        }
                    }
                }
            }
        }
        $cur_obj_num++;
    } while ( $has_dset > 0 );

    return '';
}

# returns study (index) DSI object
sub dsi {
    my $self = shift;

    return $self->{dsi};
}

# returns study (first available image) DICOM object
sub dcm {
    my $self    = shift;
    my $charset = shift || '';

    if ( !exists( $self->{dcm} ) || !$self->{dcm} ) {
        my $images = $self->list_images;

        return undef unless $images;

        my $image_uid = ( keys %{$images} )[-1];

        my $dcm_path = $self->storage->object_dcm_path( $self->uid, $image_uid );
        return undef unless defined($dcm_path) && length($dcm_path);
        $dcm_path .= '.dcm';

        $self->{dcm} = SOMI::Dicom::DcmFile->new( $dcm_path, $charset );
    }
    return $self->{dcm};
}

# get study path
sub path {
    my $self = shift;

    return $self->dcm_path;
}

# get study dicom objects path
sub dcm_path {
    my $self = shift;

    if ( exists( $self->{dcm_path} ) ) {
        return $self->{dcm_path};
    }

    $self->{dcm_path} = $self->storage->object_dcm_path( $self->uid );
    return $self->{dcm_path};
}

# get study metadata (dsi) path
sub dsi_path {
    my $self = shift;

    if ( exists( $self->{dsi_path} ) ) {
        return $self->{dsi_path};
    }

    $self->{dsi_path} = $self->storage->object_dsi_path( $self->uid );
    return $self->{dsi_path};
}

# calculate total size for ALL files in the study folder
sub size {
    my $self = shift;
    my $ext  = shift;

    my $size = 0;
    my $path = $self->dcm_path;

    return 0 if ( !$path || !-d $path );

    my $n;

    $n = length($ext) if $ext;

    find(
        {
            wanted => sub {
                $size += -s $_
                  if ( -f $_
                    && ( !$ext || rindex( $_, $ext ) == ( length($_) - $n ) ) );
            }
        },
        $path
    );

    my $dsi_path = $self->dsi_path;
    return $size if ( !defined($dsi_path) || $dsi_path eq $path );

    find(
        {
            wanted => sub {
                $size += -s $_
                  if ( -f $_
                    && ( !$ext || rindex( $_, $ext ) == ( length($_) - $n ) ) );
            }
        },
        $dsi_path
    );

    return $size;
}

# calculate total size for DICOM files in the study folder
sub dicom_size {
    my $self = shift;

    return $self->size('.dcm');
}

# get patient level object
sub patient {
    my $self = shift;

    return $self->{cache}->{patient} if exists $self->{cache}->{patient};

    my $p = SOMI::Model::Patient->new( $self->dsi );

    return undef unless $p;

    $self->{cache}->{patient} = $p;

    return $p;
}

# get total route status
sub route_status {
    my $self = shift;

    return $self->{dsi}->getStrValueDef( 0, 'route_status' );
}

# get total commitment status
sub commit_status {
    my $self = shift;

    return $self->{dsi}->getStrValueDef( 0, 'commit_status' );
}

# get 'is completed' study status
sub complete_status {
    my $self = shift;

    return $self->{dsi}->getStrValueDef( '', 'status' ) eq 'COMPLETED' ? 1 : 0;
}

# return unix time in milliseconds of (last) study completion event
sub completed_time {
    my $self = shift;

    return undef unless $self->complete_status;

    return $self->{dsi}->getStrValueDef( 0, 'completed' );
}

# get 'is on hold' study status
sub onhold_status {
    my $self = shift;

    return $self->{dsi}->getStrValueDef( '0', 'onhold' );
}

sub dataset {
    my $self = shift;

    return $self->{dsi}->dataset;
}

# returns study receive timestamps array [ start receive time, end receive time ] in milliseconds
sub arrival {
    my $self = shift;

    # include duplicates object arrival timestamps
    my $incdups = shift || 1;

    my $start_time;
    my $end_time;

    my $n = $self->num;
    for ( my $i = 0 ; $i < $n ; $i++ ) {
        my $serie = $self->series($i);
        next unless $serie;

        for ( my $j = 0 ; $j < $serie->num ; $j++ ) {
            my $obj = $serie->object($j);

            next unless $obj;

            my $numdups = $obj->numdups;

            if ( $incdups && $numdups ) {
                for ( my $d = 0 ; $d < $numdups ; $d++ ) {
                    my $dup = $obj->dup($d);

                    my $a = $dup->arrival;
                    next unless $a;

                    if ( defined($start_time) ) {
                        if ( $a->[0] < $start_time ) {
                            $start_time = $a->[0];
                        }

                        if ( $a->[1] > $end_time ) {
                            $end_time = $a->[1];
                        }
                    }
                    else {
                        $start_time = $a->[0];
                        $end_time   = $a->[1];
                    }

                }
            }

            my $a = $obj->arrival;

            if ($a) {
                if ( defined($start_time) ) {
                    if ( $a->[0] < $start_time ) {
                        $start_time = $a->[0];
                    }

                    if ( $a->[1] > $end_time ) {
                        $end_time = $a->[1];
                    }
                }
                else {
                    $start_time = $a->[0];
                    $end_time   = $a->[1];
                }
            }
        }
    }

    return [ $start_time, $end_time ];
}

# calculate relative and absolute transfer speeds
sub calc_cache_speed {
    my $self = shift;

    # first make a sorted list of received objects
    my @incoming_results = ();
    my @dup_results      = ();

    my $n = $self->num;
    for ( my $i = 0 ; $i < $n ; $i++ ) {
        my $serie = $self->series($i);
        next unless $serie;

        for ( my $j = 0 ; $j < $serie->num ; $j++ ) {
            my $obj = $serie->object($j);

            next unless $obj;

            my $numdups = $obj->numdups;

            if ($numdups) {
                my $dupinc = 0;
                my $aa     = $obj->arrival;
                for ( my $d = 0 ; $d < $numdups ; $d++ ) {
                    my $dup = $obj->dup($d);

                    my $a = $dup->arrival;
                    next unless $a;

                    # first duplicate is first 'real' image
                    if ( !$dupinc ) {
                        push @incoming_results, [ @{$a} ];
                        $dupinc = 1;
                    }
                    else {
                        push @dup_results, [ @{$a} ];
                    }
                }

                my $a = $obj->arrival;
                if ( !defined $a ) {

                    # imported images ?
                    $a = [ 0, $obj->created * 1000, $obj->dicom_size ];
                }
                if ( !$dupinc ) {
                    push @incoming_results, [ @{$a} ];
                }
                else {
                    push @dup_results, [ @{$a} ];
                }
            }
            else {
                my $a = $obj->arrival;
                if ($a) {
                    push @incoming_results, [ @{$a} ];
                }
                else {

                    # old style arrival results
                    my @aa = ( 0, $obj->created * 1000, $obj->dicom_size );
                    push @incoming_results, [@aa];
                }
            }
        }
    }

    my @sorted_incoming_results =
      sort { $a->[1] cmp $b->[1] } @incoming_results;

    my @sorted_dup_results =
      sort { $a->[1] cmp $b->[1] } @dup_results;

    # okay now check resulting array, fix object sending start time if necessary
    for ( my $i = 0 ; $i < scalar @sorted_incoming_results ; $i++ ) {
        if ( $sorted_incoming_results[$i]->[0] == 0 ) {
            my $t = 0;
            if ( $i == 0 ) {
                $t = $self->created * 1000;
            }
            else {
                $t = $sorted_incoming_results[ $i - 1 ]->[1];
            }
            if ( ( $sorted_incoming_results[$i]->[1] - $t ) > 10000 ) {
                $t = $sorted_incoming_results[$i]->[1] - 10000;
            }
            $sorted_incoming_results[$i]->[0] = $t;
        }

        if ( $sorted_incoming_results[$i]->[0] >= $sorted_incoming_results[$i]->[1] ) {
            $sorted_incoming_results[$i]->[1] =
              $sorted_incoming_results[$i]->[0] + 500;
        }
    }

    $self->{cached_incoming_results} = \@sorted_incoming_results;
    $self->{cached_dup_results}      = \@sorted_dup_results;

    # total objects sending time in ms
    my $total_time = 0;

    # total objects size in bytes, including duplicates
    my $total_size = 0;

    for my $r (@sorted_incoming_results) {
        $total_time += ( $r->[1] - $r->[0] );
        $total_size += $r->[2];
    }

    my $incoming_size = $total_size;

    for my $r (@sorted_dup_results) {
        $total_time += ( $r->[1] - $r->[0] );
        $total_size += $r->[2];
    }

    # result speed bytes/sec
    my $abs_speed = 0;
    if ( $total_time != 0 ) {
        $abs_speed = int( $total_size * 1000 / $total_time );
    }
    $self->{cached_abs_speed} = $abs_speed;

    # calculate the relative speed over the incoming and duplicates objects
    my $rel_speed = 0;
    if (@sorted_incoming_results) {    # if we have incoming objects
        my $rel_time = $sorted_incoming_results[-1]->[1] - $sorted_incoming_results[0]->[0];
        if ( $rel_time > 0 ) {
            $rel_speed = int( $incoming_size * 1000 / $rel_time );
        }
    }

    $self->{cached_rel_speed} = $rel_speed;

    return $self;
}

# bytes/sec absolutely (dicom network) transfer speed
sub abs_speed {
    my $self = shift;

    return $self->{cached_abs_speed} if exists $self->{cached_abs_speed};

    return $self->calc_cache_speed->{cached_abs_speed};
}

# bytes/sec relative (dicom network + image waiting and delays) transfer speed
sub rel_speed {
    my $self = shift;

    return $self->{cached_rel_speed} if exists $self->{cached_rel_speed};

    return $self->calc_cache_speed->{cached_rel_speed};
}

sub stat_images {
    my $self = shift;

    $self->calc_cache_speed unless exists $self->{cached_incoming_results};

    return $self->{cached_incoming_results};
}

sub stat_duplicates {
    my $self = shift;

    $self->calc_cache_speed unless exists $self->{cached_incoming_results};

    return $self->{cached_dup_results};
}

sub graph {
    my $self      = shift;
    my $wnd_start = shift;
    my $wnd_len   = shift;

    $self->calc_cache_speed unless exists $self->{cached_incoming_results};

    my $income_stat = $self->{cached_incoming_results};
    my $dup_stat    = $self->{cached_dup_results};

    my $study_created = $self->created;
    if ( !$wnd_start ) {
        $wnd_start = $study_created;

        if ( scalar @{$income_stat} ) {
            my $m = floor( $income_stat->[0][0] / 1000 );
            if ( $m < $wnd_start ) {
                $wnd_start = $m;
            }
        }

        if ( scalar @{$dup_stat} ) {
            my $m = floor( $dup_stat->[0][0] / 1000 );
            if ( $m < $wnd_start ) {
                $wnd_start = $m;
            }
        }
    }

    my $igraph = SOMI::Model::Graph::make_graph_line( $income_stat, $wnd_start, $wnd_len );

    my $dgraph = SOMI::Model::Graph::make_graph_line( $dup_stat, $wnd_start, $wnd_len );

    my @res = ();

    push @res, $igraph;
    push @res, $dgraph;

    my $cids = $self->cids || [];

    my @associations;
    foreach my $cid ( sort { $a->[1] <=> $b->[1] } @{$cids} ) {
        my $cid_time = ( $cid->[1] / 1000.0 ) - $wnd_start;

        push @associations, $cid_time if ( $cid_time >= 0 );
    }
    push @res, \@associations;

    return wantarray ? @res : \@res;
}

# returns ref to array of connection identifiers
# \[CID, timestamp start milliseconds, timestamp end milliseconds, src ae title, src host name, dst ae title, dst hostname, dst port, data size, data receive time ms]
sub cids {
    my $self = shift;

    return $self->{cached_cids} if exists $self->{cached_cids};

    my $cids        = $self->dsi->getStr('cids');
    my $num_objects = $self->num_objects;

    my %my_cids;

    if ( defined($cids) && !$cids->isLeaf ) {
        for ( my $i = 0 ; $i < $cids->cardStr() ; $i++ ) {
            my $s = $cids->getStr($i);

            if ( defined($s) && !$s->isLeaf ) {
                my ( $cid_begin_time, $cid_end_time, $data_received_size, $data_receive_spent_time ) =
                  ( $s->getStrValueDef( 0, 't1' ), 0, 0, 0 );

                my $cid = $s->getName() + 0;

                $my_cids{$cid} = [
                    $cid,                             $cid_begin_time,
                    $cid_end_time,                    $s->getStrValueDef( '', 'ae' ),
                    $s->getStrValueDef( '', 'host' ), $s->getStrValueDef( '', 'dst_ae' ),
                    '',                               $s->getStrValueDef( '', 'dst_port' ),
                    $data_received_size,              $data_receive_spent_time
                ];
            }
        }
        for ( my $i = 0 ; $i < $num_objects ; $i++ ) {
            my $obj = $self->object_by_idx($i);
            if ( defined($obj) ) {
                my $obj_cid = $my_cids{ $obj->receive_cid };

                if ( defined($obj_cid) ) {

                    my ( $t1, $t2, $s1 ) = ( $obj->receive_time_start, $obj->receive_time_end, $obj->receive_size );
                    if ( !$obj_cid->[2] ) {
                        $obj_cid->[2] = $t2;
                    }
                    else {
                        $obj_cid->[2] = $t2 if $t2 > $obj_cid->[2];
                    }
                    $obj_cid->[8] += $s1;
                    $obj_cid->[9] += ( $t2 - $t1 + 1 );
                }

                my $num_dups = $obj->numdups;
                for ( my $j = 0 ; $j < $num_dups ; $j++ ) {
                    my $dup = $obj->dup($j);

                    if ( defined($dup) ) {
                        $obj_cid = $my_cids{ $dup->cid };
                        if ( defined($obj_cid) ) {
                            my ( $t1, $t2, $s1 ) = ( $dup->receive_time_start, $dup->receive_time_end, $dup->receive_size );

                            if ( !$obj_cid->[2] ) {
                                $obj_cid->[2] = $t2;
                            }
                            else {
                                $obj_cid->[2] = $t2 if $t2 > $obj_cid->[2];
                            }
                            $obj_cid->[8] += $s1;
                            $obj_cid->[9] += ( $t2 - $t1 + 1 );
                        }
                    }
                }
            }
        }
    }

    my @a = values %my_cids;
    $self->{cached_cids} = \@a;

    return $self->{cached_cids};
}

# return image receive CID info by instance uid
# (SRC AE, SRC HOST, LOCAL AE, LOCAL ADDR, LOCAL PORT, timestamp milliseconds)
sub instance_tracking {
    my $self = shift;
    my $uid  = shift;

    return undef unless defined($uid) && length($uid);

    # list of images
    my $images = $self->{dsi}->getStr('objects');

    # safety check, we want to see tree
    return undef unless defined($images) && $images->is_ok && !$images->isLeaf;

    # historic list of connections
    my $cids = $self->dsi->getStr('cids');

    # safety check, we want to see tree
    return undef unless defined($cids) && $cids->is_ok && !$cids->isLeaf;

    # load image info
    my $inst_info = $images->getStr($uid);
    return undef unless defined($inst_info) && $inst_info->is_ok && !$inst_info->isLeaf;

    # get image arrive CID
    my $inst_cid = $inst_info->getStrValueDef( undef, 'cid' );
    return undef unless defined($inst_cid) && length($inst_cid);

    # look for specific CID id
    my $cid_info = $cids->getStr("$inst_cid");
    return undef unless defined($cid_info) && $cid_info->is_ok && !$cid_info->isLeaf;

    return (
        $cid_info->getStrValueDef( '', 'ae' ),
        $cid_info->getStrValueDef( '', 'host' ),
        $cid_info->getStrValueDef( '', 'dst_ae' ),
        $cid_info->getStrValueDef( '', 'dst_host' ),
        $cid_info->getStrValueDef( '', 'dst_port' ),
        $cid_info->getStrValueDef( '', 't1' )
    );
}

sub num_assocs {
    my $self = shift;

    return scalar( @{ $self->cids } );
}

1;
__END__

=head1 NAME
SOMI::Model::Study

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
