package SOMI::Workers::Alert::Dummy;

use strict;
use warnings;

# base class for all alerts
use parent 'SOMI::Workers::Alert';

my $notification_body = q{
License is about to expire!<br>
<br>
= NS SOMI =<br>
<br>
Serial number: [SERIAL]<br>
Hardware ID: [HARDWAREID]<br>
<br>
[LICENSES]<br>
<br>
};

my $notification_subject = q{ Router [SERIAL], [HARDWAREID], [NUM_EXPIRING_LICENSES] license(s) is about to expire! };

# inherit class constructor
sub new { shift->SUPER::new(@_) }

# alert manager calls this method
# in parameters:
#	$config - ready for use instance of SOMI::Config, IMPORTANT it can be undefined !!!
#	$storages - ready for use instance of SOMI::Model::Storages, can be undefined !!!
sub run {
    my $self = shift;
    my ( $config, $storages ) = @_;

    # well, we can continue without storages but can't w/o config
    if ( !defined($config) ) {
        $self->log->error('Failed to connect to configuration interface of the router');
        $self->status( 'FAILED', "error" );
        return;
    }

    my $num_about_to_expire = 0;
    my $num_valid_licenses  = 0;

    my $lbody         = '';
    my $min_days_left = -1;

    # get number of days before license expiration from the alert <config> section
    my $min_left = $self->config->{value}->{value};

    # get list of licenses from config
    my $licenses = $config->get_table('licenseTable');
    if ($licenses) {

# iterate through licenseTable records
        foreach my $entry (@{$licenses}) {
            my ( $index, $license ) = ($entry->{ id }, $entry->{ value });

            # test if licStatus == licValid
            if ( $license->{licStatus} == 1 ) {
                $num_valid_licenses++;

                # continue only for valid licenses
                if ( $license->{licPeriod} < $min_left ) {

                    # wow wow license is about to expire

                    $num_about_to_expire++;
                    $lbody .= "\n" if length $lbody;
                    $lbody .= "License \"" . $license->{licProductName} . "\", " . $license->{licPeriod} . " days left";
                }

                if ( $min_days_left < 0 ) {
                    $min_days_left = $license->{licPeriod};
                }
                elsif ( $min_days_left > $license->{licPeriod} ) {
                    $min_days_left = $license->{licPeriod};
                }
            }
        }
    }

    if ( $min_days_left < 0 ) {
        $self->status( "NO LICENSES", "warning" );
    }
    elsif ($num_about_to_expire) {

        # first, check last notification time, we don't want to generate spam
        # lets notify client once a day ?

        $self->log->info( "Found $num_about_to_expire licenses with expiration date less than " . $min_left . " days" );

        my $current_time = time;

        my $last_notify_time = $self->stash->{last_notify_time} || 0;

        if ( abs( $current_time - $last_notify_time ) >= 24 * 60 * 60 ) {
            my $device_serial = $config->get_scalar('serialNumber') // 'unknown';
            my $device_hwid   = $config->get_scalar('hardwareId')   // 'unknown';

            my $n_subject = $notification_subject;

            $n_subject =~ s/\[SERIAL\]/$device_serial/mg;
            $n_subject =~ s/\[HARDWAREID\]/$device_hwid/mg;
            $n_subject =~ s/\[NUM_EXPIRING_LICENSES\]/$num_about_to_expire/mg;

            my $n_body = $notification_body;

            $n_body =~ s/\[SERIAL\]/$device_serial/mg;
            $n_body =~ s/\[HARDWAREID\]/$device_hwid/mg;
            $n_body =~ s/\[NUM_EXPIRING_LICENSES\]/$num_about_to_expire/mg;
            $n_body =~ s/\[LICENSES\]/$lbody/mg;

            $self->notify( $n_subject, $n_body );

            # store notification time to the alert persistent store
            $self->stash->{last_notify_time} = $current_time;
        }

        # set alert current status
        $self->status( "$min_days_left days", "warning" );
    }
    else {
        # set alert current status
        $self->status( "$min_days_left days", "success" );
    }

    return;
}

1;
