package SOMI::Utils::LicOptions;
use strict;
use warnings;
use Mojo::UserAgent;
use CGI;
use JSON;
use Data::Dumper;

IO::Socket::SSL::set_defaults( SSL_verify_mode => IO::Socket::SSL::SSL_VERIFY_NONE, );

#### Class Methods ####
sub new {

    # constructor
    my $class = shift;

    my $self = {};
    bless $self, $class;

    my $sid = CGI::cookie('suid') || 'e46d94348521f2598500b4e2eb54b822';
    if ( $sid eq '' ) {
        return undef;
    }

    my $ua    = Mojo::UserAgent->new;
    my $token = 'Bearer ' . $sid;
    $ua->on(
        start => sub {
            my ( $ua, $tx ) = @_;
            $tx->req->headers->authorization($token);
        }
    );

    $self->{_ua} = $ua;

    $self->{_JWTLicenseIDs} = ();
    if ( $self->findJWTLicense() ) {
        $self->formJWTLicense();
    }
    else {
        return undef;
    }

    return $self;
}

sub findJWTLicense {
    my $self = shift;

    my $url = 'https://127.0.0.1/api/license/list';

    my $res = $self->{_ua}->get($url)->res;

    if ( $res && $res->{code} ne '200' ) {
        return 0;
    }

    my $lic_list      = decode_json( $res->body );
    my $licenseID     = -1;
    my $licenseMaxExp = 0;
    my $JWTLicenseIDs = ();
    foreach my $lic ( @{$lic_list} ) {
        if ( $lic->{granted} eq 'true' && $lic->{type} eq 'JWTv2' && $lic->{productID} eq '0' ) {
            $licenseID = $lic->{licenseID};
            $JWTLicenseIDs->[ @{$JWTLicenseIDs} ] = $lic;
            last;
        }
    }
    $self->{_JWTLicenseIDs} = $JWTLicenseIDs;
    if ( $licenseID != -1 ) {
        return 1;
    }
    return 0;
}

sub formJWTLicense {
    my $self = shift;

    my $general_lic;

    my $JWTLicenseIDs = $self->{_JWTLicenseIDs};
    foreach my $t_lic ( @{$JWTLicenseIDs} ) {
        my $lic_exp = $t_lic->{exp_date} || '';
        my $lic     = $self->loadJWTLicense( $t_lic->{licenseID} );

        foreach my $key ( keys( %{$lic} ) ) {

            #print $key."\n";
            if ( $key eq 'dicom' ) {
                my $exp   = $lic->{"dicom"}->{exp}         || '';
                my $g_exp = $general_lic->{"dicom"}->{exp} || '';
                foreach my $dicom_key ( keys( %{ $lic->{"dicom"} } ) ) {
                    if ( ref( $lic->{"dicom"}->{$dicom_key} ) eq 'HASH' && exists( $lic->{"dicom"}->{$dicom_key}->{exp} ) ) {
                        $exp = $lic->{"dicom"}->{$dicom_key}->{exp};
                    }
                    if ( ref( $general_lic->{"dicom"}->{$dicom_key} ) eq 'HASH'
                        && exists( $general_lic->{"dicom"}->{$dicom_key}->{exp} ) )
                    {
                        $g_exp = $general_lic->{"dicom"}->{$dicom_key}->{exp};
                    }

                    #print "  ".$dicom_key."-".$exp."\n";
                    if ( $exp gt $g_exp ) {
                        $general_lic->{dicom}->{$dicom_key} = $lic->{"dicom"}->{$dicom_key};
                    }
                }
            }
            else {
                $general_lic->{$key} = $lic->{$key};
            }
        }
    }

    $self->{_GeneralJWTLicense} = $general_lic;

    # print Dumper($general_lic);
}

sub loadJWTLicense {
    my $self   = shift;
    my $lic_id = shift || '';

    my $url = 'https://127.0.0.1/api/license/' . $lic_id . '/router';

    my $res  = $self->{_ua}->get($url)->res->body;
    my $json = decode_json($res);
    my $val;
    if ( $json && $json->[0] ) {
        $val = $json->[0]->{"value"};
    }

    return $val;
}

sub get {
    my $self     = shift;
    my $opt_name = shift;

    return undef unless $self->{_GeneralJWTLicense};

    my @opts = split( /\./, $opt_name );

    my $lic_opt = $self->{_GeneralJWTLicense};
    my $val     = '';

    for ( my $i = 0 ; $i < @opts ; $i++ ) {
        my $key = $opts[$i];
        if ( ref($lic_opt) eq 'HASH' && exists( $lic_opt->{$key} ) ) {
            $lic_opt = $lic_opt->{$key};
        }
    }
    if ( $lic_opt && ref($lic_opt) eq '' ) {
        $val = $lic_opt;
    }

    return $val;
}

1;

__END__
