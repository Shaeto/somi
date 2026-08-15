package SOMI::Workers::Alert::TLS;

use strict;
use warnings;

# base class for all alerts
use parent 'SOMI::Workers::Alert';

my $notification_body = q{
XXXXXXXXXXXXXXXXXXX !!!!!!!!<br>
<br>
= NS SOMI =<br>
<br>
Serial number: [SERIAL]<br>
Hardware ID: [HARDWAREID]<br>
<br>
<b><font color=red>[MESSAGE]</font></b><br>
<br>
*** This is an automatically generated email, please do not reply ***<br>
};

my $notification_subject = q{ Router [SERIAL], [HARDWAREID], [NUM_EXPIRING_LICENSES] XXXXXXXXXXXXXXX ! };

# inherit class constructor
sub new { shift->SUPER::new(@_) }

# alert manager calls this method
# in parameters:
#	$man - reference to workering manager which can provide configuration and storages
sub run {
    my $self = shift;
    my $man  = shift;

    my $config = $man->config;

    # well, we can continue without storages but can't w/o configuration
    if ( !defined($config)) {
        $self->log->error('Failed to connect to the router configuration');
        $self->status( 'FAILED', "error" );
        return;
    }

    #    my $min_left = $self->params->{value}->{value};
    my $min_days_left = 35;

    $self->status( "$min_days_left days", "warning" );

    return;
}

1;
